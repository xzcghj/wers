// Tests of the Szlif mastering chain on its own, without JUCE: tone, dynamics, stereo, the limiter's
// true-peak promise, loudness as the standard measures it, and safety.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "AllocationCount.h"
#include "Szlif.h"
#include "TestAudio.h"
#include <functional>
#include <vector>

WERS_COUNT_ALLOCATIONS()

using namespace szl;

namespace {

constexpr double kFs = 48000.0;

struct Rng {
    uint32_t state;
    explicit Rng(uint32_t seed) : state(seed * 2654435761u + 1u) {}
    double unit() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double>(state) / 4294967296.0;
    }
};

using Signal = std::vector<float>;

Signal sine(double hz, double seconds, double amp, double fs = kFs, double phase = 0.0) {
    Signal v(static_cast<size_t>(fs * seconds));
    for (size_t i = 0; i < v.size(); ++i) v[i] = static_cast<float>(amp * std::sin(2.0 * kPi * hz * static_cast<double>(i) / fs + phase));
    return v;
}
double fromDb(double db) { return std::pow(10.0, db / 20.0); }
double toDb(double g) { return 20.0 * std::log10(std::max(1e-12, g)); }
double rms(const Signal& x, size_t from, size_t to) {
    double s = 0.0;
    for (size_t i = from; i < to; ++i) s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(std::max<size_t>(1, to - from)));
}
double peakOf(const Signal& x, size_t from = 0, size_t to = 0) {
    if (to == 0) to = x.size();
    double p = 0.0;
    for (size_t i = from; i < to; ++i) p = std::max(p, static_cast<double>(std::abs(x[i])));
    return p;
}

// True peak measured independently of the plugin: 16 times oversampling with a long windowed sinc.
double truePeak16(const Signal& x, size_t from) {
    constexpr int kOver = 16, kHalf = 48;
    double best = 0.0;
    for (size_t i = from + kHalf; i + kHalf < x.size(); ++i) {
        best = std::max(best, static_cast<double>(std::abs(x[i])));
        for (int p = 1; p < kOver; ++p) {
            const double frac = static_cast<double>(p) / kOver;
            double sum = 0.0;
            for (int k = -kHalf + 1; k <= kHalf; ++k) {
                const double t = frac - k;
                const double w = 0.5 + 0.5 * std::cos(kPi * t / kHalf);
                sum += x[static_cast<size_t>(static_cast<long long>(i) + k)] * std::sin(kPi * t) / (kPi * t) * w;
            }
            best = std::max(best, std::abs(sum));
        }
    }
    return best;
}

// The chain with nothing switched on: the limiter at -1 dBTP, which quiet tests never reach.
Params neutral() { return Params{}; }

struct Rig {
    Engine engine;
    explicit Rig(const Params& p, double fs = kFs, int maxBlock = 512) {
        engine.prepare(fs, maxBlock);
        engine.setParams(p);
    }
    // Stereo in place, in blocks of changing size up to 512.
    void run(Signal& l, Signal& r, Signal* dryL = nullptr, Signal* dryR = nullptr) {
        size_t at = 0;
        int k = 0;
        while (at < l.size()) {
            const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(512 - (k++ % 4) * 101), l.size() - at));
            engine.process(l.data() + at, r.data() + at, n, dryL ? dryL->data() + at : nullptr, dryR ? dryR->data() + at : nullptr);
            at += static_cast<size_t>(n);
        }
    }
};

// Output level over input level of a sine on both sides, after it settles.
double gainAt(const Params& p, double hz, double levelDb = -20.0, double fs = kFs) {
    Rig rig(p, fs);
    auto l = sine(hz, 1.0, fromDb(levelDb), fs), r = l;
    const auto in = l;
    rig.run(l, r);
    const size_t from = l.size() / 2;
    return toDb(rms(l, from, l.size()) / rms(in, from, in.size()));
}

// The same for a signal only in the sides (left = -right): what the side of the master does.
double sideGainAt(const Params& p, double hz, double levelDb = -20.0) {
    Rig rig(p);
    auto l = sine(hz, 1.0, fromDb(levelDb));
    Signal r(l.size());
    for (size_t i = 0; i < l.size(); ++i) r[i] = -l[i];
    const auto in = l;
    rig.run(l, r);
    const size_t from = l.size() / 2;
    Signal side(l.size());
    for (size_t i = 0; i < l.size(); ++i) side[i] = 0.5f * (l[i] - r[i]);
    return toDb(rms(side, from, side.size()) / rms(in, from, in.size()));
}

} // namespace

TEST_CASE("the neutral chain is flat across the audio band") {
    for (double hz : { 30.0, 60.0, 150.0, 400.0, 1000.0, 3000.0, 6000.0, 10000.0, 15000.0, 18000.0 }) {
        const double g = gainAt(neutral(), hz);
        INFO("at " << hz << " Hz: " << g << " dB");
        CHECK(std::abs(g) < 0.1);
    }
}

TEST_CASE("the latency is what the engine reports, and the dry path lines up with it") {
    Rig rig(neutral());
    Signal l(8192, 0.0f), r(8192, 0.0f), dl(8192), dr(8192);
    l[1000] = r[1000] = 0.5f;
    rig.run(l, r, &dl, &dr);
    size_t dryAt = 0;
    for (size_t i = 0; i < dl.size(); ++i)
        if (std::abs(dl[i]) > 0.4f) dryAt = i;
    CHECK(dryAt == 1000 + static_cast<size_t>(rig.engine.latency()));
    // The master's impulse lands within a few samples of it: the crossovers add only phase, no delay.
    size_t wetAt = 0;
    double best = 0.0;
    for (size_t i = 0; i < l.size(); ++i)
        if (std::abs(l[i]) > best) best = std::abs(l[i]), wetAt = i;
    CHECK(wetAt >= dryAt);
    CHECK(wetAt <= dryAt + 8);
    CHECK(rig.engine.latency() == static_cast<int>(std::lround(0.002 * kFs)) - 1 + TruePeak::kDelay);
}

TEST_CASE("each EQ band does what its curve says") {
    Params p = neutral();
    p.eqDb = { 4.0, -3.0, 5.0, 3.0 };
    p.eqHz = { 100.0, 400.0, 3000.0, 10000.0 };
    p.eqQ = { 0.7, 1.2, 0.8, 0.7 };
    p.lowCutHz = 30.0;
    for (double hz : { 20.0, 50.0, 100.0, 250.0, 400.0, 1000.0, 3000.0, 6000.0, 12000.0, 16000.0 }) {
        const double expected = eqResponseDb(p, kFs, hz, false);
        const double got = gainAt(p, hz, -30.0);
        INFO(hz << " Hz: expected " << expected << ", got " << got);
        CHECK(std::abs(got - expected) < 0.15);
    }
    // The drawn curve itself matches what the bands are set to.
    CHECK(eqResponseDb(p, kFs, 3000.0, false) == doctest::Approx(5.0).epsilon(0.08));
    CHECK(eqResponseDb(p, kFs, 400.0, false) == doctest::Approx(-3.0).epsilon(0.08));
}

TEST_CASE("an EQ band set to the middle leaves the sides alone, and the other way round") {
    Params p = neutral();
    p.eqDb[2] = 6.0;
    p.eqHz[2] = 2000.0;
    p.eqMode[2] = EqMode::Mid;
    CHECK(gainAt(p, 2000.0) == doctest::Approx(6.0).epsilon(0.03));
    CHECK(std::abs(sideGainAt(p, 2000.0)) < 0.1);
    p.eqMode[2] = EqMode::Side;
    CHECK(std::abs(gainAt(p, 2000.0)) < 0.1);
    CHECK(sideGainAt(p, 2000.0) == doctest::Approx(6.0).epsilon(0.03));
}

TEST_CASE("the three dynamics bands sum flat when nothing compresses") {
    Params p = neutral();
    p.dynOn = true;
    p.bandThresholdDb = { 0.0, 0.0, 0.0 };
    p.xLowHz = 200.0;
    p.xHighHz = 2500.0;
    for (double hz : { 40.0, 150.0, 200.0, 260.0, 1000.0, 2500.0, 3500.0, 12000.0 }) {
        const double g = gainAt(p, hz, -30.0);
        INFO(hz << " Hz: " << g);
        CHECK(std::abs(g) < 0.1);
    }
}

TEST_CASE("a dynamics band compresses its own frequencies and no others") {
    Params p = neutral();
    p.dynOn = true;
    p.ratio = 4.0;
    p.attackMs = 5.0;
    p.releaseMs = 400.0;
    p.bandThresholdDb = { -30.0, 0.0, 0.0 };
    // A sine at -10 dBFS reads -13 dB by power: 17 dB over, 3/4 of it taken away.
    const double low = gainAt(p, 60.0, -10.0);
    MESSAGE("60 Hz: " << low << " dB");
    CHECK(low == doctest::Approx(-12.75).epsilon(0.1));
    CHECK(std::abs(gainAt(p, 5000.0, -10.0)) < 0.2);
    // Band gain lifts its band only.
    p.bandThresholdDb = { 0.0, 0.0, 0.0 };
    p.bandGainDb = { 0.0, 0.0, 3.0 };
    CHECK(gainAt(p, 8000.0, -30.0) == doctest::Approx(3.0).epsilon(0.05));
    CHECK(std::abs(gainAt(p, 300.0, -30.0)) < 0.15);
    // Switched off, nothing compresses and the band gains do nothing.
    p.dynOn = false;
    CHECK(std::abs(gainAt(p, 8000.0, -30.0)) < 0.1);
}

TEST_CASE("solo plays only the soloed band") {
    Params p = neutral();
    p.solo = { false, true, false };
    CHECK(std::abs(gainAt(p, 800.0, -20.0)) < 0.3);
    CHECK(gainAt(p, 50.0, -20.0) < -24.0);
    CHECK(gainAt(p, 12000.0, -20.0) < -24.0);
}

TEST_CASE("width moves only the sides above the mono bass, and the mono sum never changes") {
    Params p = neutral();
    p.width = 2.0;
    p.bassMonoHz = 150.0;
    CHECK(sideGainAt(p, 2000.0) == doctest::Approx(6.02).epsilon(0.03));
    CHECK(sideGainAt(p, 40.0) < -24.0);
    for (double hz : { 40.0, 150.0, 1000.0, 8000.0 }) CHECK(std::abs(gainAt(p, hz)) < 0.1);
    p.width = 0.0;
    CHECK(sideGainAt(p, 2000.0) < -60.0);
}

TEST_CASE("the limiter keeps the true peak under the ceiling, measured independently") {
    for (double ceiling : { -1.0, -0.1, -3.0 }) {
        Params p = neutral();
        p.ceilingDb = ceiling;
        p.driveDb = 18.0;
        auto loop = wir::test::demoLoop(kFs, 4.0);
        Signal l = loop.l, r = loop.r;
        Rig rig(p);
        rig.run(l, r);
        const size_t from = static_cast<size_t>(0.1 * kFs);
        const double tp = toDb(std::max(truePeak16(l, from), truePeak16(r, from)));
        const double sp = toDb(std::max(peakOf(l, from), peakOf(r, from)));
        MESSAGE("ceiling " << ceiling << ": true peak " << tp << " dBTP, sample peak " << sp);
        CHECK(sp <= ceiling + 1e-4);
        CHECK(tp <= ceiling + 0.05);
        // It is really loud: within half a dB of the ceiling most of the time.
        CHECK(sp > ceiling - 0.5);
    }
}

TEST_CASE("the limiter catches a peak that lies between the samples") {
    // A quarter of the sample rate at 45 degrees: the samples read -3 dB while the wave reaches full scale.
    Params p = neutral();
    p.ceilingDb = -1.0;
    Signal l = sine(kFs / 4.0, 1.0, 1.0, kFs, kPi / 4.0), r = l;
    CHECK(toDb(peakOf(l)) == doctest::Approx(-3.01).epsilon(0.01));
    Rig rig(p);
    rig.run(l, r);
    const double tp = toDb(truePeak16(l, static_cast<size_t>(0.2 * kFs)));
    MESSAGE("true peak " << tp);
    CHECK(tp <= -0.9);
    CHECK(tp >= -1.6);
}

TEST_CASE("below the ceiling the limiter does nothing at all") {
    Params p = neutral();
    p.ceilingDb = -1.0;
    Rig rig(p);
    Signal l = sine(1000.0, 1.0, fromDb(-3.0)), r = l;
    rig.run(l, r);
    CHECK(rig.engine.meters.limiterGrHoldDb.load() > -0.001f);
}

TEST_CASE("loudness reads -23 LUFS for the reference tone, and the true peak between samples") {
    Rig rig(neutral());
    Signal l = sine(1000.0, 6.0, fromDb(-23.0)), r = l;
    rig.run(l, r);
    const auto& m = rig.engine.meters;
    CHECK(m.momentary.load() == doctest::Approx(-23.0).epsilon(0.005));
    CHECK(m.shortTerm.load() == doctest::Approx(-23.0).epsilon(0.005));
    CHECK(m.integrated.load() == doctest::Approx(-23.0).epsilon(0.005));
    CHECK(m.range.load() < 0.2f);

    LoudnessMeter meter;
    meter.prepare(kFs);
    TruePeak tp;
    const auto between = sine(kFs / 4.0, 1.0, 1.0, kFs, kPi / 4.0);
    double best = 0.0;
    for (float v : between) {
        meter.process(v, v);
        best = std::max(best, tp.push(v));
    }
    CHECK(toDb(best) == doctest::Approx(0.0).epsilon(0.3));
}

TEST_CASE("loudness follows the standard at other sample rates") {
    for (double fs : { 44100.0, 96000.0, 192000.0 }) {
        LoudnessMeter meter;
        meter.prepare(fs);
        const auto x = sine(1000.0, 4.0, fromDb(-23.0), fs);
        for (float v : x) meter.process(v, v);
        INFO(fs);
        CHECK(meter.integrated() == doctest::Approx(-23.0).epsilon(0.005));
    }
}

TEST_CASE("the gates: quiet parts do not pull the integrated loudness down, the range measures the spread") {
    // EBU Tech 3341, case 3: -36 LUFS for 10 s, -23 for 60 s, -36 for 10 s reads -23.
    LoudnessMeter meter;
    meter.prepare(kFs);
    for (double db : { -36.0, -23.0, -36.0 }) {
        const auto x = sine(1000.0, db > -30.0 ? 60.0 : 10.0, fromDb(db));
        for (float v : x) meter.process(v, v);
    }
    CHECK(meter.integrated() == doctest::Approx(-23.0).epsilon(0.005));
    // Silence is gated away completely.
    LoudnessMeter quiet;
    quiet.prepare(kFs);
    const auto tone = sine(1000.0, 5.0, fromDb(-20.0));
    for (float v : tone) quiet.process(v, v);
    for (int i = 0; i < static_cast<int>(5.0 * kFs); ++i) quiet.process(0.0, 0.0);
    // The few blocks that straddle the end count as the standard says: within 0,2 LU.
    CHECK(quiet.integrated() == doctest::Approx(-20.0).epsilon(0.01));
    // EBU Tech 3342, case 1: 20 s at -20 then 20 s at -30 has a range of 10 LU.
    LoudnessMeter range;
    range.prepare(kFs);
    for (double db : { -20.0, -30.0 }) {
        const auto x = sine(1000.0, 20.0, fromDb(db));
        for (float v : x) range.process(v, v);
    }
    CHECK(range.range() == doctest::Approx(10.0).epsilon(0.1));
    // Starting again forgets the past.
    range.resetIntegrated();
    const auto again = sine(1000.0, 10.0, fromDb(-14.0));
    for (float v : again) range.process(v, v);
    CHECK(range.integrated() == doctest::Approx(-14.0).epsilon(0.005));
}

TEST_CASE("the comparison plays the original exactly as loud as the master") {
    Params p = neutral();
    p.driveDb = 8.0;
    p.ceilingDb = -0.1;
    Rig rig(p);
    Signal l = sine(500.0, 8.0, fromDb(-30.0)), r = l;
    rig.run(l, r);
    const double master = rms(l, l.size() - 48000, l.size());
    CHECK(rig.engine.meters.matchDb.load() == doctest::Approx(8.0).epsilon(0.03));
    p.compare = true;
    rig.engine.setParams(p);
    Signal l2 = sine(500.0, 1.0, fromDb(-30.0)), r2 = l2, dl(l2.size()), dr(l2.size());
    rig.run(l2, r2, &dl, &dr);
    const double compared = rms(l2, l2.size() / 2, l2.size());
    CHECK(toDb(compared / master) == doctest::Approx(0.0).epsilon(0.05) );
    // And it is the original: the delayed dry signal times the match.
    const double g = fromDb(rig.engine.meters.matchDb.load());
    double err = 0.0;
    for (size_t i = l2.size() / 2; i < l2.size(); ++i) err = std::max(err, std::abs(l2[i] - g * dl[i]));
    CHECK(err < 1e-3);
}

TEST_CASE("warmth adds harmonics without changing quiet levels much, the clip catches what goes over") {
    Params p = neutral();
    p.warmth = 1.0;
    // Quiet audio goes through almost untouched.
    CHECK(std::abs(gainAt(p, 1000.0, -40.0)) < 0.2);
    // Loud audio gets harmonics.
    Rig rig(p);
    Signal l = sine(1000.0, 1.0, fromDb(-6.0)), r = l;
    p.ceilingDb = 0.0;
    rig.engine.setParams(p);
    rig.run(l, r);
    // Second harmonic by correlation with a 2 kHz sine.
    double re = 0.0, im = 0.0;
    for (size_t i = l.size() / 2; i < l.size(); ++i) {
        re += l[i] * std::cos(2.0 * kPi * 2000.0 * i / kFs);
        im += l[i] * std::sin(2.0 * kPi * 2000.0 * i / kFs);
    }
    const double h2 = 2.0 * std::sqrt(re * re + im * im) / (l.size() / 2);
    MESSAGE("second harmonic " << toDb(h2) << " dBFS");
    CHECK(toDb(h2) > -50.0);

    Params c = neutral();
    c.clip = 1.0;
    c.ceilingDb = -6.0;
    Rig clipRig(c);
    Signal cl = sine(1000.0, 1.0, fromDb(0.0)), cr = cl;
    clipRig.run(cl, cr);
    CHECK(clipRig.engine.meters.clipDb.load() > 3.0f);
    CHECK(toDb(peakOf(cl, cl.size() / 2)) <= -6.0 + 1e-4);
}

TEST_CASE("16-bit dither quantises to 16 bits with a low, even noise") {
    Params p = neutral();
    p.dither = Dither::Bits16;
    Rig rig(p);
    Signal l = sine(1000.0, 0.5, fromDb(-20.0)), r = l;
    rig.run(l, r);
    const double q = 1.0 / 32768.0;
    for (size_t i = l.size() / 2; i < l.size(); i += 97) {
        const double steps = l[i] / q;
        CHECK(std::abs(steps - std::round(steps)) < 1e-3);
    }
    // On silence: noise around -96 dBFS, never more than two steps.
    Rig silent(p);
    Signal z(24000, 0.0f), z2 = z;
    silent.run(z, z2);
    CHECK(peakOf(z) <= 2.0 * q + 1e-9);
    CHECK(rms(z, 0, z.size()) > 0.0);
}

TEST_CASE("moving every control while it plays does not click") {
    const auto in = sine(150.0, 8.0, 0.25);
    Rng rng(11);
    Engine e;
    e.prepare(kFs, 512);
    Params p = neutral();
    e.setParams(p);
    Signal l = in, r = in;
    const size_t block = 480;
    for (size_t at = 0; at + block <= in.size(); at += block) {
        if ((at / block) % 5 == 0) {
            p.inputDb = -6.0 + 12.0 * rng.unit();
            p.lowCutHz = 10.0 + 60.0 * rng.unit();
            for (size_t b = 0; b < kEqBands; ++b) {
                p.eqDb[b] = -6.0 + 12.0 * rng.unit();
                p.eqHz[b] = 40.0 * std::pow(400.0, rng.unit());
                p.eqQ[b] = 0.3 + 3.0 * rng.unit();
                p.eqMode[b] = static_cast<EqMode>(static_cast<int>(rng.unit() * 2.99));
            }
            p.dynOn = rng.unit() < 0.7;
            p.xLowHz = 60.0 + 400.0 * rng.unit();
            p.xHighHz = 1000.0 + 7000.0 * rng.unit();
            for (size_t b = 0; b < kDynBands; ++b) {
                p.bandThresholdDb[b] = -40.0 * rng.unit();
                p.bandGainDb[b] = -6.0 + 12.0 * rng.unit();
                p.solo[b] = rng.unit() < 0.15;
            }
            p.ratio = 1.0 + 3.0 * rng.unit();
            p.attackMs = 1.0 + 99.0 * rng.unit();
            p.releaseMs = 20.0 + 980.0 * rng.unit();
            p.width = 2.0 * rng.unit();
            p.bassMonoHz = 10.0 + 290.0 * rng.unit();
            p.warmth = rng.unit();
            p.clip = rng.unit();
            p.driveDb = 12.0 * rng.unit();
            p.ceilingDb = -3.0 * rng.unit();
            p.limiterReleaseMs = 10.0 + 990.0 * rng.unit();
            p.autoRelease = rng.unit() < 0.5;
            p.compare = rng.unit() < 0.3;
            e.setParams(p);
        }
        e.process(l.data() + at, r.data() + at, static_cast<int>(block), nullptr, nullptr);
    }
    // A 150 Hz sine at this level has a second difference near 0,0024 times its level; a gain step stands out.
    double worst = 0.0;
    for (size_t i = 2; i < l.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(l[i] - 2.0f * l[i - 1] + l[i - 2])));
    MESSAGE("largest second difference: " << worst);
    CHECK(worst < 0.02);
}

TEST_CASE("wild settings stay finite at every sample rate") {
    Rng rng(3);
    for (double fs : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 }) {
        Engine e;
        e.prepare(fs, 256);
        auto loop = wir::test::demoLoop(fs, 1.5);
        for (int trial = 0; trial < 4; ++trial) {
            Params p;
            p.inputDb = 12.0 * rng.unit();
            p.lowCutHz = 10.0 + 290.0 * rng.unit();
            for (size_t b = 0; b < kEqBands; ++b) {
                p.eqDb[b] = rng.unit() < 0.5 ? -18.0 : 18.0;
                p.eqHz[b] = 20.0 * std::pow(1000.0, rng.unit());
                p.eqQ[b] = rng.unit() < 0.5 ? 0.1 : 18.0;
                p.eqMode[b] = static_cast<EqMode>(trial % 3);
            }
            p.dynOn = true;
            p.xLowHz = 20.0 + 980.0 * rng.unit();
            p.xHighHz = 500.0 + 19500.0 * rng.unit();
            p.bandThresholdDb = { -60.0, -60.0, -60.0 };
            p.bandGainDb = { 12.0, -12.0, 12.0 };
            p.ratio = 4.0;
            p.attackMs = 0.1;
            p.releaseMs = 1.0;
            p.width = 2.0;
            p.bassMonoHz = 300.0;
            p.warmth = 1.0;
            p.clip = 1.0;
            p.driveDb = 24.0;
            p.ceilingDb = rng.unit() < 0.5 ? 0.0 : -12.0;
            p.limiterReleaseMs = 1.0;
            p.dither = static_cast<Dither>(trial % 4);
            p.compare = trial == 3;
            e.setParams(p);
            Signal l = loop.l, r = loop.r;
            for (size_t i = 0; i < l.size(); i += 997) l[i] = 8.0f; // nasty spikes
            for (size_t at = 0; at < l.size(); at += 256) {
                const int n = static_cast<int>(std::min<size_t>(256, l.size() - at));
                e.process(l.data() + at, r.data() + at, n, nullptr, nullptr);
            }
            bool finite = true;
            for (size_t i = 0; i < l.size(); ++i) finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
            INFO("fs " << fs << " trial " << trial);
            CHECK(finite);
            // Once the ceiling has glided to its new place, nothing passes it.
            if (!p.compare) CHECK(peakOf(l, static_cast<size_t>(0.2 * fs)) <= fromDb(p.ceilingDb) + 1e-4);
        }
    }
}

TEST_CASE("processing allocates nothing, even while every control changes") {
    Engine e;
    e.prepare(kFs, 512);
    auto loop = wir::test::demoLoop(kFs, 1.0);
    Rng rng(5);
    Params p;
    wers::test::AllocationCounter counter;
    for (size_t at = 0; at + 512 <= loop.l.size(); at += 512) {
        p.dynOn = rng.unit() < 0.5;
        p.eqDb[1] = 6.0 * rng.unit();
        p.driveDb = 10.0 * rng.unit();
        p.dither = static_cast<Dither>(static_cast<int>(rng.unit() * 3.99));
        p.compare = rng.unit() < 0.5;
        e.setParams(p);
        if (rng.unit() < 0.1) e.requestLoudnessReset();
        e.process(loop.l.data() + at, loop.r.data() + at, 512, nullptr, nullptr);
    }
    CHECK(counter.stop() == 0);
}

TEST_CASE("meters see what happens") {
    Params p = neutral();
    p.driveDb = 12.0;
    p.dynOn = true;
    p.bandThresholdDb = { -40.0, -40.0, -40.0 };
    Rig rig(p);
    auto loop = wir::test::demoLoop(kFs, 4.0);
    Signal l = loop.l, r = loop.r;
    rig.run(l, r);
    auto& m = rig.engine.meters;
    CHECK(Meters::take(m.limiterGrHoldDb) < -1.0f);
    CHECK(Meters::take(m.bandGrDb[0]) > 1.0f);
    CHECK(Meters::take(m.outPeak[0]) > 0.5f);
    CHECK(m.truePeakMaxDb.load() <= -0.9f);
    CHECK(m.integrated.load() > -20.0f);
    CHECK(m.correlation.load() > 0.5f);
    // Silence first, so the delayed tail of the music has left, then the reset.
    Signal z(48000, 0.0f), z2 = z;
    rig.run(z, z2);
    rig.engine.requestLoudnessReset();
    Signal q(4800, 0.0f), q2 = q;
    rig.run(q, q2);
    CHECK(m.truePeakMaxDb.load() < -60.0f);
}
