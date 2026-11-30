#include "SzlifEditor.h"
#include "plugin/SzlifProcessor.h"

namespace szl {

using namespace ui;

namespace {

constexpr int kRowA = 76, kRowAH = 330, kRowB = 418, kRowC = 606, kPanelH = 176, kKnobW = 72, kSmallKnobW = 62, kPad = 13;
const float kTargets[4] = { -16.0f, -14.0f, -11.0f, -9.0f };
using ButtonLink = juce::AudioProcessorValueTreeState::ButtonAttachment;

juce::String clock(double seconds) {
    const int s = static_cast<int>(seconds);
    return juce::String(s / 60) + ":" + juce::String(s % 60).paddedLeft('0', 2);
}

// The loudness panel: the integrated number big, the last minute behind it, the target and the button that
// moves the master onto it.
class LoudnessPanel final : public juce::Component {
public:
    explicit LoudnessPanel(SzlifProcessor& p) : processor(p) {
        for (auto* c : std::initializer_list<juce::Component*>{ &frame, &history, &momentary, &shortTerm, &targets, &match, &reset, &status })
            addAndMakeVisible(c);
        targets.setTextSize(12.5f);
        targets.setItems({ num(-16.0, 0), num(-14.0, 0), num(-11.0, 0), num(-9.0, 0) }, { 52, 52, 52, 52 });
        targets.setItemTooltip(0, pl("-16 LUFS: ciche normy, muzyka akustyczna, podcasty."));
        targets.setItemTooltip(1, pl("-14 LUFS: tyle zostawia większość serwisów streamingowych. Głośniejszy master i tak zostanie ściszony."));
        targets.setItemTooltip(2, pl("-11 LUFS: głośno i gęsto, wciąż z oddechem."));
        targets.setItemTooltip(3, pl("-9 LUFS: klubowo. Dużo limitowania, słychać to w szczytach."));
        targets.onPick = [this](int i) { pick(i); };
        match.setTextSize(13.0f);
        match.setTooltip(pl("Puść numer, po kilku sekundach kliknij i graj dalej: Głośność ustawia się sama, krok po kroku, "
                            "aż zintegrowana głośność trafi w cel. Każdy krok słucha kilka sekund."));
        match.onClick = [this] { pressMatch(); };
        reset.setTextSize(12.5f);
        reset.setTooltip(pl("Zeruje głośność zintegrowaną, zakres i największy true peak. Zrób to przed odsłuchem całego numeru."));
        reset.onClick = [this] {
            processor.stopMatching();
            processor.resetLoudness();
            status.setText(pl("Pomiar od nowa."), colour::dim);
        };
    }

    void pick(int i) {
        auto* t = processor.state().getParameter(ids::target);
        t->beginChangeGesture();
        t->setValueNotifyingHost(t->convertTo0to1(kTargets[juce::jlimit(0, 3, i)]));
        t->endChangeGesture();
    }

    void pressMatch() {
        if (const auto change = processor.matchTarget()) {
            status.setText(pl("Głośność ") + num(*change, 1, true) + pl(" dB. Słucham dalej, graj numer."), colour::accent);
        } else {
            status.setText(pl("Najpierw puść co najmniej kilka sekund muzyki."), colour::weak);
        }
    }

    // Matching listens and takes the next step by itself; the line under the button says how it goes.
    void followMatching() {
        const auto before = processor.matchState();
        if (processor.updateMatching()) {
            status.setText(pl("Krok ") + juce::String(processor.matchSteps()) + pl(": Głośność ") + num(processor.state().getRawParameterValue(ids::drive)->load(), 1, true) +
                               pl(" dB. Słucham dalej."),
                           colour::accent);
        } else if (before == SzlifProcessor::MatchState::Listening && processor.matchState() == SzlifProcessor::MatchState::Done) {
            status.setText(pl("Gotowe: ") + num(integrated, 1) + pl(" LUFS przy celu ") + num(target, 1) + ".", colour::accent);
        }
    }

    void resized() override {
        frame.setBounds(getLocalBounds());
        const int w = getWidth();
        history.setBounds(14, 102, w - 28, 70);
        momentary.setBounds(14, 180, w - 28, 18);
        shortTerm.setBounds(14, 202, w - 28, 18);
        targets.setBounds(w - 14 - targets.preferredWidth(), 230, targets.preferredWidth(), 28);
        match.setBounds(14, 266, w - 28 - 98, 30);
        reset.setBounds(w - 14 - 90, 266, 90, 30);
        status.setBounds(14, 300, w - 28, 24);
    }

    void paint(juce::Graphics&) override {}
    void paintOverChildren(juce::Graphics& g) override {
        const int w = getWidth();
        // The big number.
        g.setFont(displayFont(700, 44.0f));
        g.setColour(integrated > -70.0f ? colour::text : colour::faint);
        const auto big = integrated > -70.0f ? num(integrated, 1) : juce::String::fromUTF8("—");
        g.drawText(big, juce::Rectangle<int>(14, 30, 170, 50), juce::Justification::centredLeft);
        const int bigW = juce::GlyphArrangement::getStringWidthInt(displayFont(700, 44.0f), big);
        g.setFont(uiFont(600, 13.0f));
        g.setColour(colour::dim);
        g.drawText("LUFS", juce::Rectangle<int>(20 + bigW, 52, 50, 20), juce::Justification::centredLeft);
        g.setFont(uiFont(500, 11.0f));
        g.setColour(colour::faint);
        g.drawText(pl("zintegrowana, ") + clock(seconds), juce::Rectangle<int>(14, 80, 170, 16), juce::Justification::centredLeft);

        // The side column.
        auto row = [&](int y, const juce::String& name, const juce::String& value, juce::Colour c) {
            g.setFont(uiFont(500, 11.0f));
            g.setColour(colour::dim);
            g.drawText(name, juce::Rectangle<int>(w - 170, y, 90, 18), juce::Justification::centredLeft);
            g.setFont(uiFont(600, 13.0f));
            g.setColour(c);
            g.drawText(value, juce::Rectangle<int>(w - 92, y, 78, 18), juce::Justification::centredRight);
        };
        const float gap = target - integrated;
        const bool measured = integrated > -70.0f;
        row(32, pl("Do celu"), measured ? num(gap, 1, true) + " LU" : juce::String::fromUTF8("—"),
            !measured ? colour::faint : std::abs(gap) < 1.0f ? colour::accent : hue::target);
        row(52, pl("Zakres (LRA)"), measured ? num(range, 1) + " LU" : juce::String::fromUTF8("—"), colour::text);
        row(72, pl("True peak max"), truePeak > -90.0f ? num(truePeak, 1) + " dBTP" : juce::String::fromUTF8("—"),
            truePeak > ceiling + 0.05f ? colour::dies : colour::text);
        g.setFont(uiFont(500, 11.0f));
        g.setColour(colour::dim);
        g.drawText(pl("Cel ") + num(target, 1) + " LUFS", juce::Rectangle<int>(14, 230, 140, 28), juce::Justification::centredLeft);
    }

    void tick() {
        auto& m = processor.engine().meters;
        integrated = m.integrated.load();
        range = m.range.load();
        truePeak = m.truePeakMaxDb.load();
        seconds = m.seconds.load();
        target = processor.state().getRawParameterValue(ids::target)->load();
        ceiling = processor.state().getRawParameterValue(ids::ceiling)->load();
        if (++frame_ % 6 == 0) history.push(m.shortTerm.load(), target); // five points a second: a minute in all
        followMatching();
        momentary.set(m.momentary.load(), target);
        shortTerm.set(m.shortTerm.load(), target);
        int pickIndex = -1;
        for (int i = 0; i < 4; ++i)
            if (std::abs(target - kTargets[i]) < 0.01f) pickIndex = i;
        if (pickIndex != targets.selected()) targets.setSelected(pickIndex);
        frame.setNote(processor.params().compare ? pl("liczy wynik, nie oryginał") : juce::String(), colour::weak);
        // An old message goes once the target or the preset changes.
        const auto preset = processor.presets().plainCurrentName();
        if (processor.matchState() != SzlifProcessor::MatchState::Listening && (target != statusTarget || preset != statusPreset)) status.setText({});
        // A measurement that runs across two presets means nothing: a new preset starts it again.
        if (preset != statusPreset && statusPreset.isNotEmpty()) {
            processor.stopMatching();
            processor.resetLoudness();
        }
        statusTarget = target;
        statusPreset = preset;
        repaint();
    }

    SzlifProcessor& processor;
    Panel frame{ pl("GŁOŚNOŚĆ") };
    LoudnessHistory history;
    LoudnessBar momentary{ pl("Chwilowa") }, shortTerm{ pl("Krótka, 3 s") };
    wers::ui::SegmentRow targets;
    wers::ui::FlatButton match{ pl("Dopasuj do celu"), wers::ui::FlatButton::Style::Solid }, reset{ pl("Zeruj") };
    Caption status;
    float integrated = -100.0f, range = 0.0f, truePeak = -100.0f, seconds = 0.0f, target = -14.0f, ceiling = -1.0f, statusTarget = -14.0f;
    juce::String statusPreset;
    int frame_ = 0;
};

} // namespace

class SzlifEditor::Root final : public juce::Component {
public:
    explicit Root(SzlifProcessor& p)
        : processor(p), presetBar(p.presets()), spectrum(p), loudness(p),
          lowCut(p.state(), ids::lowCut, pl("Filtr dolny"), colour::text),
          ratio(p.state(), ids::ratio, pl("Ratio"), colour::accent), attack(p.state(), ids::attack, pl("Atak"), colour::accent),
          release(p.state(), ids::release, pl("Powrót"), colour::accent),
          width(p.state(), ids::width, pl("Szerokość"), hue::side), bassMono(p.state(), ids::bassMono, pl("Mono bas"), hue::side),
          input(p.state(), ids::input, pl("Wejście"), colour::text, true), warmth(p.state(), ids::warmth, pl("Ciepło"), colour::weak),
          clip(p.state(), ids::clip, pl("Clip"), colour::dies),
          drive(p.state(), ids::drive, pl("Głośność"), colour::accent), ceiling(p.state(), ids::ceiling, pl("Sufit"), colour::weak),
          limRelease(p.state(), ids::limRelease, pl("Powrót"), colour::accent) {
        for (auto* c : std::initializer_list<juce::Component*>{ &eqPanel, &dynPanel, &stereoPanel, &colourPanel, &limiterPanel, &outPanel })
            addAndMakeVisible(c);
        for (auto* c : std::initializer_list<juce::Component*>{ &presetBar, &spectrum, &loudness, &bandPick, &eqMode, &lowCut, &ratio, &attack, &release,
                                                               &dynOn, &width, &bassMono, &correlation, &input, &warmth, &clip, &drive, &ceiling,
                                                               &limRelease, &autoRelease, &limiterView, &peaks, &ditherPick, &compare, &bypass,
                                                               &compareNote, &clipNote, &limiterNote, &truePeakNote, &stereoNote, &lowCutNote })
            addAndMakeVisible(c);

        const char* bandTips[kEqBands] = { "Półka basowa: cały dół w górę albo w dół.", "Dzwon na niski środek: tektura, buczenie, ciepło.",
                                           "Dzwon na wysoki środek: obecność, czytelność, ostrość.", "Półka na górę: powietrze i błysk albo spokój." };
        for (int b = 0; b < kEqBands; ++b) {
            const auto bb = static_cast<size_t>(b);
            eqHz[bb] = std::make_unique<Knob>(p.state(), ids::eqHz[b], pl("Częstotliwość"), hue::eq[b]);
            eqDb[bb] = std::make_unique<Knob>(p.state(), ids::eqDb[b], pl("Poziom"), hue::eq[b], true);
            eqQ[bb] = std::make_unique<Knob>(p.state(), ids::eqQ[b], pl("Dobroć"), hue::eq[b]);
            eqHz[bb]->setTip(pl(bandTips[b]) + pl(" Częstotliwość pasma. Punkt na widmie też można przeciągać."));
            eqDb[bb]->setTip(pl("Ile pasmo podnosi albo ścisza. Na masterze zwykle wystarcza 1-3 dB."));
            eqQ[bb]->setTip(pl("Szerokość pasma: mała dobroć to szeroko i łagodnie, duża to wąsko. Kółko myszy nad punktem też ją zmienia."));
            for (auto* k : { eqHz[bb].get(), eqDb[bb].get(), eqQ[bb].get() }) addChildComponent(k);
            modeLinks[bb] = std::make_unique<juce::ParameterAttachment>(*p.state().getParameter(ids::eqMode[b]), [this, b](float v) {
                if (b == processor.selectedBand()) eqMode.setSelected(juce::roundToInt(v));
            }, nullptr);
        }
        bandPick.setTextSize(12.0f);
        bandPick.setItems({ pl("Dół"), pl("N. śr."), pl("W. śr."), pl("Góra") }, { 46, 50, 52, 48 });
        bandPick.setTooltip(pl("Które pasmo korektora pokazują pokrętła. Kliknięcie punktu na widmie też je wybiera."));
        bandPick.onPick = [this](int i) { showBand(i); };
        eqMode.setTextSize(12.0f);
        eqMode.setItems({ pl("Stereo"), pl("Środek"), pl("Boki") }, { 72, 72, 72 });
        eqMode.setItemTooltip(0, pl("Pasmo działa na cały dźwięk."));
        eqMode.setItemTooltip(1, pl("Pasmo działa tylko na środek: wokal, stopę, bas. Boki zostają jak były."));
        eqMode.setItemTooltip(2, pl("Pasmo działa tylko na boki: szerokie gitary, pogłosy, pady. Środek zostaje jak był."));
        eqMode.onPick = [this](int i) { modeLinks[static_cast<size_t>(processor.selectedBand())]->setValueAsCompleteGesture(static_cast<float>(i)); };
        lowCut.setTip(pl("Wycina poddźwięki, których nikt nie słyszy, a które zjadają miejsce limiterowi. Na samym dole wyłączony."));

        const char* dynNames[kDynBands] = { "NISKIE", "ŚRODEK", "WYSOKIE" };
        for (int b = 0; b < kDynBands; ++b) {
            const auto bb = static_cast<size_t>(b);
            threshold[bb] = std::make_unique<Knob>(p.state(), ids::threshold[b], pl("Próg"), hue::dyn[b]);
            bandGain[bb] = std::make_unique<Knob>(p.state(), ids::bandGain[b], pl("Zysk"), hue::dyn[b], true);
            threshold[bb]->setTip(pl("Od jakiego poziomu to pasmo zaczyna się ściskać."));
            bandGain[bb]->setTip(pl("Głośność pasma po kompresji. Jak korektor, który pilnuje dynamiki."));
            reduction[bb] = std::make_unique<ReductionBar>(hue::dyn[b]);
            solo[bb] = std::make_unique<wers::ui::FlatButton>("S");
            solo[bb]->setClickingTogglesState(true);
            solo[bb]->setOnFill(colour::weak, colour::ink);
            solo[bb]->setTextSize(12.0f);
            solo[bb]->setTooltip(pl("Solo: słychać tylko to pasmo. Nie zapisuje się w presetach."));
            soloLinks[bb] = std::make_unique<ButtonLink>(p.state(), ids::solo[b], *solo[bb]);
            for (auto* c : std::initializer_list<juce::Component*>{ threshold[bb].get(), bandGain[bb].get(), reduction[bb].get(), solo[bb].get() })
                addAndMakeVisible(c);
            dynLabel[bb] = pl(dynNames[b]);
        }
        ratio.setTip(pl("Jak mocno ściskają wszystkie trzy pasma. Na masterze 1,5-2,5:1."));
        attack.setTip(pl("Jak szybko pasma łapią. Krótszy atak gasi uderzenia, dłuższy je przepuszcza."));
        release.setTip(pl("Jak szybko pasma puszczają."));
        setupSwitch(dynOn, ids::dynOn, "Włączona", "Włącza dynamikę wielopasmową. Wyłączona przepuszcza wszystko bez zmian; podziały pasm przeciągasz na widmie.", dynOnLink);

        width.setTip(pl("Szerokość stereo powyżej mono basu. 100% to bez zmian, 0% to mono. Suma mono zostaje nietknięta."));
        bassMono.setTip(pl("Wszystko poniżej tej częstotliwości trafia na środek: pewny bas w klubie i na telefonie. Na samym dole wyłączone."));
        input.setTip(pl("Poziom na wejściu, przed całym łańcuchem."));
        warmth.setTip(pl("Łagodne nasycenie jak z taśmy: trochę harmonicznych i zaokrąglone szczyty. Liczone na czterokrotnie wyższej częstotliwości."));
        clip.setTip(pl("Miękki clip przed limiterem: zdejmuje najostrzejsze szczyty, więc limiter pracuje mniej i ciszej. Przy 100% clip zaczyna się na samym suficie."));
        drive.setTip(pl("Ile wpychasz w limiter. Im więcej, tym głośniej i tym mocniej limiter pracuje. Przycisk Dopasuj do celu ustawia to za Ciebie."));
        ceiling.setTip(pl("Najwyższy dozwolony poziom, liczony z próbkami między próbkami (true peak). -1 dBTP to bezpieczny wybór pod kodowanie do MP3 i AAC."));
        limRelease.setTip(pl("Jak szybko limiter wraca. Krótko to głośniej, długo to czyściej."));
        setupSwitch(autoRelease, ids::autoRelease, "Auto", "Powrót zależny od muzyki: samotny szczyt puszcza szybko, gęste limitowanie wolniej, żeby nie zniekształcać.", autoReleaseLink);

        ditherPick.setTextSize(12.0f);
        ditherPick.setItems({ pl("Bez"), pl("24 bit"), pl("16 bit"), pl("16 bit+") }, { 52, 62, 62, 68 });
        ditherPick.setItemTooltip(0, pl("Bez ditheru: do dalszej pracy albo eksportu w 32 bitach."));
        ditherPick.setItemTooltip(1, pl("Dither do 24 bitów: na eksport do pliku 24-bitowego."));
        ditherPick.setItemTooltip(2, pl("Dither do 16 bitów, szum równy w całym paśmie. Na CD i pliki 16-bitowe."));
        ditherPick.setItemTooltip(3, pl("Dither do 16 bitów z kształtowaniem: szum przesunięty w górę pasma, gdzie mniej go słychać."));
        ditherLink = std::make_unique<juce::ParameterAttachment>(*p.state().getParameter(ids::dither), [this](float v) { ditherPick.setSelected(juce::roundToInt(v)); }, nullptr);
        ditherPick.onPick = [this](int i) { ditherLink->setValueAsCompleteGesture(static_cast<float>(i)); };
        ditherLink->sendInitialUpdate();

        compare.setClickingTogglesState(true);
        compare.setOnFill(colour::weak, colour::ink);
        compare.setTextSize(13.0f);
        compare.setTooltip(pl("Słyszysz oryginał, ale tak samo głośny jak master. Bo głośniej zawsze brzmi lepiej i nie o to chodzi. Nie zapisuje się w presetach."));
        compareLink = std::make_unique<ButtonLink>(p.state(), ids::compare, compare);
        bypass.setClickingTogglesState(true);
        bypass.setOnFill(colour::weak, colour::ink);
        bypass.setTooltip(pl("Czysty dźwięk, z płynnym przejściem i tym samym opóźnieniem."));
        bypassLink = std::make_unique<ButtonLink>(p.state(), ids::bypass, bypass);

        showBand(processor.selectedBand());
    }

    void setupSwitch(wers::ui::FlatButton& b, const char* id, const char* text, const char* tip, std::unique_ptr<ButtonLink>& link) {
        b.setButtonText(pl(text));
        b.setClickingTogglesState(true);
        b.setOnFill(colour::accent, colour::ink);
        b.setTextSize(12.5f);
        b.setTooltip(pl(tip));
        link = std::make_unique<ButtonLink>(processor.state(), id, b);
    }

    void showBand(int band) {
        band = juce::jlimit(0, kEqBands - 1, band);
        processor.setSelectedBand(band);
        shown = band;
        for (int b = 0; b < kEqBands; ++b) {
            const auto bb = static_cast<size_t>(b);
            for (auto* k : { eqHz[bb].get(), eqDb[bb].get(), eqQ[bb].get() }) k->setVisible(b == band);
        }
        bandPick.setSelected(band);
        eqMode.setSelected(juce::roundToInt(processor.state().getRawParameterValue(ids::eqMode[band])->load()));
        spectrum.repaint();
    }

    void resized() override {
        constexpr int W = SzlifEditor::kWidth;
        presetBar.setBounds(214, 12, 480, 36);
        bypass.setBounds(W - 16 - 84, 12, 84, 36);
        compare.setBounds(bypass.getX() - 12 - 110, 12, 110, 36);
        compareNote.setBounds(compare.getX() - 220, 12, 212, 36);
        spectrum.setBounds(16, kRowA, 852, kRowAH);
        loudness.setBounds(880, kRowA, W - 16 - 880, kRowAH);

        // Row B: EQ, dynamics, stereo.
        int x = 16;
        eqPanel.setBounds(x, kRowB, 2 * kPad + 4 * kKnobW, kPanelH);
        bandPick.setBounds(eqPanel.getRight() - 10 - bandPick.preferredWidth(), kRowB + 5, bandPick.preferredWidth(), 22);
        for (size_t b = 0; b < kEqBands; ++b) {
            eqHz[b]->setBounds(x + kPad, kRowB + 32, kKnobW, 102);
            eqDb[b]->setBounds(x + kPad + kKnobW, kRowB + 32, kKnobW, 102);
            eqQ[b]->setBounds(x + kPad + 2 * kKnobW, kRowB + 32, kKnobW, 102);
        }
        lowCut.setBounds(x + kPad + 3 * kKnobW, kRowB + 32, kKnobW, 102);
        eqMode.setBounds(x + kPad, kRowB + 140, eqMode.preferredWidth(), 26);
        lowCutNote.setBounds(lowCut.getX() - 4, kRowB + 140, kKnobW + 8, 26);
        x = eqPanel.getRight() + 12;

        const int bandW = 2 * kSmallKnobW, dynW = 2 * kPad + 3 * bandW + 2 * 8 + 12 + 3 * kSmallKnobW;
        dynPanel.setBounds(x, kRowB, dynW, kPanelH);
        for (size_t b = 0; b < kDynBands; ++b) {
            const int bx = x + kPad + static_cast<int>(b) * (bandW + 8);
            dynColumn[b] = bx;
            threshold[b]->setBounds(bx, kRowB + 42, kSmallKnobW, 96);
            bandGain[b]->setBounds(bx + kSmallKnobW, kRowB + 42, kSmallKnobW, 96);
            reduction[b]->setBounds(bx + 2, kRowB + 142, bandW - 36, 22);
            solo[b]->setBounds(bx + bandW - 30, kRowB + 141, 28, 24);
        }
        const int gx = x + kPad + 3 * bandW + 2 * 8 + 12;
        dynDivider = gx - 6;
        ratio.setBounds(gx, kRowB + 42, kSmallKnobW, 96);
        attack.setBounds(gx + kSmallKnobW, kRowB + 42, kSmallKnobW, 96);
        release.setBounds(gx + 2 * kSmallKnobW, kRowB + 42, kSmallKnobW, 96);
        dynOn.setBounds(gx + 20, kRowB + 141, 3 * kSmallKnobW - 40, 24);
        x = dynPanel.getRight() + 12;

        stereoPanel.setBounds(x, kRowB, W - 16 - x, kPanelH);
        width.setBounds(x + kPad, kRowB + 32, kKnobW, 102);
        bassMono.setBounds(x + kPad + kKnobW, kRowB + 32, kKnobW, 102);
        stereoNote.setBounds(x + kPad + 2 * kKnobW + 4, kRowB + 46, stereoPanel.getWidth() - 2 * kPad - 2 * kKnobW - 4, 70);
        correlation.setBounds(x + kPad, kRowB + 138, stereoPanel.getWidth() - 2 * kPad, 26);

        // Row C: colour, limiter, output.
        x = 16;
        colourPanel.setBounds(x, kRowC, 2 * kPad + 3 * kKnobW, kPanelH);
        input.setBounds(x + kPad, kRowC + 32, kKnobW, 102);
        warmth.setBounds(x + kPad + kKnobW, kRowC + 32, kKnobW, 102);
        clip.setBounds(x + kPad + 2 * kKnobW, kRowC + 32, kKnobW, 102);
        clipNote.setBounds(x + kPad, kRowC + 140, 3 * kKnobW, 26);
        x = colourPanel.getRight() + 12;

        limiterPanel.setBounds(x, kRowC, 2 * kPad + 3 * kKnobW + 12 + 300, kPanelH);
        drive.setBounds(x + kPad, kRowC + 32, kKnobW, 102);
        ceiling.setBounds(x + kPad + kKnobW, kRowC + 32, kKnobW, 102);
        limRelease.setBounds(x + kPad + 2 * kKnobW, kRowC + 32, kKnobW, 102);
        limiterNote.setBounds(x + kPad, kRowC + 140, 2 * kKnobW, 26);
        autoRelease.setBounds(limRelease.getX() + 6, kRowC + 140, kKnobW - 12, 26);
        limiterView.setBounds(x + kPad + 3 * kKnobW + 12, kRowC + 32, 300, 132);
        x = limiterPanel.getRight() + 12;

        outPanel.setBounds(x, kRowC, W - 16 - x, kPanelH);
        peaks.setBounds(x + kPad, kRowC + 32, outPanel.getWidth() - 2 * kPad, 46);
        truePeakNote.setBounds(x + kPad, kRowC + 84, outPanel.getWidth() - 2 * kPad, 40);
        ditherPick.setBounds(outPanel.getRight() - kPad - ditherPick.preferredWidth(), kRowC + 138, ditherPick.preferredWidth(), 26);
    }

    void paint(juce::Graphics& g) override {
        constexpr int W = SzlifEditor::kWidth;
        g.fillAll(colour::bg);
        g.setColour(colour::surface);
        g.fillRect(0, 0, W, 64);
        g.setColour(colour::hairline);
        g.fillRect(0, 64, W, 1);
        g.setFont(displayFont(800, 26.0f));
        g.setColour(colour::text);
        g.drawText("WERS", 22, 14, 80, 36, juce::Justification::centredLeft);
        const int wersW = juce::GlyphArrangement::getStringWidthInt(displayFont(800, 26.0f), "WERS");
        g.setFont(displayFont(400, 26.0f));
        g.setColour(colour::accent);
        g.drawText("Szlif", 22 + wersW + 5, 14, 140, 36, juce::Justification::centredLeft);
    }

    void paintOverChildren(juce::Graphics& g) override {
        // Band names over the dynamics columns, a divider before the shared knobs, "Dither" before its row.
        g.setFont(uiFont(600, 11.0f));
        for (size_t b = 0; b < kDynBands; ++b) {
            g.setColour(hue::dyn[b]);
            g.drawText(dynLabel[b], juce::Rectangle<int>(dynColumn[b], kRowB + 26, 2 * kSmallKnobW, 14), juce::Justification::centred);
        }
        g.setColour(colour::dim);
        g.drawText(pl("WSPÓLNE"), juce::Rectangle<int>(dynDivider + 6, kRowB + 26, 3 * kSmallKnobW, 14), juce::Justification::centred);
        g.setColour(colour::hairline);
        g.fillRect(dynDivider, kRowB + 30, 1, kPanelH - 44);
        g.setFont(uiFont(500, 11.5f));
        g.setColour(colour::dim);
        g.drawText("Dither", juce::Rectangle<int>(outPanel.getX() + kPad, kRowC + 138, 80, 26), juce::Justification::centredLeft);
    }

    void tick() {
        auto& m = processor.engine().meters;
        const auto p = processor.params();
        spectrum.tick();
        loudness.tick();
        for (size_t b = 0; b < kDynBands; ++b) reduction[b]->set(Meters::take(m.bandGrDb[b]));
        const float limGr = Meters::take(m.limiterGrHoldDb);
        const float outL = Meters::take(m.outPeak[0]), outR = Meters::take(m.outPeak[1]);
        limiterView.push(20.0f * std::log10(juce::jmax(1e-6f, juce::jmax(outL, outR))), limGr, static_cast<float>(p.ceilingDb));
        peaks.set(outL, outR, static_cast<float>(p.ceilingDb));
        correlation.set(m.correlation.load());
        Meters::take(m.inPeak[0]);
        Meters::take(m.inPeak[1]);
        const float clipDb = Meters::take(m.clipDb);
        clipShown = clipDb > clipShown ? clipDb : juce::jmax(clipDb, clipShown - 0.3f);
        const bool shaping = p.clip > 0.001 || p.warmth > 0.001;
        clipNote.setText(shaping ? pl("ze szczytów zdejmuje ") + num(clipShown > 0.05f ? clipShown : 0.0f, 1) + " dB" : pl("ciepło i clip wyłączone"),
                         shaping && clipShown > 0.05f ? colour::dies : colour::faint);
        // The deepest reduction of the last second.
        if (limGr <= grShown || ++grAge > 30) {
            grShown = limGr;
            grAge = 0;
        }
        limiterNote.setText(pl("redukcja ") + num(grShown < -0.05f ? grShown : 0.0f, 1) + " dB", grShown < -0.05f ? hue::reduction : colour::faint);
        // Held for a moment and falling slowly, so the number does not flicker between blocks.
        const float tpNow = Meters::take(m.truePeakDb, -100.0f);
        tpShown = tpNow > tpShown ? tpNow : juce::jmax(tpNow, tpShown - 0.4f);
        truePeakNote.setText(pl("True peak teraz ") + (tpShown > -90.0f ? num(tpShown, 1) : juce::String::fromUTF8("—")) + pl(" dBTP, sufit ") + num(p.ceilingDb, 1) +
                                 pl(" dBTP. Opóźnienie ") + juce::String(processor.getLatencySamples()) + pl(" próbek, DAW je wyrównuje."),
                             colour::dim);
        lowCutNote.setText(p.lowCutHz > kLowCutOffHz ? pl("12 dB/okt.") : pl("wyłączony"), colour::faint);
        stereoNote.setText(p.bassMonoHz > kBassMonoOffHz ? pl("mono poniżej ") + frequencyLabel(p.bassMonoHz) : pl("suma mono bez zmian"), colour::faint);
        dynPanel.setNote(p.dynOn ? frequencyLabel(p.xLowHz) + juce::String::fromUTF8(" · ") + frequencyLabel(p.xHighHz) : pl("wyłączona"),
                         p.dynOn ? colour::dim : colour::faint);
        eqPanel.setNote({}, colour::faint);
        compareNote.setText(p.compare ? pl("Słyszysz oryginał, wyrównany o ") + num(m.matchDb.load(), 1, true) + " dB" : juce::String(), colour::weak);
        if (shown != processor.selectedBand()) showBand(processor.selectedBand());
        for (auto* k : { &lowCut, &ratio, &attack, &release, &width, &bassMono, &input, &warmth, &clip, &drive, &ceiling, &limRelease }) k->refresh();
        for (size_t b = 0; b < kEqBands; ++b)
            for (auto* k : { eqHz[b].get(), eqDb[b].get(), eqQ[b].get() }) k->refresh();
        for (size_t b = 0; b < kDynBands; ++b) {
            threshold[b]->refresh();
            bandGain[b]->refresh();
        }
        presetBar.refresh();
    }

    SzlifProcessor& processor;
    wers::ui::PresetBar presetBar;
    SpectrumView spectrum;
    LoudnessPanel loudness;
    Panel eqPanel{ pl("KOREKTOR") }, dynPanel{ pl("DYNAMIKA") }, stereoPanel{ pl("STEREO") }, colourPanel{ pl("BARWA") },
        limiterPanel{ pl("LIMITER TRUE PEAK") }, outPanel{ pl("WYJŚCIE") };
    std::array<std::unique_ptr<Knob>, kEqBands> eqHz, eqDb, eqQ;
    std::array<std::unique_ptr<juce::ParameterAttachment>, kEqBands> modeLinks;
    wers::ui::SegmentRow bandPick, eqMode, ditherPick;
    Knob lowCut, ratio, attack, release, width, bassMono, input, warmth, clip, drive, ceiling, limRelease;
    std::array<std::unique_ptr<Knob>, kDynBands> threshold, bandGain;
    std::array<std::unique_ptr<ReductionBar>, kDynBands> reduction;
    std::array<std::unique_ptr<wers::ui::FlatButton>, kDynBands> solo;
    std::array<std::unique_ptr<ButtonLink>, kDynBands> soloLinks;
    std::array<juce::String, kDynBands> dynLabel;
    std::array<int, kDynBands> dynColumn{};
    int dynDivider = 0;
    wers::ui::FlatButton dynOn{ "" }, autoRelease{ "" }, compare{ pl("Porównaj") }, bypass{ "Bypass" };
    std::unique_ptr<ButtonLink> dynOnLink, autoReleaseLink, compareLink, bypassLink;
    std::unique_ptr<juce::ParameterAttachment> ditherLink;
    CorrelationMeter correlation;
    LimiterView limiterView;
    PeakMeter peaks;
    Caption compareNote, clipNote, limiterNote, truePeakNote, stereoNote, lowCutNote;
    float clipShown = 0.0f, grShown = 0.0f, tpShown = -100.0f;
    int grAge = 0;
    int shown = 0;
    juce::TooltipWindow tooltips{ this, 600 };
};

SzlifEditor::SzlifEditor(SzlifProcessor& owner) : juce::AudioProcessorEditor(owner), processor_(owner) {
    setLookAndFeel(&look_);
    root_ = std::make_unique<Root>(owner);
    addAndMakeVisible(*root_);
    root_->setBounds(0, 0, kWidth, kHeight);
    const float scale = juce::jlimit(0.6f, 1.6f, owner.uiScale());
    setResizable(true, true);
    setResizeLimits(juce::roundToInt(kWidth * 0.6f), juce::roundToInt(kHeight * 0.6f), juce::roundToInt(kWidth * 1.6f), juce::roundToInt(kHeight * 1.6f));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(juce::roundToInt(kWidth * scale), juce::roundToInt(kHeight * scale));
    updateNow();
    startTimerHz(30);
}

SzlifEditor::~SzlifEditor() {
    stopTimer();
    root_.reset();
    setLookAndFeel(nullptr);
}

void SzlifEditor::paint(juce::Graphics& g) { g.fillAll(colour::bg); }

void SzlifEditor::resized() {
    const float scale = static_cast<float>(getWidth()) / static_cast<float>(kWidth);
    root_->setTransform(juce::AffineTransform::scale(scale));
    processor_.setUiScale(scale);
}

void SzlifEditor::updateNow() { root_->tick(); }
ui::SpectrumView& SzlifEditor::spectrum() { return root_->spectrum; }
wers::ui::PresetBar& SzlifEditor::presetBar() { return root_->presetBar; }
void SzlifEditor::selectBand(int band) { root_->showBand(band); }
int SzlifEditor::shownBand() const { return root_->shown; }
void SzlifEditor::pickTarget(int index) { root_->loudness.pick(index); }
void SzlifEditor::pressMatch() { root_->loudness.pressMatch(); }
juce::String SzlifEditor::loudnessStatus() const { return root_->loudness.status.text(); }
juce::Button& SzlifEditor::compareButton() { return root_->compare; }

} // namespace szl
