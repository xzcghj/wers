#pragma once
#include "FactoryPresets.h"
#include "Params.h"

namespace szl {

class SzlifProcessor final : public juce::AudioProcessor {
public:
    static constexpr int kStateVersion = 1;
    static constexpr int kChunk = 1024;

    SzlifProcessor();
    ~SzlifProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "WERS Szlif"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    // VST3 hosts list the one program by this name; an empty one fails Steinberg's validator.
    const juce::String getProgramName(int) override { return "WERS Szlif"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& dest) override;
    void setStateInformation(const void* data, int size) override;

    juce::AudioProcessorValueTreeState& state() noexcept { return apvts_; }
    wers::ui::PresetStore& presets() noexcept { return presets_; }
    Engine& engine() noexcept { return engine_; }
    Params params() const noexcept { return reader_.read(); }
    double sampleRate() const noexcept { return fs_; }

    // Moves the loudness (drive) so the integrated loudness lands on the target, then starts the measurement
    // again and keeps listening: updateMatching() takes further steps until it is on target. Returns the first
    // change in dB, or nothing when there is not enough music measured yet.
    std::optional<float> matchTarget();
    // Called from the message thread (the editor's timer): after enough music at the new setting, the next step.
    bool updateMatching();
    enum class MatchState { Idle, Listening, Done };
    MatchState matchState() const noexcept { return matchState_; }
    int matchSteps() const noexcept { return matchSteps_; }
    void stopMatching() noexcept { matchState_ = MatchState::Idle; }
    void resetLoudness() noexcept { engine_.requestLoudnessReset(); }

    float uiScale() const noexcept { return uiScale_.load(); }
    void setUiScale(float s) noexcept { uiScale_.store(s); }
    int selectedBand() const noexcept { return selectedBand_.load(); }
    void setSelectedBand(int b) noexcept { selectedBand_.store(juce::jlimit(0, kEqBands - 1, b)); }
private:
    void processAudio(juce::AudioBuffer<float>& buffer, bool bypassed) noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    wers::ui::PresetStore presets_;
    ParamReader reader_;
    Engine engine_;
    double fs_ = 48000.0;
    juce::AudioBuffer<float> dry_, spare_;
    float bypassMix_ = 0.0f, bypassStep_ = 0.001f;
    std::atomic<float> uiScale_{ 1.0f };
    std::atomic<int> selectedBand_{ 0 };
    // The drive and loudness at the last match, for the next one.
    struct MatchPoint {
        float drive, loudness;
    };
    std::optional<MatchPoint> lastMatch_;
    MatchState matchState_ = MatchState::Idle;
    int matchSteps_ = 0;
    float lastMatchChange_ = 0.0f;
    float matchStep(float measured);
};

} // namespace szl
