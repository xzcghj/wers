#include "SpectrumView.h"
#include "plugin/SzlifProcessor.h"

namespace szl::ui {

namespace {
constexpr float kTopDb = -6.0f, kBottomDb = -84.0f; // the spectrum's scale, after the tilt
constexpr float kTiltPerOctave = 4.5f;              // music falls about this much per octave: tilted, it reads flat
constexpr float kNodeRadius = 7.5f, kGrab = 13.0f;
const char* kBandNames[kEqBands] = { "Dół", "Niski środek", "Wysoki środek", "Góra" };

double tiltAt(double hz) { return kTiltPerOctave * std::log2(hz / 1000.0); }

// Where the long-term spectrum of a typical master sits, relative to its own mid band: flat after the tilt,
// falling away below 50 Hz and above 12 kHz.
double corridorShape(double hz) {
    if (hz < 50.0) return -6.0 * std::log2(50.0 / hz);
    if (hz > 12000.0) return -8.0 * std::log2(hz / 12000.0);
    return 0.0;
}
} // namespace

SpectrumView::SpectrumView(SzlifProcessor& p) : processor_(p), buffer_(static_cast<size_t>(2 * kFftSize), 0.0f) {
    fast_.fill(kBottomDb);
    slow_.fill(kBottomDb);
    setRepaintsOnMouseActivity(false);
}

juce::Rectangle<float> SpectrumView::plot() const { return getLocalBounds().toFloat().reduced(14.0f, 12.0f).withTrimmedBottom(18.0f).withTrimmedRight(26.0f); }

float SpectrumView::xForHz(double hz) const {
    const auto r = plot();
    const double t = std::log(hz / kMinHz) / std::log(static_cast<double>(kMaxHz) / kMinHz);
    return r.getX() + static_cast<float>(t) * r.getWidth();
}
double SpectrumView::hzForX(float x) const {
    const auto r = plot();
    const double t = (x - r.getX()) / r.getWidth();
    return kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, t);
}
float SpectrumView::yForEqDb(double db) const {
    const auto r = plot();
    return r.getCentreY() - static_cast<float>(db / kEqRangeDb) * r.getHeight() * 0.46f;
}
double SpectrumView::eqDbForY(float y) const {
    const auto r = plot();
    return (r.getCentreY() - y) / (r.getHeight() * 0.46f) * kEqRangeDb;
}
float SpectrumView::yForSpectrum(float db) const {
    const auto r = plot();
    return r.getY() + (kTopDb - db) / (kTopDb - kBottomDb) * r.getHeight();
}

juce::RangedAudioParameter* SpectrumView::param(const char* id) const { return processor_.state().getParameter(id); }
float SpectrumView::value(const char* id) const { return processor_.state().getRawParameterValue(id)->load(); }

juce::Point<float> SpectrumView::bandPoint(int band) const {
    const auto b = static_cast<size_t>(band);
    return { xForHz(value(ids::eqHz[b])), yForEqDb(value(ids::eqDb[b])) };
}
juce::Point<float> SpectrumView::lowCutPoint() const {
    const float hz = value(ids::lowCut);
    const auto r = plot();
    return { hz <= kLowCutOffHz ? r.getX() + 8.0f : xForHz(hz), r.getBottom() - 12.0f };
}
float SpectrumView::splitX(int which) const { return xForHz(value(which == 0 ? ids::xLow : ids::xHigh)); }

int SpectrumView::hitTest(juce::Point<float> p) const {
    int best = -1;
    float bestDist = kGrab;
    for (int b = 0; b < kEqBands; ++b) {
        const float d = bandPoint(b).getDistanceFrom(p);
        if (d < bestDist) best = b, bestDist = d;
    }
    if (best >= 0) return best;
    if (lowCutPoint().getDistanceFrom(p) < kGrab) return 4;
    if (value(ids::dynOn) > 0.5f) {
        for (int s = 0; s < 2; ++s)
            if (std::abs(splitX(s) - p.x) < 6.0f && plot().contains(p)) return 5 + s;
    }
    return -1;
}

float SpectrumView::balanceAt(double hz) const {
    const double t = std::log(hz / kMinHz) / std::log(static_cast<double>(kMaxHz) / kMinHz);
    const int i = juce::jlimit(0, kPoints - 1, static_cast<int>(std::lround(t * (kPoints - 1))));
    return slow_[static_cast<size_t>(i)];
}

void SpectrumView::readAudio() {
    std::fill(buffer_.begin(), buffer_.end(), 0.0f);
    processor_.engine().spectrum.copyLatest(buffer_.data(), kFftSize);
    window_.multiplyWithWindowingTable(buffer_.data(), static_cast<size_t>(kFftSize));
    fft_.performFrequencyOnlyForwardTransform(buffer_.data(), true);
    const double fs = processor_.sampleRate();
    const double binHz = fs / kFftSize;
    // A sine of amplitude 1 peaks at N/4 with a Hann window.
    const double scale = 4.0 / kFftSize;
    for (int i = 0; i < kPoints; ++i) {
        const double lo = kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, (i - 0.5) / (kPoints - 1));
        const double hi = kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, (i + 0.5) / (kPoints - 1));
        const double centre = std::sqrt(lo * hi);
        auto binPower = [this](int k) { return static_cast<double>(buffer_[static_cast<size_t>(k)]) * buffer_[static_cast<size_t>(k)]; };
        double power = 0.0;
        if (hi - lo < 2.0 * binHz) {
            // Narrower than the bins: read between the two nearest.
            const double at = juce::jlimit(1.0, kFftSize / 2.0 - 2.0, centre / binHz);
            const int k = static_cast<int>(at);
            const double f = at - k;
            power = (1.0 - f) * binPower(k) + f * binPower(k + 1);
        } else {
            // Wider: the mean power of the bins it covers, a smooth reading.
            const int a = juce::jlimit(1, kFftSize / 2 - 1, static_cast<int>(std::ceil(lo / binHz)));
            const int b = juce::jlimit(a + 1, kFftSize / 2, static_cast<int>(std::floor(hi / binHz)) + 1);
            for (int k = a; k < b; ++k) power += binPower(k);
            power /= (b - a);
        }
        const float db = static_cast<float>(10.0 * std::log10(power * scale * scale + 1e-14) + tiltAt(centre));
        auto& f = fast_[static_cast<size_t>(i)];
        f = db > f ? db : juce::jmax(db, f - 1.5f);
        auto& s = slow_[static_cast<size_t>(i)];
        s = haveSlow_ ? s + 0.012f * (db - s) : db;
    }
    haveSlow_ = true;
}

void SpectrumView::tick() {
    readAudio();
    repaint();
}

void SpectrumView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(colour::surface);
    g.fillRoundedRectangle(bounds, 12.0f);
    g.setColour(colour::hairline.withAlpha(0.6f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.0f);
    const auto r = plot();
    const double fs = processor_.sampleRate();

    // Grid: frequencies along the bottom, EQ decibels on the right.
    g.setFont(uiFont(500, 10.5f));
    for (double hz : { 30.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) {
        const float x = xForHz(hz);
        g.setColour(colour::hairline.withAlpha(0.35f));
        g.drawVerticalLine(juce::roundToInt(x), r.getY(), r.getBottom());
        g.setColour(colour::faint);
        g.drawText(frequencyLabel(hz), juce::Rectangle<float>(x - 24.0f, r.getBottom() + 3.0f, 48.0f, 14.0f), juce::Justification::centred);
    }
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 }) {
        const float y = yForEqDb(db);
        g.setColour(colour::hairline.withAlpha(db == 0.0 ? 0.7f : 0.3f));
        g.drawHorizontalLine(juce::roundToInt(y), r.getX(), r.getRight());
        g.setColour(colour::faint);
        g.drawText(num(db, 0, true), juce::Rectangle<float>(r.getRight() + 2.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight);
    }

    // Where a typical master's long-term spectrum sits, around this one's own middle.
    double mid = 0.0;
    int count = 0;
    for (int i = 0; i < kPoints; ++i) {
        const double hz = kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, static_cast<double>(i) / (kPoints - 1));
        if (hz >= 100.0 && hz <= 5000.0) mid += std::pow(10.0, slow_[static_cast<size_t>(i)] / 10.0), ++count;
    }
    // The mean of the energy, not of the decibels: a few deep gaps between notes must not pull it down.
    mid = 10.0 * std::log10(mid / juce::jmax(1, count) + 1e-20);
    const bool live = mid > kBottomDb + 6.0;
    if (live) {
        juce::Path band;
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k <= 60; ++k) {
                const int i = pass == 0 ? k : 60 - k;
                const double hz = kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, i / 60.0);
                const float y = yForSpectrum(static_cast<float>(mid + corridorShape(hz) + (pass == 0 ? 3.5 : -3.5)));
                if (k == 0 && pass == 0) band.startNewSubPath(xForHz(hz), y);
                else band.lineTo(xForHz(hz), y);
            }
        band.closeSubPath();
        g.setColour(hue::target.withAlpha(0.07f));
        g.fillPath(band);
        g.setColour(hue::target.withAlpha(0.22f));
        g.strokePath(band, juce::PathStrokeType(1.0f));
    }

    // The spectrum: the long-term balance filled, the moment as a thin line.
    auto spectrumPath = [&](const std::array<float, kPoints>& v, bool closed) {
        juce::Path p;
        for (int i = 0; i < kPoints; ++i) {
            const float x = r.getX() + r.getWidth() * static_cast<float>(i) / (kPoints - 1);
            const float y = juce::jlimit(r.getY(), r.getBottom(), yForSpectrum(v[static_cast<size_t>(i)]));
            if (i == 0) {
                if (closed) {
                    p.startNewSubPath(x, r.getBottom());
                    p.lineTo(x, y);
                } else {
                    p.startNewSubPath(x, y);
                }
            } else {
                p.lineTo(x, y);
            }
        }
        if (closed) {
            p.lineTo(r.getRight(), r.getBottom());
            p.closeSubPath();
        }
        return p;
    };
    g.setColour(hue::input.withAlpha(0.22f));
    g.fillPath(spectrumPath(slow_, true));
    g.setColour(colour::accent.withAlpha(0.45f));
    g.strokePath(spectrumPath(fast_, false), juce::PathStrokeType(1.1f));

    // Splits of the dynamics.
    const auto p = processor_.params();
    if (p.dynOn) {
        for (int s = 0; s < 2; ++s) {
            const float x = splitX(s);
            juce::Path line;
            line.startNewSubPath(x, r.getY());
            line.lineTo(x, r.getBottom());
            juce::Path dashed;
            const float dash[] = { 4.0f, 4.0f };
            juce::PathStrokeType(1.2f).createDashedStroke(dashed, line, dash, 2);
            g.setColour((hover_ == 5 + s || dragging_ == 5 + s ? colour::text : colour::dim).withAlpha(0.7f));
            g.fillPath(dashed);
        }
        g.setFont(uiFont(600, 10.5f));
        const float edges[4] = { r.getX(), splitX(0), splitX(1), r.getRight() };
        const char* names[3] = { "NISKIE", "ŚRODEK", "WYSOKIE" };
        for (int b = 0; b < kDynBands; ++b) {
            g.setColour(hue::dyn[b].withAlpha(0.8f));
            g.drawText(pl(names[b]), juce::Rectangle<float>(edges[b], r.getY() + 2.0f, edges[b + 1] - edges[b], 14.0f), juce::Justification::centred);
        }
    }

    // The EQ: the middle as a solid line, the sides dashed when they differ.
    auto curve = [&](bool side) {
        juce::Path c;
        for (int i = 0; i <= 200; ++i) {
            const double hz = kMinHz * std::pow(static_cast<double>(kMaxHz) / kMinHz, i / 200.0);
            const float y = juce::jlimit(r.getY(), r.getBottom(), yForEqDb(eqResponseDb(p, fs, hz, side)));
            if (i == 0) c.startNewSubPath(xForHz(hz), y);
            else c.lineTo(xForHz(hz), y);
        }
        return c;
    };
    bool split = false;
    for (auto m : p.eqMode) split = split || m != EqMode::Stereo;
    if (split) {
        juce::Path dashed;
        const float dash[] = { 5.0f, 4.0f };
        juce::PathStrokeType(1.8f).createDashedStroke(dashed, curve(true), dash, 2);
        g.setColour(hue::side.withAlpha(0.9f));
        g.fillPath(dashed);
    }
    g.setColour(colour::text.withAlpha(0.92f));
    g.strokePath(curve(false), juce::PathStrokeType(2.0f));

    // Low cut on the floor.
    {
        const auto lc = lowCutPoint();
        const bool on = p.lowCutHz > kLowCutOffHz;
        const bool active = hover_ == 4 || dragging_ == 4;
        g.setColour(colour::raised);
        g.fillEllipse(lc.x - 6.0f, lc.y - 6.0f, 12.0f, 12.0f);
        g.setColour(on ? colour::text : colour::faint);
        g.drawEllipse(lc.x - 6.0f, lc.y - 6.0f, 12.0f, 12.0f, active ? 2.0f : 1.3f);
        g.setFont(uiFont(600, 10.5f));
        g.drawText(on ? frequencyLabel(p.lowCutHz) : pl("filtr dolny"), juce::Rectangle<float>(lc.x + 9.0f, lc.y - 7.0f, 80.0f, 14.0f), juce::Justification::centredLeft);
    }

    // Band points.
    const int selected = processor_.selectedBand();
    for (int b = 0; b < kEqBands; ++b) {
        const auto pt = bandPoint(b);
        const bool active = hover_ == b || dragging_ == b;
        const auto c = hue::eq[b];
        if (b == selected) {
            g.setColour(c.withAlpha(0.25f));
            g.fillEllipse(pt.x - kNodeRadius - 5.0f, pt.y - kNodeRadius - 5.0f, (kNodeRadius + 5.0f) * 2.0f, (kNodeRadius + 5.0f) * 2.0f);
        }
        g.setColour(c);
        g.fillEllipse(pt.x - kNodeRadius, pt.y - kNodeRadius, kNodeRadius * 2.0f, kNodeRadius * 2.0f);
        g.setColour(active || b == selected ? colour::text : colour::bg);
        g.drawEllipse(pt.x - kNodeRadius, pt.y - kNodeRadius, kNodeRadius * 2.0f, kNodeRadius * 2.0f, active ? 2.2f : 1.4f);
        g.setFont(uiFont(600, 10.5f));
        g.setColour(colour::ink);
        g.drawText(juce::String(b + 1), juce::Rectangle<float>(pt.x - kNodeRadius, pt.y - kNodeRadius, kNodeRadius * 2.0f, kNodeRadius * 2.0f), juce::Justification::centred);
        const auto mode = p.eqMode[static_cast<size_t>(b)];
        if (mode != EqMode::Stereo) {
            g.setColour(mode == EqMode::Side ? hue::side : colour::text);
            g.drawText(mode == EqMode::Side ? pl("B") : pl("Ś"), juce::Rectangle<float>(pt.x + 7.0f, pt.y - 17.0f, 12.0f, 12.0f), juce::Justification::centred);
        }
        if (active) {
            const auto b2 = static_cast<size_t>(b);
            const juce::String text = pl(kBandNames[b]) + "  " + frequencyLabel(p.eqHz[b2]) + "  " + num(p.eqDb[b2], 1, true) + " dB  Q " + num(p.eqQ[b2], 2);
            g.setFont(uiFont(600, 11.5f));
            const float w = static_cast<float>(juce::GlyphArrangement::getStringWidthInt(uiFont(600, 11.5f), text)) + 16.0f;
            auto box = juce::Rectangle<float>(pt.x - w * 0.5f, pt.y - 38.0f, w, 22.0f);
            if (box.getY() < r.getY()) box.setY(pt.y + 16.0f);
            box = box.constrainedWithin(r);
            g.setColour(colour::bg.withAlpha(0.88f));
            g.fillRoundedRectangle(box, 6.0f);
            g.setColour(c);
            g.drawText(text, box, juce::Justification::centred);
        }
    }

    // What lies under the mouse.
    if (mouse_.x >= r.getX() && dragging_ < 0 && hover_ < 0 && r.contains(mouse_)) {
        g.setColour(colour::hairline);
        g.drawVerticalLine(juce::roundToInt(mouse_.x), r.getY(), r.getBottom());
        g.setFont(uiFont(500, 11.0f));
        g.setColour(colour::dim);
        g.drawText(frequencyLabel(hzForX(mouse_.x)) + "  " + num(eqDbForY(mouse_.y), 1, true) + " dB",
                   juce::Rectangle<float>(mouse_.x + 6.0f, r.getY() + 18.0f, 120.0f, 14.0f), juce::Justification::centredLeft);
    }

    // Legend.
    g.setFont(uiFont(500, 11.0f));
    const float ly = r.getY() + (p.dynOn ? 20.0f : 2.0f);
    auto legend = [&](float x, juce::Colour c, const juce::String& t, bool fill) {
        if (fill) {
            g.setColour(c);
            g.fillRect(x, ly + 4.0f, 14.0f, 7.0f);
        } else {
            g.setColour(c);
            g.fillRect(x, ly + 7.0f, 14.0f, 2.0f);
        }
        g.setColour(colour::dim);
        g.drawText(t, juce::Rectangle<float>(x + 19.0f, ly, 140.0f, 15.0f), juce::Justification::centredLeft);
    };
    legend(r.getX() + 8.0f, colour::text, pl("korektor"), false);
    legend(r.getX() + 96.0f, hue::input.withAlpha(0.6f), pl("balans tonalny"), true);
    legend(r.getX() + 214.0f, colour::accent.withAlpha(0.7f), pl("teraz"), false);
    if (live) legend(r.getX() + 286.0f, hue::target.withAlpha(0.5f), pl("typowy master"), true);
}

void SpectrumView::mouseMove(const juce::MouseEvent& e) {
    mouse_ = e.position;
    const int h = hitTest(e.position);
    if (h != hover_) hover_ = h;
    setMouseCursor(h >= 4 && h != 4 ? juce::MouseCursor::LeftRightResizeCursor : h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void SpectrumView::mouseExit(const juce::MouseEvent&) {
    mouse_ = { -1.0f, -1.0f };
    hover_ = -1;
    repaint();
}

void SpectrumView::begin(int what) {
    auto gesture = [this](const char* id) {
        if (auto* q = param(id)) q->beginChangeGesture();
    };
    if (what >= 0 && what < kEqBands) {
        gesture(ids::eqHz[what]);
        gesture(ids::eqDb[what]);
    } else if (what == 4) {
        gesture(ids::lowCut);
    } else if (what >= 5) {
        gesture(what == 5 ? ids::xLow : ids::xHigh);
    }
}

void SpectrumView::end() {
    auto gesture = [this](const char* id) {
        if (auto* q = param(id)) q->endChangeGesture();
    };
    const int what = dragging_;
    if (what >= 0 && what < kEqBands) {
        gesture(ids::eqHz[what]);
        gesture(ids::eqDb[what]);
    } else if (what == 4) {
        gesture(ids::lowCut);
    } else if (what >= 5) {
        gesture(what == 5 ? ids::xLow : ids::xHigh);
    }
}

void SpectrumView::setPlain(const char* id, float plain) {
    if (auto* q = param(id)) q->setValueNotifyingHost(q->convertTo0to1(q->getNormalisableRange().snapToLegalValue(plain)));
}

void SpectrumView::mouseDown(const juce::MouseEvent& e) {
    dragging_ = hitTest(e.position);
    if (dragging_ < 0) return;
    if (dragging_ < kEqBands) processor_.setSelectedBand(dragging_);
    dragStart_ = e.position;
    startX_ = dragging_ < kEqBands ? bandPoint(dragging_).x : dragging_ == 4 ? lowCutPoint().x : splitX(dragging_ - 5);
    if (dragging_ < kEqBands) {
        startHz_ = value(ids::eqHz[dragging_]);
        startDb_ = value(ids::eqDb[dragging_]);
    } else if (dragging_ == 4) {
        startHz_ = value(ids::lowCut);
    } else {
        startHz_ = value(dragging_ == 5 ? ids::xLow : ids::xHigh);
    }
    begin(dragging_);
    repaint();
}

void SpectrumView::mouseDrag(const juce::MouseEvent& e) {
    if (dragging_ < 0) return;
    // Shift moves five times finer, from where the drag started.
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const auto delta = (e.position - dragStart_) * fine;
    const float x = startX_ + delta.x;
    if (dragging_ < kEqBands) {
        setPlain(ids::eqHz[dragging_], static_cast<float>(hzForX(x)));
        setPlain(ids::eqDb[dragging_], static_cast<float>(eqDbForY(yForEqDb(startDb_) + delta.y)));
    } else if (dragging_ == 4) {
        // Pulled to the far left, the low cut switches off.
        setPlain(ids::lowCut, x < plot().getX() + 10.0f ? 10.0f : static_cast<float>(hzForX(x)));
    } else {
        const bool low = dragging_ == 5;
        double hz = hzForX(x);
        // The splits keep apart: the high one at least 1,5 times the low one.
        if (low) hz = juce::jmin(hz, static_cast<double>(value(ids::xHigh)) / 1.5);
        else hz = juce::jmax(hz, static_cast<double>(value(ids::xLow)) * 1.5);
        setPlain(low ? ids::xLow : ids::xHigh, static_cast<float>(hz));
    }
    mouse_ = e.position;
    repaint();
}

void SpectrumView::mouseUp(const juce::MouseEvent&) {
    if (dragging_ >= 0) end();
    dragging_ = -1;
    repaint();
}

void SpectrumView::mouseDoubleClick(const juce::MouseEvent& e) {
    const int h = hitTest(e.position);
    auto reset = [this](const char* id) {
        if (auto* q = param(id)) {
            q->beginChangeGesture();
            q->setValueNotifyingHost(q->getDefaultValue());
            q->endChangeGesture();
        }
    };
    if (h >= 0 && h < kEqBands) {
        reset(ids::eqDb[h]);
        reset(ids::eqQ[h]);
    } else if (h == 4) {
        reset(ids::lowCut);
    } else if (h >= 5) {
        reset(h == 5 ? ids::xLow : ids::xHigh);
    }
    repaint();
}

void SpectrumView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const int h = hitTest(e.position);
    if (h < 0 || h >= kEqBands) return;
    auto* q = param(ids::eqQ[h]);
    const float now = value(ids::eqQ[h]);
    q->beginChangeGesture();
    setPlain(ids::eqQ[h], now * std::pow(2.0f, w.deltaY * 1.5f));
    q->endChangeGesture();
    processor_.setSelectedBand(h);
    repaint();
}

} // namespace szl::ui
