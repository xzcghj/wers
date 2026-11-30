// Four times the sample rate for the stages that bend the waveform (warmth and clip), so their new harmonics
// do not fold back down as aliasing. The half-band filters are polyphase IIR: two chains of first-order
// allpasses whose sum is an elliptic low-pass. They delay by a sample or two, which nobody needs to report.
#pragma once
#include <array>
#include <cmath>

namespace szl {

// Allpass coefficients of a polyphase half-band low-pass, the classic elliptic design.
inline void designHalfBand(double* coefs, int count, double transition) {
    const double pi = 3.14159265358979323846;
    double k = std::tan((1.0 - transition * 2.0) * pi / 4.0);
    k *= k;
    const double kk = std::pow(1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - kk) / (1.0 + kk);
    const double e2 = e * e, e4 = e2 * e2;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const int order = count * 2 + 1;
    for (int index = 0; index < count; ++index) {
        const int c = index + 1;
        double num = 0.0, term = 0.0;
        int sign = 1;
        for (int i = 0; i < 64; ++i) {
            term = std::pow(q, static_cast<double>(i * (i + 1))) * std::sin((i * 2 + 1) * c * pi / order) * sign;
            num += term;
            sign = -sign;
            if (std::abs(term) < 1e-100) break;
        }
        double den = 0.0;
        sign = -1;
        for (int i = 1; i < 64; ++i) {
            term = std::pow(q, static_cast<double>(i * i)) * std::cos(i * 2 * c * pi / order) * sign;
            den += term;
            sign = -sign;
            if (std::abs(term) < 1e-100) break;
        }
        const double ww = num * std::pow(q, 0.25) / (den + 0.5);
        const double wwsq = ww * ww;
        const double x = std::sqrt((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
        coefs[index] = (1.0 - x) / (1.0 + x);
    }
}

template <int N>
struct AllpassChain {
    std::array<double, N> c{}, x1{}, y1{};
    double run(double x) noexcept {
        for (size_t i = 0; i < static_cast<size_t>(N); ++i) {
            const double y = c[i] * (x - y1[i]) + x1[i];
            x1[i] = x;
            y1[i] = y;
            x = y;
        }
        return x;
    }
    void reset() noexcept {
        x1.fill(0.0);
        y1.fill(0.0);
    }
};

template <int Coefs>
struct HalfBand {
    AllpassChain<Coefs / 2> even, odd;
    void set(const double* coefs) noexcept {
        for (size_t i = 0; i < static_cast<size_t>(Coefs / 2); ++i) {
            even.c[i] = coefs[2 * i];
            odd.c[i] = coefs[2 * i + 1];
        }
    }
    void up(double x, double& first, double& second) noexcept {
        first = even.run(x);
        second = odd.run(x);
    }
    double down(double first, double second) noexcept { return 0.5 * (even.run(second) + odd.run(first)); }
    void reset() noexcept {
        even.reset();
        odd.reset();
    }
};

class Oversampler {
public:
    static constexpr int kFactor = 4, kOuterCoefs = 8, kInnerCoefs = 4;

    void prepare() noexcept {
        double outer[kOuterCoefs], inner[kInnerCoefs];
        designHalfBand(outer, kOuterCoefs, 0.04);
        designHalfBand(inner, kInnerCoefs, 0.12);
        upOuter_.set(outer);
        downOuter_.set(outer);
        upInner_.set(inner);
        downInner_.set(inner);
        reset();
    }
    void reset() noexcept {
        upOuter_.reset();
        downOuter_.reset();
        upInner_.reset();
        downInner_.reset();
    }
    // One sample in, `shape` applied to each of the four faster samples, one sample out.
    template <typename Shape>
    double process(double x, Shape&& shape) noexcept {
        double a, b, s[4];
        upOuter_.up(x, a, b);
        upInner_.up(a, s[0], s[1]);
        upInner_.up(b, s[2], s[3]);
        for (double& v : s) v = shape(v);
        const double a2 = downInner_.down(s[0], s[1]);
        const double b2 = downInner_.down(s[2], s[3]);
        return downOuter_.down(a2, b2);
    }
private:
    HalfBand<kOuterCoefs> upOuter_, downOuter_;
    HalfBand<kInnerCoefs> upInner_, downInner_;
};

} // namespace szl
