#include "Params.h"

namespace szl {

namespace {

juce::String withComma(float value, int decimals) { return juce::String(value, decimals).replaceCharacter('.', ','); }
float numberFrom(const juce::String& text) { return text.replaceCharacter(',', '.').retainCharacters("+-.0123456789").getFloatValue(); }

using Attr = juce::AudioParameterFloatAttributes;
using Range = juce::NormalisableRange<float>;

Attr decibels(const char* unit = " dB", int decimals = 1) {
    const juce::String u(unit);
    return Attr()
        .withStringFromValueFunction([decimals, u](float v, int) { return (v > 0.04f ? "+" : "") + withComma(v, decimals) + u; })
        .withValueFromStringFunction([](const juce::String& t) { return numberFrom(t); });
}

juce::String hzText(float v) {
    if (v >= 10000.0f) return withComma(v / 1000.0f, 1) + " kHz";
    if (v >= 1000.0f) return withComma(v / 1000.0f, 2) + " kHz";
    return juce::String(juce::roundToInt(v)) + " Hz";
}
float hzFrom(const juce::String& t) {
    const float v = numberFrom(t);
    return t.containsIgnoreCase("k") ? v * 1000.0f : v;
}

Attr hertz() {
    return Attr().withStringFromValueFunction([](float v, int) { return hzText(v); }).withValueFromStringFunction(hzFrom);
}

// A frequency that switches off at the very bottom of its range.
Attr hertzOrOff(float off) {
    return Attr()
        .withStringFromValueFunction([off](float v, int) { return v <= off ? pl("wył.") : hzText(v); })
        .withValueFromStringFunction([](const juce::String& t) { return t.containsIgnoreCase("wy") ? 10.0f : hzFrom(t); });
}

Attr milliseconds() {
    return Attr()
        .withStringFromValueFunction([](float v, int) {
            if (v >= 1000.0f) return withComma(v / 1000.0f, 2) + " s";
            if (v >= 100.0f) return juce::String(juce::roundToInt(v)) + " ms";
            return withComma(v, 1) + " ms";
        })
        .withValueFromStringFunction([](const juce::String& t) {
            const float v = numberFrom(t);
            return t.containsIgnoreCase("ms") || !t.containsIgnoreCase("s") ? v : v * 1000.0f;
        });
}

Attr percent() {
    return Attr()
        .withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(v)) + "%"; })
        .withValueFromStringFunction([](const juce::String& t) { return numberFrom(t); });
}

Range skewed(float lo, float hi, float centre, float step = 0.0f) {
    Range r(lo, hi, step);
    r.setSkewForCentre(centre);
    return r;
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto addFloat = [&](const char* id, const juce::String& name, Range range, float def, Attr attr) {
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ id, 1 }, name, range, def, attr));
    };
    auto addBool = [&](const char* id, const char* name, bool def) { l.add(std::make_unique<AudioParameterBool>(ParameterID{ id, 1 }, pl(name), def)); };

    addFloat(ids::input, pl("Wejście"), Range(-12.0f, 12.0f, 0.1f), 0.0f, decibels());
    addFloat(ids::lowCut, pl("Filtr dolny"), skewed(10.0f, 300.0f, 40.0f), 10.0f, hertzOrOff(static_cast<float>(kLowCutOffHz)));
    const char* bandNames[kEqBands] = { "Dół", "Niski środek", "Wysoki środek", "Góra" };
    for (int b = 0; b < kEqBands; ++b) {
        const auto& r = kEqRange[b];
        const auto name = pl(bandNames[b]);
        addFloat(ids::eqHz[b], name + pl(": częstotliwość"), skewed(r.lo, r.hi, std::sqrt(r.lo * r.hi)), r.def, hertz());
        addFloat(ids::eqDb[b], name + pl(": wzmocnienie"), Range(-kEqMaxDb, kEqMaxDb, 0.1f), 0.0f, decibels());
        addFloat(ids::eqQ[b], name + pl(": dobroć"), skewed(0.3f, 6.0f, 1.0f, 0.01f), kEqQDefault[b],
                 Attr()
                     .withStringFromValueFunction([](float v, int) { return withComma(v, 2); })
                     .withValueFromStringFunction([](const juce::String& t) { return numberFrom(t); }));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{ ids::eqMode[b], 1 }, name + pl(": tryb"), StringArray{ pl("Stereo"), pl("Środek"), pl("Boki") }, 0));
    }

    addBool(ids::dynOn, "Dynamika", false);
    addFloat(ids::xLow, pl("Podział niski"), skewed(40.0f, 600.0f, 150.0f), 150.0f, hertz());
    addFloat(ids::xHigh, pl("Podział wysoki"), skewed(1000.0f, 10000.0f, 3000.0f), 3000.0f, hertz());
    const char* dynNames[kDynBands] = { "Niskie", "Środek", "Wysokie" };
    for (int b = 0; b < kDynBands; ++b) {
        const auto name = pl(dynNames[b]);
        addFloat(ids::threshold[b], name + pl(": próg"), Range(-40.0f, 0.0f, 0.1f), -20.0f, decibels());
        addFloat(ids::bandGain[b], name + pl(": zysk"), Range(-6.0f, 6.0f, 0.1f), 0.0f, decibels());
        l.add(std::make_unique<AudioParameterBool>(ParameterID{ ids::solo[b], 1 }, name + pl(": solo"), false));
    }
    addFloat(ids::ratio, pl("Ratio"), Range(1.0f, 4.0f, 0.01f), 2.0f,
             Attr()
                 .withStringFromValueFunction([](float v, int) { return withComma(v, 1) + ":1"; })
                 .withValueFromStringFunction([](const juce::String& t) { return numberFrom(t.upToFirstOccurrenceOf(":", false, false)); }));
    addFloat(ids::attack, pl("Atak"), skewed(1.0f, 100.0f, 15.0f), 20.0f, milliseconds());
    addFloat(ids::release, pl("Powrót"), skewed(20.0f, 1000.0f, 200.0f), 200.0f, milliseconds());

    addFloat(ids::width, pl("Szerokość"), Range(0.0f, 200.0f, 0.1f), 100.0f, percent());
    addFloat(ids::bassMono, pl("Mono bas"), skewed(10.0f, 300.0f, 80.0f), 10.0f, hertzOrOff(static_cast<float>(kBassMonoOffHz)));

    addFloat(ids::warmth, pl("Ciepło"), Range(0.0f, 100.0f, 0.1f), 0.0f, percent());
    addFloat(ids::clip, pl("Clip"), Range(0.0f, 100.0f, 0.1f), 0.0f, percent());

    addFloat(ids::drive, pl("Głośność"), Range(0.0f, 24.0f, 0.1f), 0.0f, decibels());
    addFloat(ids::ceiling, pl("Sufit"), Range(-6.0f, 0.0f, 0.1f), -1.0f, decibels(" dBTP"));
    addFloat(ids::limRelease, pl("Powrót limitera"), skewed(10.0f, 1000.0f, 150.0f), 150.0f, milliseconds());
    addBool(ids::autoRelease, "Powrót automatyczny", true);

    addFloat(ids::target, pl("Cel głośności"), Range(-20.0f, -6.0f, 0.5f), -14.0f, decibels(" LUFS"));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ ids::dither, 1 }, pl("Dither"),
                                                 StringArray{ pl("Wył."), pl("24 bit"), pl("16 bit"), pl("16 bit, kształt") }, 0));
    addBool(ids::compare, "Porównaj", false);
    addBool(ids::bypass, "Bypass", false);
    return l;
}

namespace {
std::atomic<float>* get(juce::AudioProcessorValueTreeState& s, const char* id) {
    auto* p = s.getRawParameterValue(id);
    jassert(p != nullptr);
    return p;
}
} // namespace

ParamReader::ParamReader(juce::AudioProcessorValueTreeState& s)
    : input_(get(s, ids::input)), lowCut_(get(s, ids::lowCut)), dynOn_(get(s, ids::dynOn)), xLow_(get(s, ids::xLow)), xHigh_(get(s, ids::xHigh)),
      ratio_(get(s, ids::ratio)), attack_(get(s, ids::attack)), release_(get(s, ids::release)), width_(get(s, ids::width)),
      bassMono_(get(s, ids::bassMono)), warmth_(get(s, ids::warmth)), clip_(get(s, ids::clip)), drive_(get(s, ids::drive)),
      ceiling_(get(s, ids::ceiling)), limRelease_(get(s, ids::limRelease)), autoRelease_(get(s, ids::autoRelease)), target_(get(s, ids::target)),
      dither_(get(s, ids::dither)), compare_(get(s, ids::compare)), bypass_(get(s, ids::bypass)) {
    for (size_t b = 0; b < kEqBands; ++b) {
        eqHz_[b] = get(s, ids::eqHz[b]);
        eqDb_[b] = get(s, ids::eqDb[b]);
        eqQ_[b] = get(s, ids::eqQ[b]);
        eqMode_[b] = get(s, ids::eqMode[b]);
    }
    for (size_t b = 0; b < kDynBands; ++b) {
        threshold_[b] = get(s, ids::threshold[b]);
        bandGain_[b] = get(s, ids::bandGain[b]);
        solo_[b] = get(s, ids::solo[b]);
    }
}

Params ParamReader::read() const noexcept {
    Params p;
    p.inputDb = input_->load();
    p.lowCutHz = lowCut_->load();
    for (size_t b = 0; b < kEqBands; ++b) {
        p.eqHz[b] = eqHz_[b]->load();
        p.eqDb[b] = eqDb_[b]->load();
        p.eqQ[b] = eqQ_[b]->load();
        p.eqMode[b] = static_cast<EqMode>(juce::jlimit(0, 2, juce::roundToInt(eqMode_[b]->load())));
    }
    p.dynOn = dynOn_->load() > 0.5f;
    p.xLowHz = xLow_->load();
    p.xHighHz = xHigh_->load();
    for (size_t b = 0; b < kDynBands; ++b) {
        p.bandThresholdDb[b] = threshold_[b]->load();
        p.bandGainDb[b] = bandGain_[b]->load();
        p.solo[b] = solo_[b]->load() > 0.5f;
    }
    p.ratio = ratio_->load();
    p.attackMs = attack_->load();
    p.releaseMs = release_->load();
    p.width = width_->load() * 0.01;
    p.bassMonoHz = bassMono_->load();
    p.warmth = warmth_->load() * 0.01;
    p.clip = clip_->load() * 0.01;
    p.driveDb = drive_->load();
    p.ceilingDb = ceiling_->load();
    p.limiterReleaseMs = limRelease_->load();
    p.autoRelease = autoRelease_->load() > 0.5f;
    p.dither = static_cast<Dither>(juce::jlimit(0, 3, juce::roundToInt(dither_->load())));
    p.compare = compare_->load() > 0.5f;
    return p;
}

} // namespace szl
