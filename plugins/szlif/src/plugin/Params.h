#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Szlif.h"

// These identifiers are saved in projects and never change.
namespace szl::ids {
inline constexpr const char* input = "input";
inline constexpr const char* lowCut = "lowCut";
inline constexpr const char* eqHz[kEqBands] = { "eqHz1", "eqHz2", "eqHz3", "eqHz4" };
inline constexpr const char* eqDb[kEqBands] = { "eqDb1", "eqDb2", "eqDb3", "eqDb4" };
inline constexpr const char* eqQ[kEqBands] = { "eqQ1", "eqQ2", "eqQ3", "eqQ4" };
inline constexpr const char* eqMode[kEqBands] = { "eqMode1", "eqMode2", "eqMode3", "eqMode4" };
inline constexpr const char* dynOn = "dynOn";
inline constexpr const char* xLow = "xLow";
inline constexpr const char* xHigh = "xHigh";
inline constexpr const char* threshold[kDynBands] = { "thr1", "thr2", "thr3" };
inline constexpr const char* bandGain[kDynBands] = { "bandGain1", "bandGain2", "bandGain3" };
inline constexpr const char* solo[kDynBands] = { "solo1", "solo2", "solo3" };
inline constexpr const char* ratio = "ratio";
inline constexpr const char* attack = "attack";
inline constexpr const char* release = "release";
inline constexpr const char* width = "width";
inline constexpr const char* bassMono = "bassMono";
inline constexpr const char* warmth = "warmth";
inline constexpr const char* clip = "clip";
inline constexpr const char* drive = "drive";
inline constexpr const char* ceiling = "ceiling";
inline constexpr const char* limRelease = "limRelease";
inline constexpr const char* autoRelease = "autoRelease";
inline constexpr const char* target = "target";
inline constexpr const char* dither = "dither";
inline constexpr const char* compare = "compare";
inline constexpr const char* bypass = "bypass";
} // namespace szl::ids

namespace szl {

inline juce::String pl(const char* utf8) { return juce::String::fromUTF8(utf8); }

// Where each EQ band can go, and where it starts.
struct BandRange {
    float lo, hi, def;
};
inline constexpr BandRange kEqRange[kEqBands] = { { 20.0f, 500.0f, 90.0f }, { 40.0f, 2000.0f, 350.0f }, { 300.0f, 12000.0f, 2500.0f }, { 2000.0f, 20000.0f, 11000.0f } };
inline constexpr float kEqQDefault[kEqBands] = { 0.7f, 0.9f, 0.9f, 0.7f };
inline constexpr float kEqMaxDb = 12.0f;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Reads every parameter in plain units, without locking or allocating.
class ParamReader {
public:
    explicit ParamReader(juce::AudioProcessorValueTreeState& state);
    Params read() const noexcept;
    bool bypassed() const noexcept { return bypass_->load() > 0.5f; }
    float target() const noexcept { return target_->load(); }
private:
    std::atomic<float>*input_, *lowCut_, *dynOn_, *xLow_, *xHigh_, *ratio_, *attack_, *release_, *width_, *bassMono_, *warmth_, *clip_, *drive_,
        *ceiling_, *limRelease_, *autoRelease_, *target_, *dither_, *compare_, *bypass_;
    std::array<std::atomic<float>*, kEqBands> eqHz_{}, eqDb_{}, eqQ_{}, eqMode_{};
    std::array<std::atomic<float>*, kDynBands> threshold_{}, bandGain_{}, solo_{};
};

} // namespace szl
