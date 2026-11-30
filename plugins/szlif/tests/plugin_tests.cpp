// Tests of the whole Szlif plugin through the entry points a host uses, and of its editor.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"
#include "AllocationCount.h"
#include "TestAudio.h"
#include "plugin/FactoryPresets.h"
#include "plugin/SzlifProcessor.h"
#include "ui/SzlifEditor.h"
#include <cmath>

WERS_COUNT_ALLOCATIONS()

using namespace szl;

namespace {

void setParam(SzlifProcessor& p, const char* id, float plain) {
    auto* param = p.state().getParameter(id);
    REQUIRE(param != nullptr);
    param->setValueNotifyingHost(param->convertTo0to1(plain));
}

float getParam(SzlifProcessor& p, const char* id) { return p.state().getRawParameterValue(id)->load(); }

struct Run {
    float peak = 0.0f;
    double rms = 0.0;
    bool finite = true;
};

Run play(SzlifProcessor& p, const wir::test::Stereo& audio, int block = 512, size_t skip = 0) {
    Run r;
    juce::MidiBuffer midi;
    double sum = 0.0;
    size_t count = 0;
    for (size_t at = 0; at + static_cast<size_t>(block) <= audio.l.size(); at += static_cast<size_t>(block)) {
        juce::AudioBuffer<float> b(2, block);
        b.copyFrom(0, 0, audio.l.data() + at, block);
        b.copyFrom(1, 0, audio.r.data() + at, block);
        p.processBlock(b, midi);
        if (at < skip) continue;
        for (int i = 0; i < block; ++i) {
            const float l = b.getSample(0, i), rr = b.getSample(1, i);
            if (!std::isfinite(l) || !std::isfinite(rr)) r.finite = false;
            r.peak = std::max({ r.peak, std::abs(l), std::abs(rr) });
            sum += 0.5 * (static_cast<double>(l) * l + static_cast<double>(rr) * rr);
            ++count;
        }
    }
    r.rms = std::sqrt(sum / static_cast<double>(std::max<size_t>(1, count)));
    return r;
}

std::unique_ptr<SzlifProcessor> make(double fs = 48000.0, int block = 512) {
    auto p = std::make_unique<SzlifProcessor>();
    p->setPlayConfigDetails(2, 2, fs, block);
    p->prepareToPlay(fs, block);
    return p;
}

// The demo loop, but quieter and less even, like a mix before mastering.
wir::test::Stereo mix(double seconds) {
    auto a = wir::test::demoLoop(48000.0, seconds);
    for (size_t i = 0; i < a.l.size(); ++i) {
        const float swell = 0.35f + 0.15f * static_cast<float>(std::sin(static_cast<double>(i) / 48000.0 * 0.7));
        a.l[i] *= swell;
        a.r[i] *= swell;
    }
    return a;
}

juce::MouseEvent mouse(juce::Component& c, juce::Point<float> at, juce::Point<float> down, bool dragged, juce::ModifierKeys::Flags extra = juce::ModifierKeys::noModifiers) {
    return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | extra), 0.0f, 0.0f, 0.0f,
                            0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, dragged);
}

void drag(juce::Component& c, juce::Point<float> from, juce::Point<float> to, juce::ModifierKeys::Flags extra = juce::ModifierKeys::noModifiers) {
    c.mouseMove(mouse(c, from, from, false));
    c.mouseDown(mouse(c, from, from, false, extra));
    c.mouseDrag(mouse(c, (from + to) * 0.5f, from, true, extra));
    c.mouseDrag(mouse(c, to, from, true, extra));
    c.mouseUp(mouse(c, to, from, true, extra));
}

} // namespace

TEST_CASE("there are plenty of presets, in groups, all with Polish descriptions") {
    const auto presets = factoryPresets();
    CHECK(presets.size() >= 20);
    juce::StringArray groups, names;
    for (const auto& pr : presets) {
        CHECK(pr.description != nullptr);
        CHECK(juce::String::fromUTF8(pr.description).length() > 20);
        groups.addIfNotAlreadyThere(juce::String::fromUTF8(pr.group));
        names.add(juce::String::fromUTF8(pr.name));
    }
    for (const char* g : { "Start", "Streaming", "Gatunki", "Naprawa", "Głośność" }) CHECK(groups.contains(juce::String::fromUTF8(g)));
    names.removeDuplicates(false);
    CHECK(static_cast<size_t>(names.size()) == presets.size());
}

TEST_CASE("every factory preset plays cleanly, never passes its ceiling and keeps a sane level") {
    const auto audio = mix(6.0);
    auto ref = make();
    setParam(*ref, ids::bypass, 1.0f);
    const auto dry = play(*ref, audio, 512, 48000);
    for (const auto& preset : factoryPresets()) {
        const std::string name(preset.name);
        CAPTURE(name);
        auto p = make();
        REQUIRE(p->presets().load(juce::String::fromUTF8(preset.name)));
        const auto r = play(*p, audio, 512, 48000);
        const float ceiling = getParam(*p, ids::ceiling);
        const float truePeak = p->engine().meters.truePeakMaxDb.load();
        const double db = 20.0 * std::log10(r.rms / dry.rms);
        MESSAGE(name << ": " << db << " dB, peak " << 20.0 * std::log10(r.peak) << " dBFS, true peak " << truePeak << " dBTP, "
                     << p->engine().meters.integrated.load() << " LUFS");
        CHECK(r.finite);
        CHECK(20.0 * std::log10(r.peak) <= ceiling + 1e-3);
        CHECK(truePeak <= ceiling + 0.1f);
        CHECK(db > -6.0);
        CHECK(db < 20.0);
    }
}

TEST_CASE("state round trip keeps every parameter, the editor size and the chosen band") {
    auto a = make();
    setParam(*a, ids::eqDb[2], 3.5f);
    setParam(*a, ids::eqMode[3], 2.0f);
    setParam(*a, ids::dynOn, 1.0f);
    setParam(*a, ids::threshold[1], -27.0f);
    setParam(*a, ids::width, 135.0f);
    setParam(*a, ids::drive, 7.5f);
    setParam(*a, ids::dither, 3.0f);
    setParam(*a, ids::target, -11.0f);
    a->setUiScale(1.25f);
    a->setSelectedBand(2);
    juce::MemoryBlock block;
    a->getStateInformation(block);
    auto b = make();
    b->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    for (auto* param : a->getParameters()) {
        auto* withId = dynamic_cast<juce::RangedAudioParameter*>(param);
        CAPTURE(withId->paramID);
        CHECK(getParam(*b, withId->paramID.toRawUTF8()) == doctest::Approx(getParam(*a, withId->paramID.toRawUTF8())));
    }
    CHECK(b->uiScale() == doctest::Approx(1.25f));
    CHECK(b->selectedBand() == 2);
}

TEST_CASE("garbage state is ignored") {
    auto p = make();
    setParam(*p, ids::drive, 9.0f);
    const char junk[] = "definitely not a state";
    p->setStateInformation(junk, sizeof(junk));
    p->setStateInformation(nullptr, 0);
    juce::MemoryBlock block;
    p->getStateInformation(block);
    static_cast<char*>(block.getData())[14] ^= 0x55; // damage the XML
    p->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    CHECK(getParam(*p, ids::drive) == doctest::Approx(9.0f));
}

TEST_CASE("the host is told the latency, and bypass fades to the dry signal delayed by it") {
    auto p = make();
    const int latency = p->getLatencySamples();
    CHECK(latency == p->engine().latency());
    CHECK(latency == static_cast<int>(std::lround(0.002 * 48000.0)) - 1 + TruePeak::kDelay);
    auto q = make(96000.0);
    CHECK(q->getLatencySamples() == static_cast<int>(std::lround(0.002 * 96000.0)) - 1 + TruePeak::kDelay);

    setParam(*p, ids::drive, 12.0f);
    const auto audio = wir::test::demoLoop(48000.0, 1.0);
    play(*p, audio);
    setParam(*p, ids::bypass, 1.0f);
    juce::AudioBuffer<float> b(2, 4800);
    b.copyFrom(0, 0, audio.l.data(), 4800);
    b.copyFrom(1, 0, audio.r.data(), 4800);
    juce::MidiBuffer midi;
    p->processBlock(b, midi);
    float diff = 0.0f;
    for (int i = 1200; i < 4800; ++i) diff = std::max(diff, std::abs(b.getSample(1, i) - audio.r[static_cast<size_t>(i - latency)]));
    CHECK(diff < 1e-6f);
}

TEST_CASE("mono in and out works, and a stereo input into a mono output is refused") {
    SzlifProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(juce::AudioChannelSet::mono());
    layout.outputBuses.add(juce::AudioChannelSet::mono());
    REQUIRE(p.checkBusesLayoutSupported(layout));
    REQUIRE(p.setBusesLayout(layout));
    p.prepareToPlay(44100.0, 300);
    setParam(p, ids::drive, 12.0f);
    juce::AudioBuffer<float> b(1, 300);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int k = 0; k < 200; ++k) {
        for (int i = 0; i < 300; ++i) b.setSample(0, i, 0.5f * std::sin(static_cast<float>(k * 300 + i) * 0.05f));
        p.processBlock(b, midi);
        if (k > 20) peak = std::max(peak, b.getMagnitude(0, 0, 300));
    }
    CHECK(std::isfinite(b.getSample(0, 299)));
    CHECK(peak <= std::pow(10.0f, -1.0f / 20.0f) + 1e-4f);
    CHECK(peak > 0.8f);
    juce::AudioProcessor::BusesLayout bad;
    bad.inputBuses.add(juce::AudioChannelSet::stereo());
    bad.outputBuses.add(juce::AudioChannelSet::mono());
    CHECK_FALSE(p.checkBusesLayoutSupported(bad));
}

TEST_CASE("processing allocates nothing, even while presets change") {
    auto p = make();
    const auto audio = wir::test::demoLoop(48000.0, 0.6);
    juce::AudioBuffer<float> b(2, 512);
    juce::MidiBuffer midi;
    const auto names = p->presets().names();
    long total = 0;
    for (int k = 0; k < 50; ++k) {
        if (k % 2 == 0) p->presets().load(names[(k / 2) % names.size()]);
        b.copyFrom(0, 0, audio.l.data() + k * 512, 512);
        b.copyFrom(1, 0, audio.r.data() + k * 512, 512);
        wers::test::AllocationCounter counter;
        p->processBlock(b, midi);
        total += counter.stop();
    }
    CHECK(total == 0);
}

TEST_CASE("blocks longer than prepared and odd sample rates work") {
    for (double fs : { 22050.0, 44100.0, 88200.0, 192000.0 }) {
        auto p = make(fs, 128);
        p->presets().load("Na maksa");
        for (int size : { 1, 3000, 77, 4100 }) {
            juce::AudioBuffer<float> b(2, size);
            for (int i = 0; i < size; ++i) {
                b.setSample(0, i, std::sin(static_cast<float>(i) * 0.07f) * 0.9f);
                b.setSample(1, i, std::sin(static_cast<float>(i) * 0.05f) * 0.9f);
            }
            juce::MidiBuffer midi;
            p->processBlock(b, midi);
            CHECK(std::isfinite(b.getSample(0, size - 1)));
        }
    }
}

TEST_CASE("checking switches are not part of a preset") {
    auto p = make();
    setParam(*p, ids::compare, 1.0f);
    setParam(*p, ids::solo[1], 1.0f);
    REQUIRE(p->presets().load(juce::String::fromUTF8("Pop: błysk i gęstość")));
    CHECK(getParam(*p, ids::compare) > 0.5f);
    CHECK(getParam(*p, ids::solo[1]) > 0.5f);
    CHECK(getParam(*p, ids::width) == doctest::Approx(115.0f));
    p->presets().load("Neutralnie");
    CHECK(getParam(*p, ids::width) == doctest::Approx(100.0f));
    CHECK(getParam(*p, ids::drive) == doctest::Approx(0.0f));
}

TEST_CASE("parameter texts read in Polish units") {
    auto p = make();
    auto text = [&](const char* id, float plain) {
        auto* q = p->state().getParameter(id);
        return q->getText(q->convertTo0to1(plain), 30);
    };
    CHECK(text(ids::lowCut, 10.0f) == juce::String::fromUTF8("wył."));
    CHECK(text(ids::lowCut, 30.0f) == "30 Hz");
    CHECK(text(ids::eqHz[2], 2500.0f) == "2,50 kHz");
    CHECK(text(ids::eqHz[3], 12000.0f) == "12,0 kHz");
    CHECK(text(ids::ceiling, -1.0f) == "-1,0 dBTP");
    CHECK(text(ids::target, -14.0f) == "-14,0 LUFS");
    CHECK(text(ids::ratio, 2.0f) == "2,0:1");
    CHECK(text(ids::bassMono, 10.0f) == juce::String::fromUTF8("wył."));
}

TEST_CASE("matching the target moves the loudness onto it, step by step while the music plays") {
    auto p = make();
    setParam(*p, ids::target, -11.0f);
    // Nothing measured yet: nothing changes.
    CHECK_FALSE(p->matchTarget().has_value());
    const auto audio = mix(8.0);
    play(*p, audio);
    const float before = p->engine().meters.integrated.load();
    const auto change = p->matchTarget();
    REQUIRE(change.has_value());
    CHECK(*change == doctest::Approx(-11.0f - before).epsilon(0.02));
    CHECK(p->matchState() == SzlifProcessor::MatchState::Listening);
    // Not enough music at the new setting yet: no second step.
    play(*p, mix(2.0));
    CHECK_FALSE(p->updateMatching());
    for (int round = 0; round < 8 && p->matchState() == SzlifProcessor::MatchState::Listening; ++round) {
        play(*p, audio);
        p->updateMatching();
    }
    CHECK(p->matchState() == SzlifProcessor::MatchState::Done);
    play(*p, audio);
    const float after = p->engine().meters.integrated.load();
    MESSAGE("before " << before << " LUFS, after " << p->matchSteps() << " steps " << after << " LUFS, drive " << getParam(*p, ids::drive));
    CHECK(std::abs(after + 11.0f) < 0.4f);
    CHECK(p->matchSteps() <= 4);
    // Already on target: one more match changes almost nothing.
    const auto again = p->matchTarget();
    REQUIRE(again.has_value());
    CHECK(std::abs(*again) < 0.5f);
}

TEST_CASE("the editor opens, the spectrum drags the EQ and the loudness panel works") {
    auto p = make();
    std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditor());
    auto* pe = dynamic_cast<SzlifEditor*>(editor.get());
    REQUIRE(pe != nullptr);
    CHECK(editor->getWidth() == SzlifEditor::kWidth);
    play(*p, mix(1.0));
    pe->updateNow();
    auto& s = pe->spectrum();

    // Band 2 (index 1): drag it to 500 Hz and +4 dB. It becomes the band the knobs show.
    const auto pt = s.bandPoint(1);
    CHECK(s.hitTest(pt) == 1);
    drag(s, pt, { s.xForHz(500.0), s.yForEqDb(4.0) });
    CHECK(getParam(*p, ids::eqHz[1]) == doctest::Approx(500.0f).epsilon(0.02));
    CHECK(getParam(*p, ids::eqDb[1]) == doctest::Approx(4.0f).epsilon(0.03));
    CHECK(p->selectedBand() == 1);
    pe->updateNow();
    CHECK(pe->shownBand() == 1);

    // Shift is five times finer.
    const auto pt2 = s.bandPoint(1);
    drag(s, pt2, { pt2.x, s.yForEqDb(9.0) }, juce::ModifierKeys::shiftModifier);
    CHECK(getParam(*p, ids::eqDb[1]) == doctest::Approx(5.0f).epsilon(0.03));

    // The wheel widens or narrows it, a double click resets gain and width.
    const float q0 = getParam(*p, ids::eqQ[1]);
    juce::MouseWheelDetails wheel{};
    wheel.deltaY = 0.5f;
    s.mouseWheelMove(mouse(s, s.bandPoint(1), s.bandPoint(1), false), wheel);
    CHECK(getParam(*p, ids::eqQ[1]) > q0 * 1.3f);
    s.mouseDoubleClick(mouse(s, s.bandPoint(1), s.bandPoint(1), false));
    CHECK(getParam(*p, ids::eqDb[1]) == doctest::Approx(0.0f));
    CHECK(getParam(*p, ids::eqQ[1]) == doctest::Approx(kEqQDefault[1]));

    // The low cut drags along the floor, and off at the far left.
    const auto lc = s.lowCutPoint();
    CHECK(s.hitTest(lc) == 4);
    drag(s, lc, { s.xForHz(40.0), lc.y });
    CHECK(getParam(*p, ids::lowCut) == doctest::Approx(40.0f).epsilon(0.03));
    drag(s, s.lowCutPoint(), { s.xForHz(20.0) - 30.0f, lc.y });
    CHECK(getParam(*p, ids::lowCut) <= kLowCutOffHz);

    // With the dynamics on, the splits drag, and never past each other.
    setParam(*p, ids::dynOn, 1.0f);
    const juce::Point<float> split0(s.splitX(0), s.yForEqDb(-8.0));
    CHECK(s.hitTest(split0) == 5);
    drag(s, split0, { s.xForHz(250.0), split0.y });
    CHECK(getParam(*p, ids::xLow) == doctest::Approx(250.0f).epsilon(0.03));
    const juce::Point<float> split1(s.splitX(1), s.yForEqDb(-8.0));
    drag(s, split1, { s.xForHz(200.0), split1.y });
    CHECK(getParam(*p, ids::xHigh) >= getParam(*p, ids::xLow) * 1.49f);

    // Empty space grabs nothing.
    CHECK(s.hitTest({ s.xForHz(60.0), s.yForEqDb(10.0) }) == -1);

    // Band picking from the panel and targets from the chips.
    pe->selectBand(3);
    CHECK(p->selectedBand() == 3);
    pe->pickTarget(3);
    CHECK(getParam(*p, ids::target) == doctest::Approx(-9.0f));

    // Match before music: a polite message. After music: it moves the loudness.
    p->resetLoudness();
    juce::AudioBuffer<float> silence(2, 512);
    silence.clear();
    juce::MidiBuffer midi;
    p->processBlock(silence, midi);
    pe->pressMatch();
    CHECK(pe->loudnessStatus().containsIgnoreCase(juce::String::fromUTF8("najpierw")));
    play(*p, mix(5.0));
    const float drive = getParam(*p, ids::drive);
    pe->pressMatch();
    CHECK(getParam(*p, ids::drive) > drive);
    CHECK(pe->loudnessStatus().contains("dB"));

    // Compare is a toggle on its parameter, and the editor scales.
    pe->compareButton().triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    CHECK(getParam(*p, ids::compare) > 0.5f);
    pe->updateNow();
    editor->setSize(SzlifEditor::kWidth * 3 / 2, SzlifEditor::kHeight * 3 / 2);
    CHECK(p->uiScale() == doctest::Approx(1.5f));
    CHECK(editor->createComponentSnapshot(editor->getLocalBounds()).getWidth() > 0);
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    doctest::Context context;
    context.applyCommandLine(argc, argv);
    return context.run();
}
