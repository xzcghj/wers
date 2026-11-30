#pragma once
#include "PresetStore.h"

namespace szl {

std::vector<wers::ui::FactoryPreset> factoryPresets();
// What presets never touch: switches for checking and comparing, not part of a sound.
juce::StringArray presetExcludedIds();

} // namespace szl
