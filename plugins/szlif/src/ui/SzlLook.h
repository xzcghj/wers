#pragma once
#include "Theme.h"

namespace szl::ui {

using namespace wers::ui;

// Colour means the same everywhere: each EQ band and each dynamics band has its own hue, mint is the master
// and what you press, coral the gain taken away, amber the target and anything that warns.
namespace hue {
inline const juce::Colour eq[4] = { juce::Colour(0xffff9f6b), juce::Colour(0xffffd36b), juce::Colour(0xff6be3ff), juce::Colour(0xffb78bff) };
inline const juce::Colour dyn[3] = { juce::Colour(0xffff8a6b), juce::Colour(0xff4fe3c1), juce::Colour(0xff7aa8ff) };
inline const juce::Colour side{ 0xffb78bff };
inline const juce::Colour input{ 0xff8a8db0 };
inline const juce::Colour output = colour::accent;
inline const juce::Colour reduction = colour::dies;
inline const juce::Colour target = colour::weak;
} // namespace hue

// Rotary knobs keep their colour in the slider's thumbColourId and are bipolar when the property says so.
class SzlLook final : public WersLook {
public:
    SzlLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float pos, float startAngle, float endAngle, juce::Slider&) override;
};

// A titled frame behind a group of controls. The note on the right says what the group is doing now.
class Panel final : public juce::Component {
public:
    explicit Panel(const juce::String& title) : title_(title) { setInterceptsMouseClicks(false, false); }
    void setNote(const juce::String& note, juce::Colour c) {
        if (note != note_ || c != noteColour_) {
            note_ = note;
            noteColour_ = c;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat();
        g.setColour(colour::surface);
        g.fillRoundedRectangle(r, 12.0f);
        g.setColour(colour::hairline.withAlpha(0.6f));
        g.drawRoundedRectangle(r.reduced(0.5f), 12.0f, 1.0f);
        g.setFont(uiFont(600, 12.0f));
        g.setColour(colour::dim);
        g.drawText(title_, juce::Rectangle<float>(14.0f, 6.0f, r.getWidth() - 28.0f, 18.0f), juce::Justification::centredLeft);
        if (note_.isNotEmpty()) {
            g.setFont(uiFont(500, 11.0f));
            g.setColour(noteColour_);
            g.drawText(note_, juce::Rectangle<float>(14.0f, 6.0f, r.getWidth() - 28.0f, 18.0f), juce::Justification::centredRight);
        }
    }
private:
    juce::String title_, note_;
    juce::Colour noteColour_;
};

// One or two lines of quiet text.
class Caption final : public juce::Component {
public:
    Caption() { setInterceptsMouseClicks(false, false); }
    void setText(const juce::String& t, juce::Colour c = colour::faint) {
        if (t != text_ || c != colour_) {
            text_ = t;
            colour_ = c;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override {
        g.setFont(uiFont(500, 11.5f));
        g.setColour(colour_);
        g.drawFittedText(text_, getLocalBounds(), juce::Justification::centred, 2, 0.8f);
    }
    const juce::String& text() const noexcept { return text_; }
private:
    juce::String text_;
    juce::Colour colour_ = colour::faint;
};

// Decimal comma, with a sign when asked.
inline juce::String num(double v, int decimals, bool sign = false) {
    auto s = juce::String(v, decimals).replaceCharacter('.', ',');
    if (sign && v > 0.0 && s.getDoubleValue() != 0.0) s = "+" + s;
    return s.replace("-", juce::String::fromUTF8("−"));
}

} // namespace szl::ui
