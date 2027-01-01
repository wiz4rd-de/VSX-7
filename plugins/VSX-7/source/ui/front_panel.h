// The front panel (SPEC §5.2, y 0..260).
#pragma once

#include "controls.h"

namespace vsx7::ui {

class FrontPanel final : public juce::Component {
 public:
  explicit FrontPanel(Context&);
  void paint(juce::Graphics&) override;

 private:
  template <typename T, typename... Args>
  T& make(float x, float y, float w, float h, Args&&... args) {
    auto c = std::make_unique<T>(ctx_, std::forward<Args>(args)...);
    c->setArea(x, y, w, h);
    addAndMakeVisible(*c);
    auto& ref = *c;
    parts_.push_back(std::move(c));
    return ref;
  }

  Context& ctx_;
  std::vector<std::unique_ptr<juce::Component>> parts_;
};

}  // namespace vsx7::ui
