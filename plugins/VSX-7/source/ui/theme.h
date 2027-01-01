// Colours, fonts and text drawing of the desktop editor (SPEC §11).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace vsx7::ui {

#include "ui_data.inc"

using Area = juce::Rectangle<float>;
using Just = juce::Justification;

enum class Face { Medium, SemiBold, Wordmark };

// Font of `size` px per em; `spacing` is the letter spacing in em.
juce::Font font(Face face, float size, float spacing = 0.f);
inline juce::Font semiBold(float size, float spacing = 0.f) { return font(Face::SemiBold, size, spacing); }
inline juce::Font medium(float size, float spacing = 0.f) { return font(Face::Medium, size, spacing); }

inline juce::String utf8(const char* s) { return juce::String::fromUTF8(s); }

float textWidth(const juce::Font& f, const juce::String& text);
// One line inside `area`; an arrow character, which the fonts lack, is drawn as a shape.
void drawText(juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, Area area,
              Just just = Just::centred);
// One line centred on x with its baseline at y.
void drawLegend(juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, float x, float y);
// Shortens to fit `width` with an ellipsis.
juce::String fitted(const juce::String& text, const juce::Font& f, float width);
// A small triangle pointing down.
void drawMenuArrow(juce::Graphics& g, juce::Colour c, float x, float centreY);

// Tooltips in the colours of the interface.
class Look final : public juce::LookAndFeel_V4 {
 public:
  Look();
  juce::Rectangle<int> getTooltipBounds(const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override;
  void drawTooltip(juce::Graphics&, const juce::String& text, int width, int height) override;
  void fillTextEditorBackground(juce::Graphics&, int, int, juce::TextEditor&) override;
  void drawTextEditorOutline(juce::Graphics&, int, int, juce::TextEditor&) override {}
};

}  // namespace vsx7::ui
