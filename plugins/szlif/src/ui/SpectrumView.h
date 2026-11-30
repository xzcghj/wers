#pragma once
#include "SzlLook.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace szl {
class SzlifProcessor;
}

namespace szl::ui {

// The big window: the spectrum of the master with the EQ curve over it. The four band points drag freely
// (left and right is frequency, up and down is gain, the wheel is the width), the small point on the floor
// is the low cut, and with the dynamics on the two dashed lines are the band splits.
class SpectrumView final : public juce::Component {
public:
    static constexpr int kFftOrder = 13, kFftSize = 1 << kFftOrder, kPoints = 240;
    static constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f, kEqRangeDb = 12.0f;

    explicit SpectrumView(SzlifProcessor& p);
    // Reads new audio and redraws. Called by the editor's timer.
    void tick();

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // Geometry, public for tests: where a band point sits and what frequency and gain a spot means.
    juce::Point<float> bandPoint(int band) const;
    juce::Point<float> lowCutPoint() const;
    float splitX(int which) const;
    float xForHz(double hz) const;
    double hzForX(float x) const;
    float yForEqDb(double db) const;
    double eqDbForY(float y) const;
    // What the mouse would grab here: 0-3 a band, 4 the low cut, 5-6 a split, -1 nothing.
    int hitTest(juce::Point<float> p) const;
    // The long-term spectrum, tilted by 4,5 dB per octave, at one frequency (for tests).
    float balanceAt(double hz) const;

private:
    void readAudio();
    juce::RangedAudioParameter* param(const char* id) const;
    float value(const char* id) const;
    void begin(int what);
    void end();
    void setPlain(const char* id, float plain);
    float yForSpectrum(float db) const;
    juce::Rectangle<float> plot() const;

    SzlifProcessor& processor_;
    juce::dsp::FFT fft_{ kFftOrder };
    juce::dsp::WindowingFunction<float> window_{ static_cast<size_t>(kFftSize), juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> buffer_;
    std::array<float, kPoints> fast_{}, slow_{};
    bool haveSlow_ = false;
    int dragging_ = -1, hover_ = -1;
    juce::Point<float> dragStart_;
    float startHz_ = 0.0f, startDb_ = 0.0f, startX_ = 0.0f;
    juce::Point<float> mouse_{ -1.0f, -1.0f };
};

} // namespace szl::ui
