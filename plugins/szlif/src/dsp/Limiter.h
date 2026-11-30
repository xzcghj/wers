// The true-peak limiter at the end of the chain. It looks ahead, so the gain is already down when a peak
// arrives, and it judges peaks between the samples too, so nothing goes over the ceiling after conversion.
//
// How the gain is made, per sample:
//   need[n]  the gain that would bring the true peak around one sample down to the ceiling (1 if under it);
//   hold     the smallest need over the next W = L+2 samples: no peak in that window is missed;
//   release  the gain comes back up towards 1 no faster than the release allows, but never above hold;
//   gain     the mean of the last L values: a smooth ramp that reaches each low point before it is due.
// With the audio delayed by L-1 behind `need`, the mean of L values all at or under a peak's need is at or under it.
#pragma once
#include "TruePeak.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace szl {

class Limiter {
public:
    static constexpr double kLookaheadSeconds = 0.002;
    // A tenth of a dB under the ceiling, for the little the gain ramp can still let through between samples.
    static constexpr double kSafety = 0.988;

    void prepare(double fs) {
        fs_ = fs;
        lookahead_ = std::max(4, static_cast<int>(std::lround(kLookaheadSeconds * fs)));
        window_ = lookahead_ + 2;
        delay_ = lookahead_ - 1 + TruePeak::kDelay;
        const size_t ring = static_cast<size_t>(delay_ + 1);
        for (auto& d : audio_) d.assign(ring, 0.0);
        avg_.assign(static_cast<size_t>(lookahead_), 1.0);
        minVal_.assign(static_cast<size_t>(window_ + 1), 1.0);
        minIdx_.assign(static_cast<size_t>(window_ + 1), 0);
        densityCoef_ = 1.0 - std::exp(-1.0 / (0.5 * fs));
        reset();
    }

    void reset() noexcept {
        for (auto& d : audio_) std::fill(d.begin(), d.end(), 0.0);
        for (auto& t : tp_) t.reset();
        std::fill(avg_.begin(), avg_.end(), 1.0);
        avgSum_ = static_cast<double>(lookahead_);
        avgPos_ = 0;
        audioPos_ = 0;
        minHead_ = minTail_ = 0;
        n_ = 0;
        release_ = 1.0;
        gain_ = 1.0;
        density_ = 0.0;
    }

    int latency() const noexcept { return delay_; }
    double gain() const noexcept { return gain_; }

    // ceiling: linear, release in seconds. Processes one stereo sample in place.
    void process(double& l, double& r, double ceiling, double releaseSeconds, bool autoRelease) noexcept {
        const double peak = std::max(tp_[0].push(l), tp_[1].push(r));
        const double limit = ceiling * kSafety;
        const double need = peak > limit ? limit / peak : 1.0;

        const double hold = slidingMin(need);
        // Dense, long limiting releases slower (less distortion), lone peaks come back quickly.
        density_ += densityCoef_ * ((hold < 0.89 ? 1.0 : 0.0) - density_);
        const double seconds = releaseSeconds * (autoRelease ? 0.4 + 1.6 * density_ : 1.0);
        const double step = 1.0 - std::exp(-1.0 / std::max(1.0, seconds * fs_));
        release_ = std::min(hold, release_ + (1.0 - release_) * step);

        avgSum_ += release_ - avg_[static_cast<size_t>(avgPos_)];
        avg_[static_cast<size_t>(avgPos_)] = release_;
        avgPos_ = (avgPos_ + 1) % lookahead_;
        if ((n_ & 0xffff) == 0) { // keep the running sum exact over hours
            avgSum_ = 0.0;
            for (double v : avg_) avgSum_ += v;
        }
        gain_ = std::min(1.0, avgSum_ / lookahead_);

        // The audio comes out `delay_` samples late, with the gain made for it.
        const size_t ring = audio_[0].size();
        const size_t out = (static_cast<size_t>(audioPos_) + 1) % ring;
        audio_[0][static_cast<size_t>(audioPos_)] = l;
        audio_[1][static_cast<size_t>(audioPos_)] = r;
        l = std::clamp(audio_[0][out] * gain_, -ceiling, ceiling);
        r = std::clamp(audio_[1][out] * gain_, -ceiling, ceiling);
        audioPos_ = static_cast<int>(out);
        ++n_;
    }

private:
    // The smallest value of the last `window_` needs, with a monotonic queue in fixed storage.
    double slidingMin(double v) noexcept {
        const size_t cap = minVal_.size();
        while (minHead_ != minTail_) {
            const size_t back = (minTail_ + cap - 1) % cap;
            if (minVal_[back] < v) break;
            minTail_ = back;
        }
        minVal_[minTail_] = v;
        minIdx_[minTail_] = n_;
        minTail_ = (minTail_ + 1) % cap;
        while (minIdx_[minHead_] + window_ <= n_) minHead_ = (minHead_ + 1) % cap;
        return minVal_[minHead_];
    }

    double fs_ = 48000.0;
    int lookahead_ = 96, window_ = 98, delay_ = 103;
    std::array<TruePeak, 2> tp_{};
    std::array<std::vector<double>, 2> audio_{};
    std::vector<double> avg_, minVal_;
    std::vector<long long> minIdx_;
    double avgSum_ = 0.0, release_ = 1.0, gain_ = 1.0, density_ = 0.0, densityCoef_ = 0.0;
    int avgPos_ = 0, audioPos_ = 0;
    size_t minHead_ = 0, minTail_ = 0;
    long long n_ = 0;
};

} // namespace szl
