// True peak: what the waveform reaches between the samples, the level a converter or an encoder actually
// sees. Four times oversampling with a windowed-sinc FIR, as the loudness standard (ITU-R BS.1770) describes.
// The filter is linear phase with a whole number of samples of delay, so the limiter can line its gain up
// with the audio exactly.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace szl {

class TruePeak {
public:
    static constexpr int kPhases = 4, kTapsPerPhase = 32, kTaps = kPhases * kTapsPerPhase;
    // The estimates of one call lie between input samples n-kDelay and n-kDelay+1; phase 0 is sample n-kDelay itself.
    static constexpr int kDelay = kTaps / kPhases / 2;

    TruePeak() noexcept { design(); }

    void reset() noexcept {
        history_.fill(0.0);
        pos_ = 0;
    }

    // Pushes one sample and returns the largest absolute value of the four points from sample n-kDelay
    // up to just before n-kDelay+1.
    double push(double x) noexcept {
        pos_ = (pos_ + kTapsPerPhase - 1) % kTapsPerPhase;
        history_[static_cast<size_t>(pos_)] = x;
        double peak = 0.0;
        for (int p = 0; p < kPhases; ++p) {
            double sum = 0.0;
            for (int j = 0; j < kTapsPerPhase; ++j)
                sum += h_[static_cast<size_t>(p)][static_cast<size_t>(j)] * history_[static_cast<size_t>((pos_ + j) % kTapsPerPhase)];
            peak = std::max(peak, std::abs(sum));
        }
        return peak;
    }

private:
    static double besselI0(double x) noexcept {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    void design() noexcept {
        constexpr double pi = 3.14159265358979323846, beta = 5.0; // a mild window: a wide passband matters more than a deep stopband here, and leakage only overestimates
        const double centre = kTaps / 2.0; // a whole number: phase 0 lands on the original samples
        for (int k = 0; k < kTaps; ++k) {
            const double t = (k - centre) / kPhases;
            const double sinc = std::abs(t) < 1e-12 ? 1.0 : std::sin(pi * t) / (pi * t);
            const double w = (k - centre) / (centre + 1.0);
            const double window = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - w * w))) / besselI0(beta);
            h_[static_cast<size_t>(k % kPhases)][static_cast<size_t>(k / kPhases)] = sinc * window;
        }
        // Each phase passes a steady level exactly.
        for (auto& phase : h_) {
            double sum = 0.0;
            for (double v : phase) sum += v;
            for (double& v : phase) v /= sum;
        }
    }

    std::array<std::array<double, kTapsPerPhase>, kPhases> h_{};
    std::array<double, kTapsPerPhase> history_{};
    int pos_ = 0;
};

} // namespace szl
