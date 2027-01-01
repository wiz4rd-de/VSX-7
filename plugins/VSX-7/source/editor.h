// VSX-7 editor (SPEC §5.1): the 1280 x 1000 canvas of source/ui, scaled to the window. It talks to the
// processor in the JSON messages of docs/PROTOCOL.md, like the web page does.
#pragma once

#include <memory>
#include <string>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/root.h"

namespace vsx7::plugin {

class Vsx7Processor;

class Vsx7Editor final : public juce::AudioProcessorEditor {
 public:
  static constexpr int kBaseWidth = ui::Root::kWidth;  // §5.1 canvas
  static constexpr int kBaseHeight = ui::Root::kHeight;
  static constexpr int kMinWidth = 640, kMinHeight = 500;
  static constexpr int kMaxWidth = 2560, kMaxHeight = 2000;

  explicit Vsx7Editor(Vsx7Processor& processor);
  ~Vsx7Editor() override;

  void paint(juce::Graphics&) override;
  void resized() override;
  void parentHierarchyChanged() override;

  // Message thread: a JSON array of UI events.
  void sendEvents(const std::string& jsonArray);
  // The zoom setting changed (50..200 %): the window takes zoom × 1280 × 1000.
  void zoomSettingChanged(int zoomPercent);

  // §5.1: zoom size, or on first open 100 % if that fits the screen, else the
  // largest 10 % step that fits.
  static juce::Point<int> sizeForZoom(int zoomPercent);

  // Gives the panel keyboard focus (standalone window opening).
  void focusPanel();
  ui::Root& root() { return root_; }

 private:
  Vsx7Processor& processor_;
  ui::Root root_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Vsx7Editor)
};

}  // namespace vsx7::plugin
