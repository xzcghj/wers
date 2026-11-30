// Renders the Szlif editor to PNG files while music plays, for reviewing the interface.
#include "TestAudio.h"
#include "plugin/SzlifProcessor.h"
#include "ui/SzlifEditor.h"

using namespace szl;

namespace {

void shot(juce::AudioProcessorEditor& editor, const juce::File& file) {
    const auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat png;
    png.writeImageToStream(image, out);
}

void setParam(SzlifProcessor& p, const char* id, float plain) {
    auto* param = p.state().getParameter(id);
    param->setValueNotifyingHost(param->convertTo0to1(plain));
}

// Plays audio through the plugin and moves the display along at 30 frames a second.
void play(SzlifProcessor& p, SzlifEditor& editor, const wir::test::Stereo& audio, double seconds, double from = 0.0) {
    constexpr int kBlock = 400;
    juce::MidiBuffer midi;
    const size_t start = static_cast<size_t>(from * 48000.0);
    const size_t total = std::min(audio.l.size(), start + static_cast<size_t>(seconds * 48000.0));
    int frame = 0;
    for (size_t at = start; at + kBlock <= total; at += kBlock) {
        juce::AudioBuffer<float> b(2, kBlock);
        b.copyFrom(0, 0, audio.l.data() + at, kBlock);
        b.copyFrom(1, 0, audio.r.data() + at, kBlock);
        p.processBlock(b, midi);
        if (++frame % 4 == 0) editor.updateNow();
    }
    editor.updateNow();
}

} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    juce::File dir(argc > 1 ? juce::String(argv[1]) : juce::File::getCurrentWorkingDirectory().getChildFile("shots").getFullPathName());
    dir.createDirectory();
    // An unmastered mix with some width of its own.
    auto audio = wir::test::demoLoop(48000.0, 40.0);
    for (size_t i = 0; i < audio.l.size(); ++i) {
        const float g = (i / 240000) % 2 == 0 ? 0.32f : 0.5f;
        audio.l[i] *= g;
        audio.r[i] *= g;
    }
    for (size_t i = audio.r.size() - 1; i >= 240; --i) audio.r[i] = 0.8f * audio.r[i] + 0.25f * audio.l[i - 240];
    SzlifProcessor p;
    p.setPlayConfigDetails(2, 2, 48000.0, 400);
    p.prepareToPlay(48000.0, 400);
    std::unique_ptr<juce::AudioProcessorEditor> window(p.createEditor());
    auto* editor = dynamic_cast<SzlifEditor*>(window.get());

    p.presets().load("Neutralnie");
    play(p, *editor, audio, 4.0);
    shot(*window, dir.getChildFile("1_neutralnie.png"));

    p.presets().load(juce::String::fromUTF8("Pop: błysk i gęstość"));
    p.setSelectedBand(3);
    play(p, *editor, audio, 12.0, 4.0);
    shot(*window, dir.getChildFile("2_pop.png"));

    p.presets().load("Klub: na maksa");
    p.setSelectedBand(1);
    play(p, *editor, audio, 10.0, 16.0);
    p.matchTarget();
    play(p, *editor, audio, 8.0, 26.0);
    shot(*window, dir.getChildFile("3_klub_dopasowany.png"));

    p.presets().load(juce::String::fromUTF8("Za wąsko: poszerz"));
    setParam(p, ids::compare, 1.0f);
    play(p, *editor, audio, 4.0, 4.0);
    shot(*window, dir.getChildFile("4_porownanie.png"));
    setParam(p, ids::compare, 0.0f);

    p.presets().load(juce::String::fromUTF8("Ostre sybilanty i blachy"));
    setParam(p, ids::solo[2], 1.0f);
    play(p, *editor, audio, 3.0, 10.0);
    shot(*window, dir.getChildFile("5_solo_wysokie.png"));
    setParam(p, ids::solo[2], 0.0f);

    p.presets().load("Streaming -14");
    window->setSize(SzlifEditor::kWidth * 3 / 4, SzlifEditor::kHeight * 3 / 4);
    play(p, *editor, audio, 3.0);
    shot(*window, dir.getChildFile("6_maly.png"));
    return 0;
}
