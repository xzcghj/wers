// WERS Szlif: the whole mastering chain, in the order a mastering engineer would patch it.
//
//   input gain -> EQ (mid/side aware) -> three-band dynamics -> stereo width and mono bass
//   -> drive -> warmth and clip at 4x -> true-peak limiter -> dither
//
// Loudness is measured on the input and on the output, so the comparison can play the original exactly as
// loud as the master: louder always sounds better, and that should not decide anything.
#pragma once
#include "Filters.h"
#include "Limiter.h"
#include "Loudness.h"
#include "Oversampler.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace szl {

inline constexpr int kEqBands = 4, kDynBands = 3;
inline constexpr double kLowCutOffHz = 10.5;   // at or below this the low cut is off
inline constexpr double kBassMonoOffHz = 10.5; // likewise the mono bass
enum class EqMode { Stereo = 0, Mid = 1, Side = 2 };
enum class Dither { Off = 0, Bits24 = 1, Bits16 = 2, Bits16Shaped = 3 };

struct Params {
    double inputDb = 0.0;
    double lowCutHz = 10.0;
    std::array<double, kEqBands> eqHz{ 90.0, 350.0, 2500.0, 11000.0 };
    std::array<double, kEqBands> eqDb{ 0.0, 0.0, 0.0, 0.0 };
    std::array<double, kEqBands> eqQ{ 0.7, 0.9, 0.9, 0.7 };
    std::array<EqMode, kEqBands> eqMode{ EqMode::Stereo, EqMode::Stereo, EqMode::Stereo, EqMode::Stereo };

    bool dynOn = false;
    double xLowHz = 150.0, xHighHz = 3000.0;
    std::array<double, kDynBands> bandThresholdDb{ -20.0, -20.0, -20.0 };
    std::array<double, kDynBands> bandGainDb{ 0.0, 0.0, 0.0 };
    std::array<bool, kDynBands> solo{ false, false, false };
    double ratio = 2.0, attackMs = 20.0, releaseMs = 200.0;

    double width = 1.0;      // 0 mono, 1 as it is, 2 twice the sides
    double bassMonoHz = 10.0;

    double warmth = 0.0;     // 0..1
    double clip = 0.0;       // 0..1

    double driveDb = 0.0;
    double ceilingDb = -1.0;
    double limiterReleaseMs = 150.0;
    bool autoRelease = true;

    Dither dither = Dither::Off;
    bool compare = false;
};

// The filter of one EQ band, as both the audio and the drawing use it.
inline Coefs eqBandCoefs(int band, double fs, double hz, double q, double db) noexcept {
    if (band == 0) return Coefs::lowShelf(fs, hz, q, db);
    if (band == kEqBands - 1) return Coefs::highShelf(fs, hz, q, db);
    return Coefs::peak(fs, hz, q, db);
}
inline double lowCutInternalHz(double hz) noexcept { return hz <= kLowCutOffHz ? 4.0 : hz; }

// What the EQ does to the middle (side = false) or the sides, in dB at one frequency.
inline double eqResponseDb(const Params& p, double fs, double hz, bool side) noexcept {
    double db = Coefs::highPass(fs, lowCutInternalHz(p.lowCutHz), std::sqrt(0.5)).magnitudeDb(fs, hz);
    for (int b = 0; b < kEqBands; ++b) {
        const auto m = p.eqMode[static_cast<size_t>(b)];
        const bool on = side ? m != EqMode::Mid : m != EqMode::Side;
        if (on) db += eqBandCoefs(b, fs, p.eqHz[static_cast<size_t>(b)], p.eqQ[static_cast<size_t>(b)], p.eqDb[static_cast<size_t>(b)]).magnitudeDb(fs, hz);
    }
    return db;
}

// The gentle warmth curve: tape-like and a little asymmetric, the same slope as a straight line near zero.
inline double warmCurve(double x) noexcept {
    constexpr double drive = 2.0, bias = 0.15;
    static const double tb = std::tanh(bias), norm = 1.0 / (drive * (1.0 - tb * tb));
    return (std::tanh(drive * x + bias) - tb) * norm;
}
// Untouched below 84% of the threshold, then a tanh shoulder that never quite reaches it.
inline double softClip(double x, double threshold) noexcept {
    const double knee = 0.84 * threshold, room = threshold - knee;
    const double a = std::abs(x);
    if (a <= knee) return x;
    return std::copysign(knee + room * std::tanh((a - knee) / room), x);
}
// How far above the ceiling the clipper starts: far away at 0%, at the ceiling itself at 100%.
inline double clipHeadroomDb(double amount) noexcept { return 24.0 * std::pow(1.0 - std::clamp(amount, 0.0, 1.0), 2.5); }

// Read by the editor, written by the audio thread. Peaks collect until the editor takes them.
struct Meters {
    std::array<std::atomic<float>, 2> inPeak{}, outPeak{};
    std::atomic<float> truePeakMaxDb{ -100.0f }, truePeakDb{ -100.0f };
    std::atomic<float> momentary{ -100.0f }, shortTerm{ -100.0f }, integrated{ -100.0f }, range{ 0.0f }, seconds{ 0.0f };
    std::atomic<float> inShortTerm{ -100.0f }, matchDb{ 0.0f };
    std::array<std::atomic<float>, kDynBands> bandGrDb{};
    std::atomic<float> limiterGrDb{ 0.0f }, limiterGrHoldDb{ 0.0f }, clipDb{ 0.0f };
    std::atomic<float> correlation{ 1.0f };

    static float take(std::atomic<float>& a, float rest = 0.0f) noexcept { return a.exchange(rest, std::memory_order_relaxed); }
};

// The last few thousand samples of the output (mid), for the spectrum on screen.
struct SpectrumTap {
    static constexpr int kSize = 8192;
    std::array<float, kSize> ring{};
    std::atomic<int> written{ 0 };
    void push(const float* x, int n) noexcept {
        int w = written.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) ring[static_cast<size_t>((w + i) & (kSize - 1))] = x[i];
        written.store((w + n) & (kSize - 1), std::memory_order_release);
    }
    // Copies the newest `count` samples, oldest first.
    void copyLatest(float* dest, int count) const noexcept {
        const int w = written.load(std::memory_order_acquire);
        for (int i = 0; i < count; ++i) dest[i] = ring[static_cast<size_t>((w - count + i) & (kSize - 1))];
    }
};

class Engine {
public:
    static constexpr int kStep = 16; // filters and targets move every 16 samples

    void prepare(double fs, int maxBlock) {
        fs_ = fs > 0.0 ? fs : 48000.0;
        limiter_.prepare(fs_);
        inMeter_.prepare(fs_);
        outMeter_.prepare(fs_);
        for (auto& o : over_) o.prepare();
        dryDelay_ = limiter_.latency();
        for (auto& d : dry_) d.assign(static_cast<size_t>(dryDelay_ + 1), 0.0);
        mono_.assign(static_cast<size_t>(std::max(1, maxBlock)), 0.0f);
        stepSmooth_ = 1.0 - std::exp(-static_cast<double>(kStep) / (0.03 * fs_));
        sampleSmooth_ = 1.0 - std::exp(-1.0 / (0.02 * fs_));
        envCoef_ = 1.0 - std::exp(-1.0 / (0.005 * fs_));
        corrCoef_ = 1.0 - std::exp(-1.0 / (0.3 * fs_));
        dcCoef_ = std::exp(-2.0 * kPi * 2.0 / fs_);
        snap_ = true;
        reset();
    }

    void reset() noexcept {
        for (auto& f : eqM_) f.reset();
        for (auto& f : eqS_) f.reset();
        for (auto& f : lowCut_) f.reset();
        for (auto& c : split1_) c.reset();
        for (auto& c : split2_) c.reset();
        for (auto& c : lowPhase_) c.reset();
        monoMid_.reset();
        monoSide_.reset();
        for (auto& o : over_) o.reset();
        limiter_.reset();
        inMeter_.reset();
        outMeter_.reset();
        for (auto& d : dry_) std::fill(d.begin(), d.end(), 0.0);
        dryPos_ = 0;
        bandEnv_.fill(0.0);
        bandGr_.fill(0.0);
        dcX_.fill(0.0);
        dcY_.fill(0.0);
        ditherError_.fill(0.0);
        corrLR_ = corrLL_ = corrRR_ = 0.0;
        truePeakMax_ = 0.0;
        snap_ = true;
        counter_ = 0;
    }

    void setParams(const Params& p) noexcept { target_ = p; }
    int latency() const noexcept { return limiter_.latency(); }
    double sampleRate() const noexcept { return fs_; }
    // Asks the audio thread to start the integrated loudness, range and true-peak maximum again.
    void requestLoudnessReset() noexcept { resetRequested_.store(true, std::memory_order_relaxed); }

    // In place. dryL/dryR receive the input delayed by the latency, for a bypass crossfade.
    void process(float* l, float* r, int n, float* dryL, float* dryR) noexcept {
        if (resetRequested_.exchange(false, std::memory_order_relaxed)) {
            inMeter_.resetIntegrated();
            outMeter_.resetIntegrated();
            truePeakMax_ = 0.0;
        }
        float inPk[2] = { 0, 0 }, outPk[2] = { 0, 0 };
        float limHold = 0.0f;
        double tpBlock = 0.0, shapeIn = 0.0, shapeOut = 0.0;
        for (int i = 0; i < n; ++i) {
            if (counter_ == 0) step();
            counter_ = (counter_ + 1) % kStep;

            double x[2] = { l[i], r[i] };
            inPk[0] = std::max(inPk[0], static_cast<float>(std::abs(x[0])));
            inPk[1] = std::max(inPk[1], static_cast<float>(std::abs(x[1])));
            inMeter_.process(x[0], x[1]);

            // The original, as late as the master, for the comparison and the bypass.
            const size_t ring = dry_[0].size(), out = (static_cast<size_t>(dryPos_) + 1) % ring;
            dry_[0][static_cast<size_t>(dryPos_)] = x[0];
            dry_[1][static_cast<size_t>(dryPos_)] = x[1];
            const double dl = dry_[0][out], dr = dry_[1][out];
            dryPos_ = static_cast<int>(out);

            // Input gain.
            input_ += sampleSmooth_ * (cur_.input - input_);
            x[0] *= input_;
            x[1] *= input_;

            // EQ in mid and side.
            double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]);
            m = lowCut_[0].run(m);
            s = lowCut_[1].run(s);
            for (size_t b = 0; b < kEqBands; ++b) {
                m = eqM_[b].run(m);
                s = eqS_[b].run(s);
            }
            x[0] = m + s;
            x[1] = m - s;

            // Three bands: low = AP2(LP1 x), mid = LP2(HP1 x), high = HP2(HP1 x). They sum to AP1 AP2 x, flat.
            double band[kDynBands][2];
            for (size_t c = 0; c < 2; ++c) {
                double lo, rest;
                split1_[c].split(x[c], lo, rest);
                band[0][c] = lowPhase_[c].allpass(lo);
                split2_[c].split(rest, band[1][c], band[2][c]);
            }
            double y[2] = { 0.0, 0.0 };
            for (size_t b = 0; b < kDynBands; ++b) {
                const double power = std::max(band[b][0] * band[b][0], band[b][1] * band[b][1]);
                bandEnv_[b] += envCoef_ * (power - bandEnv_[b]);
                const double level = 10.0 * std::log10(bandEnv_[b] + 1e-20);
                const double gr = gainReduction(level - cur_.threshold[b]);
                bandGr_[b] += (gr > bandGr_[b] ? attackCoef_ : releaseCoef_) * (gr - bandGr_[b]);
                const double want = cur_.bandMute[b] * (cur_.dynOn > 0.5 ? dbToGain(cur_.bandGain[b] - bandGr_[b]) : 1.0);
                bandLevel_[b] += sampleSmooth_ * (want - bandLevel_[b]);
                y[0] += band[b][0] * bandLevel_[b];
                y[1] += band[b][1] * bandLevel_[b];
                grBlock_[b] = std::max(grBlock_[b], cur_.dynOn > 0.5 ? bandGr_[b] : 0.0);
            }

            // Width above the mono bass. The middle gets the same phase as the sides, so nothing smears.
            m = monoMid_.allpass(0.5 * (y[0] + y[1]));
            double sLow, sHigh;
            monoSide_.split(0.5 * (y[0] - y[1]), sLow, sHigh);
            width_ += sampleSmooth_ * (cur_.width - width_);
            s = sHigh * width_;
            x[0] = m + s;
            x[1] = m - s;

            // Drive, then warmth and clip at four times the rate.
            drive_ += sampleSmooth_ * (cur_.drive - drive_);
            warmth_ += sampleSmooth_ * (cur_.warmth - warmth_);
            clipAt_ += sampleSmooth_ * (cur_.clipThreshold - clipAt_);
            for (size_t c = 0; c < 2; ++c) {
                const double before = x[c] * drive_;
                const double w = warmth_, t = clipAt_;
                double shaped = over_[c].process(before, [w, t](double v) {
                    const double warm = w > 1e-6 ? v + w * (warmCurve(v) - v) : v;
                    return softClip(warm, t);
                });
                // The warmth's asymmetry makes a little DC: a 2 Hz one-pole takes it away.
                const double dcOut = shaped - dcX_[c] + dcCoef_ * dcY_[c];
                dcX_[c] = shaped;
                dcY_[c] = dcOut;
                shaped = dcOut;
                shapeIn = std::max(shapeIn, std::abs(before));
                shapeOut = std::max(shapeOut, std::abs(shaped));
                x[c] = shaped;
            }

            // The limiter.
            ceiling_ += sampleSmooth_ * (cur_.ceiling - ceiling_);
            limiter_.process(x[0], x[1], ceiling_, cur_.limiterRelease, cur_.autoRelease > 0.5);
            limHold = std::min(limHold, static_cast<float>(gainToDb(limiter_.gain())));

            // Dither last.
            if (cur_.ditherMode != Dither::Off) {
                for (size_t c = 0; c < 2; ++c) x[c] = dither(x[c], c);
            }

            // Meters see the master itself.
            outMeter_.process(x[0], x[1]);
            tpBlock = std::max(tpBlock, std::max(outTp_[0].push(x[0]), outTp_[1].push(x[1])));
            corrLR_ += corrCoef_ * (x[0] * x[1] - corrLR_);
            corrLL_ += corrCoef_ * (x[0] * x[0] - corrLL_);
            corrRR_ += corrCoef_ * (x[1] * x[1] - corrRR_);
            outPk[0] = std::max(outPk[0], static_cast<float>(std::abs(x[0])));
            outPk[1] = std::max(outPk[1], static_cast<float>(std::abs(x[1])));
            if (i < static_cast<int>(mono_.size())) mono_[static_cast<size_t>(i)] = static_cast<float>(0.5 * (x[0] + x[1]));

            // The comparison: the original, as loud as the master.
            compare_ += sampleSmooth_ * (cur_.compare - compare_);
            if (compare_ > 1e-5) {
                x[0] += compare_ * (matchGain_ * dl - x[0]);
                x[1] += compare_ * (matchGain_ * dr - x[1]);
            }
            l[i] = static_cast<float>(x[0]);
            r[i] = static_cast<float>(x[1]);
            if (dryL != nullptr) dryL[i] = static_cast<float>(dl);
            if (dryR != nullptr) dryR[i] = static_cast<float>(dr);
        }
        spectrum.push(mono_.data(), std::min(n, static_cast<int>(mono_.size())));
        // What warmth and clip take off the peaks of this block.
        const float clipHold = shapeIn > 1e-4 ? static_cast<float>(std::max(0.0, gainToDb(shapeIn) - gainToDb(shapeOut + 1e-12))) : 0.0f;
        publish(inPk, outPk, limHold, clipHold, tpBlock);
    }

    Meters meters;
    SpectrumTap spectrum;

private:
    // Plain-unit targets, smoothed every step where they set filters and once per sample where they scale.
    struct Current {
        double input = 1.0, drive = 1.0, warmth = 0.0, clipThreshold = 16.0, ceiling = 0.89, width = 1.0;
        std::array<double, kDynBands> threshold{ -20.0, -20.0, -20.0 }, bandGain{ 0.0, 0.0, 0.0 }, bandMute{ 1.0, 1.0, 1.0 };
        double dynOn = 0.0, ratio = 2.0, limiterRelease = 0.15, autoRelease = 1.0, compare = 0.0;
        Dither ditherMode = Dither::Off;
    };
    // What the filters are set to now; moves towards the targets each step.
    struct Glide {
        double lowCut = 4.0, xLow = 150.0, xHigh = 3000.0, bassMono = 4.0;
        std::array<double, kEqBands> hz{}, q{}, dbM{}, dbS{};
    };

    double gainReduction(double over) const noexcept {
        constexpr double knee = 6.0;
        const double slope = 1.0 - 1.0 / std::max(1.0, cur_.ratio);
        if (over <= -knee * 0.5) return 0.0;
        if (over >= knee * 0.5) return over * slope;
        const double t = over + knee * 0.5;
        return slope * t * t / (2.0 * knee);
    }

    void step() noexcept {
        const Params& p = target_;
        cur_.input = dbToGain(p.inputDb);
        cur_.drive = dbToGain(p.driveDb);
        cur_.warmth = std::clamp(p.warmth, 0.0, 1.0);
        cur_.ceiling = dbToGain(std::clamp(p.ceilingDb, -12.0, 0.0));
        cur_.clipThreshold = cur_.ceiling * dbToGain(clipHeadroomDb(p.clip));
        cur_.width = std::clamp(p.width, 0.0, 2.0);
        bool anySolo = false;
        for (bool s : p.solo) anySolo = anySolo || s;
        for (size_t b = 0; b < kDynBands; ++b) {
            cur_.threshold[b] = p.bandThresholdDb[b];
            cur_.bandGain[b] = p.bandGainDb[b];
            cur_.bandMute[b] = anySolo && !p.solo[b] ? 0.0 : 1.0;
        }
        cur_.dynOn = p.dynOn ? 1.0 : 0.0;
        cur_.ratio = p.ratio;
        attackCoef_ = 1.0 - std::exp(-1.0 / (std::max(0.1, p.attackMs) * 0.001 * fs_));
        releaseCoef_ = 1.0 - std::exp(-1.0 / (std::max(1.0, p.releaseMs) * 0.001 * fs_));
        cur_.limiterRelease = std::max(0.001, p.limiterReleaseMs * 0.001);
        cur_.autoRelease = p.autoRelease ? 1.0 : 0.0;
        cur_.compare = p.compare ? 1.0 : 0.0;
        cur_.ditherMode = p.dither;

        // Filters glide in the log of frequency and in dB, so a sweep sounds even and never clicks.
        const double k = snap_ ? 1.0 : stepSmooth_;
        auto glideLog = [k](double& v, double target) { v = std::exp(std::log(v) + k * (std::log(target) - std::log(v))); };
        auto glide = [k](double& v, double target) { v += k * (target - v); };
        const double nyq = fs_ * 0.45;
        glideLog(g_.lowCut, std::min(nyq, lowCutInternalHz(p.lowCutHz)));
        glideLog(g_.xLow, std::clamp(p.xLowHz, 20.0, nyq));
        glideLog(g_.xHigh, std::clamp(std::max(p.xHighHz, p.xLowHz * 1.5), 30.0, nyq));
        glideLog(g_.bassMono, std::min(nyq, p.bassMonoHz <= kBassMonoOffHz ? 4.0 : p.bassMonoHz));
        for (size_t b = 0; b < kEqBands; ++b) {
            if (snap_) g_.hz[b] = p.eqHz[b], g_.q[b] = p.eqQ[b];
            glideLog(g_.hz[b], std::clamp(p.eqHz[b], 10.0, nyq));
            glideLog(g_.q[b], std::clamp(p.eqQ[b], 0.1, 18.0));
            glide(g_.dbM[b], p.eqMode[b] != EqMode::Side ? p.eqDb[b] : 0.0);
            glide(g_.dbS[b], p.eqMode[b] != EqMode::Mid ? p.eqDb[b] : 0.0);
            eqM_[b].c = eqBandCoefs(static_cast<int>(b), fs_, g_.hz[b], g_.q[b], g_.dbM[b]);
            eqS_[b].c = eqBandCoefs(static_cast<int>(b), fs_, g_.hz[b], g_.q[b], g_.dbS[b]);
        }
        lowCut_[0].c = lowCut_[1].c = Coefs::highPass(fs_, g_.lowCut, std::sqrt(0.5));
        for (size_t c = 0; c < 2; ++c) {
            split1_[c].set(fs_, g_.xLow);
            split2_[c].set(fs_, g_.xHigh);
            lowPhase_[c].set(fs_, g_.xHigh);
        }
        monoMid_.set(fs_, g_.bassMono);
        monoSide_.set(fs_, g_.bassMono);

        if (snap_) {
            // A fresh start begins where the controls are, not with a fade from defaults.
            input_ = cur_.input;
            drive_ = cur_.drive;
            warmth_ = cur_.warmth;
            clipAt_ = cur_.clipThreshold;
            ceiling_ = cur_.ceiling;
            width_ = cur_.width;
            compare_ = cur_.compare;
            for (size_t b = 0; b < kDynBands; ++b) bandLevel_[b] = cur_.bandMute[b] * (cur_.dynOn > 0.5 ? dbToGain(cur_.bandGain[b]) : 1.0);
            snap_ = false;
        }
    }

    // Triangular dither of one bit, with the error fed back once in the shaped mode.
    double dither(double x, size_t c) noexcept {
        const int bits = cur_.ditherMode == Dither::Bits24 ? 24 : 16;
        const double q = std::ldexp(1.0, -(bits - 1));
        const double v = cur_.ditherMode == Dither::Bits16Shaped ? x - ditherError_[c] : x;
        const double noise = (random() - random()) * q;
        const double y = std::round((v + noise) / q) * q;
        ditherError_[c] = cur_.ditherMode == Dither::Bits16Shaped ? y - v : 0.0;
        return std::clamp(y, -1.0, 1.0 - q);
    }
    double random() noexcept {
        seed_ = seed_ * 1664525u + 1013904223u;
        return static_cast<double>(seed_ >> 8) * (1.0 / 16777216.0);
    }

    void publish(const float* inPk, const float* outPk, float limHold, float clipHold, double tpBlock) noexcept {
        auto keepMax = [](std::atomic<float>& a, float v) {
            if (v > a.load(std::memory_order_relaxed)) a.store(v, std::memory_order_relaxed);
        };
        for (size_t c = 0; c < 2; ++c) {
            keepMax(meters.inPeak[c], inPk[c]);
            keepMax(meters.outPeak[c], outPk[c]);
        }
        truePeakMax_ = std::max(truePeakMax_, tpBlock);
        meters.truePeakMaxDb.store(static_cast<float>(gainToDb(truePeakMax_ + 1e-12)), std::memory_order_relaxed);
        keepMax(meters.truePeakDb, static_cast<float>(gainToDb(tpBlock + 1e-12)));
        meters.momentary.store(static_cast<float>(outMeter_.momentary()), std::memory_order_relaxed);
        meters.shortTerm.store(static_cast<float>(outMeter_.shortTerm()), std::memory_order_relaxed);
        meters.integrated.store(static_cast<float>(outMeter_.integrated()), std::memory_order_relaxed);
        meters.range.store(static_cast<float>(outMeter_.range()), std::memory_order_relaxed);
        meters.seconds.store(static_cast<float>(outMeter_.secondsMeasured()), std::memory_order_relaxed);
        meters.inShortTerm.store(static_cast<float>(inMeter_.shortTerm()), std::memory_order_relaxed);
        for (size_t b = 0; b < kDynBands; ++b) {
            keepMax(meters.bandGrDb[b], static_cast<float>(grBlock_[b]));
            grBlock_[b] = 0.0;
        }
        meters.limiterGrDb.store(static_cast<float>(gainToDb(limiter_.gain())), std::memory_order_relaxed);
        if (limHold < meters.limiterGrHoldDb.load(std::memory_order_relaxed)) meters.limiterGrHoldDb.store(limHold, std::memory_order_relaxed);
        keepMax(meters.clipDb, std::max(0.0f, clipHold));
        const double den = std::sqrt(corrLL_ * corrRR_);
        meters.correlation.store(den > 1e-12 ? static_cast<float>(corrLR_ / den) : 1.0f, std::memory_order_relaxed);

        // The original plays as loud as the master: the gap in short-term loudness, followed slowly.
        const double in = inMeter_.shortTerm(), out = outMeter_.shortTerm();
        if (in > -60.0 && out > -60.0) matchDb_ += 0.02 * ((out - in) - matchDb_);
        matchDb_ = std::clamp(matchDb_, -24.0, 24.0);
        matchGain_ = dbToGain(matchDb_);
        meters.matchDb.store(static_cast<float>(matchDb_), std::memory_order_relaxed);
    }

    double fs_ = 48000.0;
    Params target_;
    Current cur_;
    Glide g_;
    bool snap_ = true;
    int counter_ = 0;
    std::atomic<bool> resetRequested_{ false };
    double stepSmooth_ = 0.1, sampleSmooth_ = 0.001, envCoef_ = 0.01, corrCoef_ = 0.0001, dcCoef_ = 0.999;
    double attackCoef_ = 0.001, releaseCoef_ = 0.0001;
    double input_ = 1.0, drive_ = 1.0, warmth_ = 0.0, clipAt_ = 16.0, ceiling_ = 0.89, width_ = 1.0, compare_ = 0.0;
    double matchDb_ = 0.0, matchGain_ = 1.0;

    std::array<Biquad, kEqBands> eqM_{}, eqS_{};
    std::array<Biquad, 2> lowCut_{};
    std::array<LR4, 2> split1_{}, split2_{}, lowPhase_{};
    LR4 monoMid_, monoSide_;
    std::array<double, kDynBands> bandEnv_{}, bandGr_{}, bandLevel_{ 1.0, 1.0, 1.0 }, grBlock_{};
    std::array<Oversampler, 2> over_{};
    std::array<double, 2> dcX_{}, dcY_{}, ditherError_{};
    uint32_t seed_ = 0x2545f491u;
    Limiter limiter_;
    LoudnessMeter inMeter_, outMeter_;
    std::array<TruePeak, 2> outTp_{};
    double truePeakMax_ = 0.0;
    double corrLR_ = 0.0, corrLL_ = 0.0, corrRR_ = 0.0;
    std::array<std::vector<double>, 2> dry_{};
    int dryDelay_ = 0, dryPos_ = 0;
    std::vector<float> mono_;
};

} // namespace szl
