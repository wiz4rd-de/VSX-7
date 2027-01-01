#include "editor.h"

#include "processor.h"
#include "system_scale.h"

namespace vsx7::plugin {

juce::Point<int> Vsx7Editor::sizeForZoom(int zoom) {
  if (zoom >= 50 && zoom <= 200) return {kBaseWidth * zoom / 100, kBaseHeight * zoom / 100};
  // Fit: 100 % if it fits the screen, else the largest 10 % step that fits.
  juce::Rectangle<float> area(0.f, 0.f, float(kBaseWidth), float(kBaseHeight) + 64.f);
  if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = d->userBounds;
  const float availW = area.getWidth();
  const float availH = area.getHeight() - 40.f;  // window title bar
  for (int z = 100; z >= 50; z -= 10) {
    const int w = kBaseWidth * z / 100, h = kBaseHeight * z / 100;
    if (float(w) <= availW && float(h) <= availH) return {w, h};
  }
  return {kMinWidth, kMinHeight};
}

Vsx7Editor::Vsx7Editor(Vsx7Processor& p)
    : juce::AudioProcessorEditor(p),
      processor_(p),
      root_({[this](const std::string& json) { sendEvents(processor_.handleUiCommand(json)); },
             [this](const juce::File& f) { processor_.importFile(f); }}) {
  setOpaque(true);
  addAndMakeVisible(root_);
  setResizable(true, false);
  setResizeLimits(kMinWidth, kMinHeight, kMaxWidth, kMaxHeight);
  if (auto* c = getConstrainer()) c->setFixedAspectRatio(double(kBaseWidth) / double(kBaseHeight));
  const auto size = sizeForZoom(processor_.zoomSetting());
  setSize(size.x, size.y);

  processor_.editorOpened(this);
  root_.context().send("snapshot");  // R-S5
  root_.context().send("uiReady");   // F-1: starts the splash once per instance
}

Vsx7Editor::~Vsx7Editor() {
  root_.context().releaseKeys();
  processor_.editorClosed(this);
}

void Vsx7Editor::paint(juce::Graphics& g) { g.fillAll(ui::colour::kBody); }

void Vsx7Editor::resized() {
  // Uniform scale, 50..200 %, centred.
  const float scale = juce::jlimit(0.5f, 2.f, juce::jmin(float(getWidth()) / float(kBaseWidth), float(getHeight()) / float(kBaseHeight)));
  root_.context().scale = scale;
  root_.setTransform(juce::AffineTransform::scale(scale).translated((float(getWidth()) - scale * float(kBaseWidth)) / 2.f,
                                                                    (float(getHeight()) - scale * float(kBaseHeight)) / 2.f));
}

void Vsx7Editor::parentHierarchyChanged() {
  // The editor has reached the host's window. The standalone scales all of its windows instead.
  if (processor_.wrapperType != juce::AudioProcessor::wrapperType_Standalone) shell::scalePluginWindow(*this);
}

void Vsx7Editor::sendEvents(const std::string& jsonArray) {
  if (!jsonArray.empty()) root_.apply(jsonArray);
}

void Vsx7Editor::focusPanel() {
  if (root_.isShowing()) root_.grabKeyboardFocus();
}

void Vsx7Editor::zoomSettingChanged(int zoom) {
  if (zoom < 50 || zoom > 200) return;
  const auto size = sizeForZoom(zoom);
  setSize(size.x, size.y);
}

}  // namespace vsx7::plugin
