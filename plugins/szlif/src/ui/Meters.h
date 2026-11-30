#pragma once
#include "SzlLook.h"
#include <array>

namespace szl::ui {

// The last minute of short-term loudness, with the target line, behind the big number.
class LoudnessHistory final : public juce::Component {
public:
    static constexpr int kColumns = 300;
    LoudnessHistory() { setInterceptsMouseClicks(false, false); }
    void push(float shortTerm, float target);
    void paint(juce::Graphics&) override;
private:
    std::array<float, kColumns> values_{};
    int head_ = 0, filled_ = 0;
    float target_ = -14.0f;
};

// A horizontal bar on a loudness scale, with the target marked.
class LoudnessBar final : public juce::Component {
public:
    explicit LoudnessBar(const juce::String& name) : name_(name) { setInterceptsMouseClicks(false, false); }
    void set(float lufs, float target);
    void paint(juce::Graphics&) override;
private:
    juce::String name_;
    float lufs_ = -100.0f, target_ = -14.0f;
};

// The limiter at work over the last few seconds: output level as grey columns, the gain it takes as a
// coral line hanging from the top.
class LimiterView final : public juce::Component {
public:
    static constexpr int kColumns = 240;
    LimiterView() { setInterceptsMouseClicks(false, false); }
    void push(float peakDb, float gainDb, float ceilingDb);
    void paint(juce::Graphics&) override;
private:
    std::array<float, kColumns> peak_{}, gain_{};
    int head_ = 0;
    float ceiling_ = -1.0f;
};

// Two peak bars, left and right, with the ceiling marked and a hold.
class PeakMeter final : public juce::Component {
public:
    PeakMeter() { setInterceptsMouseClicks(false, false); }
    void set(float left, float right, float ceilingDb);
    void paint(juce::Graphics&) override;
private:
    std::array<float, 2> level_{ -100.0f, -100.0f }, hold_{ -100.0f, -100.0f };
    std::array<int, 2> holdAge_{};
    float ceiling_ = -1.0f;
};

// Correlation from -1 to +1: mint when the sides sit well with the middle, coral when they cancel.
class CorrelationMeter final : public juce::Component {
public:
    CorrelationMeter() { setInterceptsMouseClicks(false, false); }
    void set(float c);
    void paint(juce::Graphics&) override;
private:
    float value_ = 1.0f;
};

// A short bar of gain reduction with its number, for one dynamics band.
class ReductionBar final : public juce::Component {
public:
    explicit ReductionBar(juce::Colour c) : colour_(c) { setInterceptsMouseClicks(false, false); }
    void set(float db);
    void paint(juce::Graphics&) override;
    float shown() const noexcept { return db_; }
private:
    juce::Colour colour_;
    float db_ = 0.0f;
};

} // namespace szl::ui
