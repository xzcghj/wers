// Filters of the mastering chain. Everything runs in double: at 10-30 Hz a float biquad rounds its feedback
// into audible rumble, and on a master that is never acceptable.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>

namespace szl {

inline constexpr double kPi = 3.14159265358979323846;

inline double dbToGain(double db) noexcept { return std::pow(10.0, db / 20.0); }
inline double gainToDb(double g) noexcept { return 20.0 * std::log10(std::max(1e-12, g)); }

struct Coefs {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    static Coefs unity() noexcept { return {}; }

    // The usual cookbook designs, with the frequency kept below Nyquist so a high setting at 44,1 kHz stays stable.
    static double omega(double fs, double hz) noexcept { return 2.0 * kPi * std::clamp(hz, 1.0, fs * 0.49) / fs; }

    static Coefs peak(double fs, double hz, double q, double db) noexcept {
        const double a = std::pow(10.0, db / 40.0), w = omega(fs, hz), alpha = std::sin(w) / (2.0 * q), c = std::cos(w);
        return norm(1.0 + alpha * a, -2.0 * c, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * c, 1.0 - alpha / a);
    }
    // Shelves with a Q: 0,707 is the plain shelf, higher adds the small bump and dip of a classic console shelf.
    static Coefs lowShelf(double fs, double hz, double q, double db) noexcept {
        const double a = std::pow(10.0, db / 40.0), w = omega(fs, hz), c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        const double sa = 2.0 * std::sqrt(a) * alpha;
        return norm(a * ((a + 1) - (a - 1) * c + sa), 2 * a * ((a - 1) - (a + 1) * c), a * ((a + 1) - (a - 1) * c - sa),
                    (a + 1) + (a - 1) * c + sa, -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - sa);
    }
    static Coefs highShelf(double fs, double hz, double q, double db) noexcept {
        const double a = std::pow(10.0, db / 40.0), w = omega(fs, hz), c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        const double sa = 2.0 * std::sqrt(a) * alpha;
        return norm(a * ((a + 1) + (a - 1) * c + sa), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - sa),
                    (a + 1) - (a - 1) * c + sa, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - sa);
    }
    static Coefs highPass(double fs, double hz, double q) noexcept {
        const double w = omega(fs, hz), c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        return norm((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }
    static Coefs lowPass(double fs, double hz, double q) noexcept {
        const double w = omega(fs, hz), c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        return norm((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }
    static Coefs norm(double b0, double b1, double b2, double a0, double a1, double a2) noexcept {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    // The response at one frequency, for drawing the curve and for tests.
    std::complex<double> response(double fs, double hz) const noexcept {
        const double w = 2.0 * kPi * hz / fs;
        const std::complex<double> z1 = std::polar(1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
    double magnitudeDb(double fs, double hz) const noexcept { return gainToDb(std::abs(response(fs, hz))); }
};

// Transposed direct form II.
struct Biquad {
    Coefs c;
    double s1 = 0.0, s2 = 0.0;
    double run(double x) noexcept {
        const double y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2;
        s2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void reset() noexcept { s1 = s2 = 0.0; }
};

// Linkwitz-Riley 4th order: two Butterworth sections. Low and high add up to an allpass, so bands sum flat.
struct LR4 {
    Biquad lp1, lp2, hp1, hp2;
    void set(double fs, double hz) noexcept {
        const auto l = Coefs::lowPass(fs, hz, std::sqrt(0.5)), h = Coefs::highPass(fs, hz, std::sqrt(0.5));
        lp1.c = lp2.c = l;
        hp1.c = hp2.c = h;
    }
    void split(double x, double& low, double& high) noexcept {
        low = lp2.run(lp1.run(x));
        high = hp2.run(hp1.run(x));
    }
    // The same phase as low + high, for the parts of a signal that are not split here.
    double allpass(double x) noexcept {
        double l, h;
        split(x, l, h);
        return l + h;
    }
    void reset() noexcept {
        lp1.reset();
        lp2.reset();
        hp1.reset();
        hp2.reset();
    }
};

// A one-pole smoother towards a target, with its time constant in seconds.
struct Smoother {
    double value = 0.0, coef = 1.0;
    void setTime(double fs, double seconds) noexcept { coef = 1.0 - std::exp(-1.0 / std::max(1.0, seconds * fs)); }
    double next(double target) noexcept { return value += coef * (target - value); }
};

} // namespace szl
