// The programmer (SPEC §5.5, §5.6, y 270..1000).
#pragma once

#include "controls.h"

namespace vsx7::ui {

// A bordered group of controls. Child positions are relative to the inside of the border.
class Block : public Widget {
 public:
  Block(Context&, const juce::String& id, const juce::String& title, const juce::String& heading, Area);
  bool tabStop() const override { return false; }  // takes the focus only through a shortcut or a click
  void paint(juce::Graphics&) override;
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

 protected:
  template <typename T, typename... Args>
  T& make(float x, float y, float w, float h, Args&&... args) {
    auto c = std::make_unique<T>(ctx_, std::forward<Args>(args)...);
    c->setArea(x + 1.f, y + 1.f, w, h);
    addAndMakeVisible(*c);
    auto& ref = *c;
    parts_.push_back(std::move(c));
    return ref;
  }
  void label(float x, float y, const juce::String& text) { labels_.push_back({{x + 1.f, y + 1.f}, text}); }

  float headingY_ = 18.f;

 private:
  struct Label {
    juce::Point<float> at;  // left edge, top of a 10 px line
    juce::String text;
  };
  juce::String heading_;
  std::vector<Label> labels_;
  std::vector<std::unique_ptr<juce::Component>> parts_;
};

class Programmer final : public juce::Component {
 public:
  explicit Programmer(Context&);
  ~Programmer() override;

  void paint(juce::Graphics&) override;
  void refreshOrder();                  // Operator order setting
  void tickMeters(double milliseconds);
  Block& operatorPanel(int op);
  Block& voice();

 private:
  class OperatorPanel;
  Context& ctx_;
  std::vector<std::unique_ptr<Block>> top_;
  std::vector<std::unique_ptr<OperatorPanel>> ops_;  // OP1..OP6
  std::unique_ptr<Block> strip_;
  int order_ = -1;
};

}  // namespace vsx7::ui
