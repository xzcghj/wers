#pragma once
#include "Knob.h"
#include "Meters.h"
#include "PresetBar.h"
#include "SpectrumView.h"

namespace szl {

class SzlifProcessor;

class SzlifEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr int kWidth = 1240, kHeight = 796;
    explicit SzlifEditor(SzlifProcessor& owner);
    ~SzlifEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    // What the timer does, right now. For tests and pictures.
    void updateNow();

    // For tests: the parts a user touches.
    ui::SpectrumView& spectrum();
    wers::ui::PresetBar& presetBar();
    void selectBand(int band);
    int shownBand() const;
    void pickTarget(int index);   // -16, -14, -11, -9 LUFS
    void pressMatch();            // "Dopasuj do celu"
    juce::String loudnessStatus() const;
    juce::Button& compareButton();
private:
    void timerCallback() override { updateNow(); }
    class Root;
    SzlifProcessor& processor_;
    ui::SzlLook look_;
    std::unique_ptr<Root> root_;
};

} // namespace szl
