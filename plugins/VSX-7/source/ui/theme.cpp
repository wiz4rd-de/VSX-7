#include "theme.h"

#include <cmath>

#include "Vsx7Fonts.h"

namespace vsx7::ui {

namespace {

struct Typefaces {
  juce::Typeface::Ptr medium = load(vsx7_fonts::BarlowCondensedMedium_ttf, vsx7_fonts::BarlowCondensedMedium_ttfSize);
  juce::Typeface::Ptr semiBold = load(vsx7_fonts::BarlowCondensedSemiBold_ttf, vsx7_fonts::BarlowCondensedSemiBold_ttfSize);
  juce::Typeface::Ptr wordmark = load(vsx7_fonts::OswaldMedium_ttf, vsx7_fonts::OswaldMedium_ttfSize);

  static juce::Typeface::Ptr load(const char* data, int size) {
    return juce::Typeface::createSystemTypefaceFor(data, size_t(size));
  }
};

constexpr juce::juce_wchar kArrow = 0x2192;
constexpr float kArrowWidth = 0.9f;  // em

}  // namespace

juce::Font font(Face face, float size, float spacing) {
  static const juce::SharedResourcePointer<Typefaces> faces;
  const auto& f = face == Face::Medium ? faces->medium : (face == Face::SemiBold ? faces->semiBold : faces->wordmark);
  juce::Font out(juce::FontOptions(f).withPointHeight(size).withFeatureEnabled("tnum"));
  // JUCE measures kerning in font heights (ascent + descent), CSS in em.
  if (spacing != 0.f) out.setExtraKerningFactor(spacing * size / out.getHeight());
  return out;
}

float textWidth(const juce::Font& f, const juce::String& text) {
  if (const int a = text.indexOfChar(kArrow); a >= 0)
    return textWidth(f, text.substring(0, a)) + kArrowWidth * f.getHeightInPoints() + textWidth(f, text.substring(a + 1));
  return juce::GlyphArrangement::getStringWidth(f, text);
}

static void drawAt(juce::Graphics& g, const juce::String& text, const juce::Font& f, float x, float baseline) {
  if (const int a = text.indexOfChar(kArrow); a >= 0) {
    const float em = f.getHeightInPoints();
    drawAt(g, text.substring(0, a), f, x, baseline);
    x += textWidth(f, text.substring(0, a));
    const float y = baseline - em * 0.33f;
    g.drawArrow({x + em * 0.1f, y, x + em * (kArrowWidth - 0.1f), y}, em * 0.08f, em * 0.3f, em * 0.28f);
    drawAt(g, text.substring(a + 1), f, x + em * kArrowWidth, baseline);
    return;
  }
  juce::GlyphArrangement glyphs;
  glyphs.addLineOfText(f, text, x, baseline);
  glyphs.draw(g);
}

void drawText(juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, Area area, Just just) {
  if (text.isEmpty() || !g.clipRegionIntersects(area.getSmallestIntegerContainer())) return;
  g.setColour(c);
  float x = area.getX();
  if (just.testFlags(Just::horizontallyCentred)) x = area.getCentreX() - textWidth(f, text) * 0.5f;
  else if (just.testFlags(Just::right)) x = area.getRight() - textWidth(f, text);
  drawAt(g, text, f, x, area.getCentreY() - f.getHeight() * 0.5f + f.getAscent());
}

void drawLegend(juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, float x, float y) {
  const float h = f.getHeight();
  if (!g.clipRegionIntersects(Area(x - 120.f, y - h, 240.f, h * 1.5f).getSmallestIntegerContainer())) return;
  g.setColour(c);
  drawAt(g, text, f, x - textWidth(f, text) * 0.5f, y);
}

juce::String fitted(const juce::String& text, const juce::Font& f, float width) {
  if (textWidth(f, text) <= width) return text;
  juce::String s = text;
  while (s.isNotEmpty() && textWidth(f, s + utf8("…")) > width) s = s.dropLastCharacters(1);
  return s + utf8("…");
}

void drawMenuArrow(juce::Graphics& g, juce::Colour c, float x, float centreY) {
  juce::Path p;
  p.addTriangle(x, centreY - 2.f, x + 6.f, centreY - 2.f, x + 3.f, centreY + 2.f);
  g.setColour(c);
  g.fillPath(p);
}

Look::Look() {
  setColour(juce::TextEditor::highlightColourId, colour::kDxGreen);
  setColour(juce::TextEditor::highlightedTextColourId, colour::kBody);
  setColour(juce::CaretComponent::caretColourId, colour::kLegend);
}

juce::Rectangle<int> Look::getTooltipBounds(const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) {
  const int w = int(std::ceil(textWidth(medium(13.f), tip))) + 14;
  return juce::Rectangle<int>(pos.x + 10, pos.y + 18, w, 22).constrainedWithin(parent);
}

void Look::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) {
  const Area area(0.f, 0.f, float(width), float(height));
  g.fillAll(colour::kBody);
  g.setColour(colour::kLegend);
  g.drawRect(area, 1.f);
  drawText(g, text, medium(13.f), colour::kLegend, area);
}

void Look::fillTextEditorBackground(juce::Graphics& g, int, int, juce::TextEditor& e) {
  g.fillAll(e.findColour(juce::TextEditor::backgroundColourId));
}

}  // namespace vsx7::ui
