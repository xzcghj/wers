// Loudness as streaming services and broadcasters measure it (ITU-R BS.1770-4, EBU R128): K-weighting,
// momentary (400 ms), short-term (3 s), integrated with the absolute and relative gates, and the loudness
// range. The gates work from histograms of 0,1 dB steps, so a whole album can play without any allocation.
#pragma once
#include "Filters.h"
#include <array>
#include <cstdint>

namespace szl {

inline constexpr double kSilentLufs = -100.0;

// The two K-weighting stages for any sample rate, from their analogue prototypes.
inline void kWeighting(double fs, Coefs& shelf, Coefs& highPass) noexcept {
    {
        const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan(kPi * f0 / fs), vh = std::pow(10.0, g / 20.0), vb = std::pow(vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        shelf = { (vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0,
                  (1.0 - k / q + k * k) / a0 };
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan(kPi * f0 / fs), a0 = 1.0 + k / q + k * k;
        highPass = { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
    }
}

inline double energyToLufs(double meanSquare) noexcept { return meanSquare > 1e-20 ? -0.691 + 10.0 * std::log10(meanSquare) : kSilentLufs; }
inline double lufsToEnergy(double lufs) noexcept { return std::pow(10.0, (lufs + 0.691) / 10.0); }

// Counts loudness values in 0,1 dB steps from -70 to +10 LUFS, with the energy of each step for exact means.
struct LoudnessHistogram {
    static constexpr int kBins = 800;
    static constexpr double kFloor = -70.0, kStep = 0.1;
    std::array<uint32_t, kBins> count{};
    std::array<double, kBins> energy{};
    uint64_t total = 0;

    void clear() noexcept {
        count.fill(0);
        energy.fill(0.0);
        total = 0;
    }
    static int binOf(double lufs) noexcept { return std::clamp(static_cast<int>((lufs - kFloor) / kStep), 0, kBins - 1); }
    static double binLufs(int bin) noexcept { return kFloor + (bin + 0.5) * kStep; }
    void add(double lufs, double meanSquare) noexcept {
        if (lufs <= kFloor) return; // the absolute gate
        const int b = binOf(lufs);
        ++count[static_cast<size_t>(b)];
        energy[static_cast<size_t>(b)] += meanSquare;
        ++total;
    }
    // The mean energy of everything at or above `gate`, and how many blocks that was.
    double meanAbove(double gate, uint64_t& n) const noexcept {
        double sum = 0.0;
        n = 0;
        for (int b = binOf(gate); b < kBins; ++b) {
            if (binLufs(b) < gate) continue;
            sum += energy[static_cast<size_t>(b)];
            n += count[static_cast<size_t>(b)];
        }
        return n > 0 ? sum / static_cast<double>(n) : 0.0;
    }
    // The loudness below which `fraction` of the blocks at or above `gate` lie.
    double percentile(double gate, double fraction) const noexcept {
        uint64_t n = 0;
        const int from = binOf(gate) + (binLufs(binOf(gate)) < gate ? 1 : 0);
        for (int b = from; b < kBins; ++b) n += count[static_cast<size_t>(b)];
        if (n == 0) return kSilentLufs;
        const double want = fraction * static_cast<double>(n - 1);
        uint64_t seen = 0;
        for (int b = from; b < kBins; ++b) {
            seen += count[static_cast<size_t>(b)];
            if (static_cast<double>(seen) > want) return binLufs(b);
        }
        return binLufs(kBins - 1);
    }
};

class LoudnessMeter {
public:
    void prepare(double fs) noexcept {
        fs_ = fs;
        Coefs shelf, hp;
        kWeighting(fs, shelf, hp);
        for (auto& c : ch_) {
            c.shelf.c = shelf;
            c.hp.c = hp;
        }
        subBlock_ = std::max(1, static_cast<int>(std::lround(fs * 0.1)));
        reset();
    }

    void reset() noexcept {
        for (auto& c : ch_) {
            c.shelf.reset();
            c.hp.reset();
        }
        resetIntegrated();
        ring_.fill(0.0);
        filled_ = 0;
        head_ = 0;
        acc_ = 0.0;
        accCount_ = 0;
        momentary_ = shortTerm_ = kSilentLufs;
    }

    // Starts the integrated loudness and the range again, keeping the running windows.
    void resetIntegrated() noexcept {
        blocks_.clear();
        shorts_.clear();
        integrated_ = kSilentLufs;
        range_ = 0.0;
    }

    void process(double l, double r) noexcept {
        const double kl = ch_[0].hp.run(ch_[0].shelf.run(l));
        const double kr = ch_[1].hp.run(ch_[1].shelf.run(r));
        acc_ += kl * kl + kr * kr;
        if (++accCount_ < subBlock_) return;
        // A 100 ms step: each window is the mean of its last sub-blocks.
        ring_[static_cast<size_t>(head_)] = acc_ / accCount_;
        head_ = (head_ + 1) % kRing;
        filled_ = std::min(filled_ + 1, kRing);
        acc_ = 0.0;
        accCount_ = 0;
        const double m = mean(4), s = mean(30);
        momentary_ = energyToLufs(m);
        shortTerm_ = energyToLufs(s);
        if (filled_ >= 4) blocks_.add(momentary_, m);
        if (filled_ >= 30) shorts_.add(shortTerm_, s);
        update();
    }

    double momentary() const noexcept { return momentary_; }
    double shortTerm() const noexcept { return shortTerm_; }
    double integrated() const noexcept { return integrated_; }
    double range() const noexcept { return range_; }
    double secondsMeasured() const noexcept { return static_cast<double>(blocks_.total) * 0.1; }

private:
    static constexpr int kRing = 30;

    double mean(int count) const noexcept {
        const int n = std::min(count, filled_);
        if (n < count) return 0.0; // not enough yet for this window
        double s = 0.0;
        for (int i = 1; i <= n; ++i) s += ring_[static_cast<size_t>((head_ - i + kRing) % kRing)];
        return s / n;
    }

    void update() noexcept {
        uint64_t n = 0;
        const double all = blocks_.meanAbove(LoudnessHistogram::kFloor, n);
        if (n > 0) {
            const double gate = energyToLufs(all) - 10.0;
            const double gated = blocks_.meanAbove(gate, n);
            integrated_ = n > 0 ? energyToLufs(gated) : kSilentLufs;
        }
        const double shortAll = shorts_.meanAbove(LoudnessHistogram::kFloor, n);
        if (n > 0) {
            const double gate = energyToLufs(shortAll) - 20.0;
            range_ = std::max(0.0, shorts_.percentile(gate, 0.95) - shorts_.percentile(gate, 0.10));
        }
    }

    struct Channel {
        Biquad shelf, hp;
    };
    std::array<Channel, 2> ch_{};
    double fs_ = 48000.0;
    int subBlock_ = 4800, accCount_ = 0, head_ = 0, filled_ = 0;
    double acc_ = 0.0;
    std::array<double, kRing> ring_{};
    LoudnessHistogram blocks_, shorts_;
    double momentary_ = kSilentLufs, shortTerm_ = kSilentLufs, integrated_ = kSilentLufs, range_ = 0.0;
};

} // namespace szl
