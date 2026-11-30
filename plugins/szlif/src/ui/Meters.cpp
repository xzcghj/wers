#include "Meters.h"

namespace szl::ui {

namespace {
constexpr float kLoudTop = -4.0f, kLoudBottom = -34.0f;
float toDb(float g) { return 20.0f * std::log10(juce::jmax(1e-6f, g)); }
} // namespace

void LoudnessHistory::push(float shortTerm, float target) {
    values_[static_cast<size_t>(head_)] = shortTerm;
    head_ = (head_ + 1) % kColumns;
    filled_ = juce::jmin(filled_ + 1, kColumns);
    target_ = target;
    repaint();
}

void LoudnessHistory::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    auto y = [&](float lufs) { return r.getY() + (kLoudTop - juce::jlimit(kLoudBottom, kLoudTop, lufs)) / (kLoudTop - kLoudBottom) * r.getHeight(); };
    g.setColour(colour::bg.withAlpha(0.5f));
    g.fillRoundedRectangle(r, 6.0f);
    // Target line.
    juce::Path line;
    line.startNewSubPath(r.getX(), y(target_));
    line.lineTo(r.getRight(), y(target_));
    juce::Path dashed;
    const float dash[] = { 4.0f, 3.0f };
    juce::PathStrokeType(1.2f).createDashedStroke(dashed, line, dash, 2);
    g.setColour(hue::target.withAlpha(0.8f));
    g.fillPath(dashed);
    g.setFont(uiFont(500, 10.0f));
    g.drawText(pl("cel"), juce::Rectangle<float>(r.getX() + 4.0f, y(target_) - 13.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    if (filled_ < 2) return;
    juce::Path p;
    const float step = r.getWidth() / (kColumns - 1);
    bool started = false;
    for (int i = 0; i < filled_; ++i) {
        const int idx = (head_ - filled_ + i + kColumns) % kColumns;
        const float v = values_[static_cast<size_t>(idx)];
        const float x = r.getRight() - (filled_ - 1 - i) * step;
        if (v < kLoudBottom - 10.0f) {
            started = false;
            continue;
        }
        if (!started) p.startNewSubPath(x, y(v));
        else p.lineTo(x, y(v));
        started = true;
    }
    g.setColour(colour::accent);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LoudnessBar::set(float lufs, float target) {
    if (std::abs(lufs - lufs_) > 0.05f || target != target_) {
        lufs_ = lufs;
        target_ = target;
        repaint();
    }
}

void LoudnessBar::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    g.setFont(uiFont(500, 11.0f));
    g.setColour(colour::dim);
    g.drawText(name_, r.withWidth(84.0f), juce::Justification::centredLeft);
    const auto bar = juce::Rectangle<float>(r.getX() + 86.0f, r.getCentreY() - 4.0f, r.getWidth() - 86.0f - 70.0f, 8.0f);
    g.setColour(colour::raised);
    g.fillRoundedRectangle(bar, 3.0f);
    auto x = [&](float lufs) { return bar.getX() + (juce::jlimit(kLoudBottom, kLoudTop, lufs) - kLoudBottom) / (kLoudTop - kLoudBottom) * bar.getWidth(); };
    if (lufs_ > kLoudBottom) {
        const bool over = lufs_ > target_ + 1.0f;
        g.setColour(over ? hue::target : colour::accent);
        g.fillRoundedRectangle(bar.withRight(x(lufs_)), 3.0f);
    }
    g.setColour(hue::target);
    g.fillRect(x(target_) - 1.0f, bar.getY() - 3.0f, 2.0f, bar.getHeight() + 6.0f);
    g.setFont(uiFont(600, 12.0f));
    g.setColour(colour::text);
    g.drawText(lufs_ > -70.0f ? num(lufs_, 1) : juce::String::fromUTF8("—"), juce::Rectangle<float>(bar.getRight() + 6.0f, r.getY(), 64.0f, r.getHeight()),
               juce::Justification::centredRight);
}

void LimiterView::push(float peakDb, float gainDb, float ceilingDb) {
    peak_[static_cast<size_t>(head_)] = peakDb;
    gain_[static_cast<size_t>(head_)] = gainDb;
    head_ = (head_ + 1) % kColumns;
    ceiling_ = ceilingDb;
    repaint();
}

void LimiterView::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    g.setColour(colour::bg.withAlpha(0.55f));
    g.fillRoundedRectangle(r, 6.0f);
    const auto inner = r.reduced(4.0f, 6.0f);
    // Levels from -30 dB to 0 dB for the output, 0 to -12 dB for the gain (from the top).
    auto yLevel = [&](float db) { return inner.getBottom() - (juce::jlimit(-30.0f, 0.0f, db) + 30.0f) / 30.0f * inner.getHeight(); };
    auto yGain = [&](float db) { return inner.getY() + juce::jlimit(0.0f, 12.0f, -db) / 12.0f * inner.getHeight(); };
    const float w = inner.getWidth() / kColumns;
    g.setColour(hue::input.withAlpha(0.45f));
    for (int i = 0; i < kColumns; ++i) {
        const int idx = (head_ + i) % kColumns;
        const float top = yLevel(peak_[static_cast<size_t>(idx)]);
        g.fillRect(inner.getX() + i * w, top, juce::jmax(1.0f, w), inner.getBottom() - top);
    }
    g.setColour(colour::weak.withAlpha(0.7f));
    g.drawHorizontalLine(juce::roundToInt(yLevel(ceiling_)), inner.getX(), inner.getRight());
    // The gain taken away hangs from the top as a coral area with a line on its edge.
    juce::Path area, edge;
    area.startNewSubPath(inner.getX(), inner.getY());
    for (int i = 0; i < kColumns; ++i) {
        const int idx = (head_ + i) % kColumns;
        const float x = inner.getX() + i * w, y = yGain(gain_[static_cast<size_t>(idx)]);
        area.lineTo(x, y);
        if (i == 0) edge.startNewSubPath(x, y);
        else edge.lineTo(x, y);
    }
    area.lineTo(inner.getRight(), inner.getY());
    area.closeSubPath();
    g.setColour(hue::reduction.withAlpha(0.22f));
    g.fillPath(area);
    g.setColour(hue::reduction);
    g.strokePath(edge, juce::PathStrokeType(1.4f));
    g.setFont(uiFont(500, 10.0f));
    g.setColour(colour::faint);
    g.drawText(pl("sufit"), juce::Rectangle<float>(inner.getRight() - 40.0f, yLevel(ceiling_) - 13.0f, 40.0f, 12.0f), juce::Justification::centredRight);
}

void PeakMeter::set(float left, float right, float ceilingDb) {
    const float v[2] = { toDb(left), toDb(right) };
    for (size_t c = 0; c < 2; ++c) {
        level_[c] = v[c] > level_[c] ? v[c] : juce::jmax(v[c], level_[c] - 1.2f);
        if (v[c] >= hold_[c] || ++holdAge_[c] > 45) {
            hold_[c] = v[c];
            holdAge_[c] = 0;
        }
    }
    ceiling_ = ceilingDb;
    repaint();
}

void PeakMeter::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    auto x = [&](const juce::Rectangle<float>& bar, float db) { return bar.getX() + (juce::jlimit(-48.0f, 0.0f, db) + 48.0f) / 48.0f * bar.getWidth(); };
    for (int c = 0; c < 2; ++c) {
        const auto bar = juce::Rectangle<float>(r.getX() + 16.0f, r.getY() + 4.0f + c * 14.0f, r.getWidth() - 16.0f, 9.0f);
        g.setFont(uiFont(600, 10.0f));
        g.setColour(colour::faint);
        g.drawText(c == 0 ? "L" : "P", juce::Rectangle<float>(r.getX(), bar.getY() - 2.0f, 14.0f, 13.0f), juce::Justification::centredLeft);
        g.setColour(colour::raised);
        g.fillRoundedRectangle(bar, 3.0f);
        const float lv = level_[static_cast<size_t>(c)];
        if (lv > -48.0f) {
            g.setColour(lv > ceiling_ - 0.05f ? colour::weak : colour::accent);
            g.fillRoundedRectangle(bar.withRight(x(bar, lv)), 3.0f);
        }
        g.setColour(colour::text);
        const float hx = x(bar, hold_[static_cast<size_t>(c)]);
        if (hold_[static_cast<size_t>(c)] > -48.0f) g.fillRect(hx - 1.0f, bar.getY(), 2.0f, bar.getHeight());
        g.setColour(colour::weak);
        g.fillRect(x(bar, ceiling_) - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    }
    g.setFont(uiFont(500, 10.0f));
    g.setColour(colour::faint);
    const auto scale = juce::Rectangle<float>(r.getX() + 16.0f, r.getY() + 32.0f, r.getWidth() - 16.0f, 12.0f);
    for (float db : { -48.0f, -24.0f, -12.0f, -6.0f, 0.0f }) {
        const float sx = x(scale, db);
        const auto box = db >= 0.0f ? juce::Rectangle<float>(sx - 28.0f, scale.getY(), 28.0f, 12.0f) : juce::Rectangle<float>(sx - 14.0f, scale.getY(), 28.0f, 12.0f);
        g.drawText(num(db, 0), box, db >= 0.0f ? juce::Justification::centredRight : juce::Justification::centred);
    }
}

void CorrelationMeter::set(float c) {
    if (std::abs(c - value_) > 0.005f) {
        value_ = c;
        repaint();
    }
}

void CorrelationMeter::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const auto bar = juce::Rectangle<float>(r.getX(), r.getY() + 16.0f, r.getWidth(), 8.0f);
    g.setFont(uiFont(500, 11.0f));
    g.setColour(colour::dim);
    g.drawText(pl("Korelacja"), r.withHeight(14.0f), juce::Justification::centredLeft);
    g.setColour(colour::text);
    g.setFont(uiFont(600, 11.5f));
    g.drawText(num(value_, 2, true), r.withHeight(14.0f), juce::Justification::centredRight);
    g.setColour(colour::raised);
    g.fillRoundedRectangle(bar, 3.0f);
    const float mid = bar.getCentreX(), x = bar.getX() + (juce::jlimit(-1.0f, 1.0f, value_) + 1.0f) * 0.5f * bar.getWidth();
    g.setColour(value_ < 0.0f ? colour::dies : value_ < 0.3f ? colour::weak : colour::accent);
    g.fillRect(juce::jmin(mid, x), bar.getY(), std::abs(x - mid), bar.getHeight());
    g.setColour(colour::faint);
    g.fillRect(mid - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
}

void ReductionBar::set(float db) {
    const float shown = db > db_ ? db : juce::jmax(db, db_ - 0.4f);
    if (std::abs(shown - db_) > 0.01f) {
        db_ = shown;
        repaint();
    }
}

void ReductionBar::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    const auto bar = juce::Rectangle<float>(r.getX(), r.getCentreY() - 3.0f, r.getWidth() - 44.0f, 6.0f);
    g.setColour(colour::raised);
    g.fillRoundedRectangle(bar, 3.0f);
    if (db_ > 0.05f) {
        g.setColour(colour_);
        g.fillRoundedRectangle(bar.withWidth(juce::jlimit(0.0f, 1.0f, db_ / 12.0f) * bar.getWidth()), 3.0f);
    }
    g.setFont(uiFont(600, 11.0f));
    g.setColour(db_ > 0.05f ? colour::text : colour::faint);
    g.drawText(num(db_ > 0.05f ? -db_ : 0.0f, 1) + " dB", juce::Rectangle<float>(bar.getRight() + 2.0f, r.getY(), 42.0f, r.getHeight()), juce::Justification::centredRight);
}

} // namespace szl::ui
