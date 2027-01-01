#include "system_scale.h"

#include <utility>
#include <vector>

namespace vsx7::shell {

std::optional<double> scaleFromXResources(const juce::String& resources) {
  for (const auto& line : juce::StringArray::fromLines(resources)) {
    if (line.upToFirstOccurrenceOf(":", false, false).trim() != "Xft.dpi") continue;
    const double scale = line.fromFirstOccurrenceOf(":", false, false).trim().getDoubleValue() / 96.0;
    if (scale >= 0.5 && scale <= 5.0) return scale;
    return std::nullopt;
  }
  return std::nullopt;
}

#if JUCE_LINUX || JUCE_BSD

std::optional<double> systemScale() {
  // libX11 is loaded at run time; JUCE does the same and keeps it loaded. Xlib keeps the resources as they were when the
  // connection was opened, so every call opens its own.
  using OpenDisplay = void* (*)(const char*);
  using ResourceManagerString = char* (*)(void*);
  using CloseDisplay = int (*)(void*);
  juce::DynamicLibrary x11("libX11.so.6");
  const auto open = reinterpret_cast<OpenDisplay>(x11.getFunction("XOpenDisplay"));
  const auto resources = reinterpret_cast<ResourceManagerString>(x11.getFunction("XResourceManagerString"));
  const auto close = reinterpret_cast<CloseDisplay>(x11.getFunction("XCloseDisplay"));
  if (open == nullptr || resources == nullptr || close == nullptr) return std::nullopt;

  void* display = open(nullptr);
  if (display == nullptr) return std::nullopt;
  const char* text = resources(display);
  const auto scale = text != nullptr ? scaleFromXResources(juce::String::fromUTF8(text)) : std::nullopt;
  close(display);
  return scale;
}

#else

std::optional<double> systemScale() { return std::nullopt; }

#endif

DesktopScaler::DesktopScaler() {
  update();
#if JUCE_LINUX || JUCE_BSD
  startTimer(2000);
#endif
}

DesktopScaler::~DesktopScaler() { stopTimer(); }

void DesktopScaler::update() {
  auto& desktop = juce::Desktop::getInstance();
  const auto* display = desktop.getDisplays().getPrimaryDisplay();
  if (display == nullptr) return;

  // JUCE multiplies the global factor with the scale it has found itself.
  const double found = display->scale / double(desktop.getGlobalScaleFactor());
  const auto wanted = systemScale();
  const auto factor = float(wanted.has_value() ? *wanted / found : 1.0);
  if (std::abs(factor - desktop.getGlobalScaleFactor()) < 0.001f) return;

  std::vector<std::pair<juce::Component::SafePointer<juce::Component>, juce::Point<int>>> windows;
  for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i) {
    auto& window = juce::ComponentPeer::getPeer(i)->getComponent();
    windows.emplace_back(&window, juce::Point<int>(window.getWidth(), window.getHeight()));
  }
  desktop.setGlobalScaleFactor(factor);
  for (auto& [window, size] : windows) {
    if (window == nullptr) continue;
    window->setSize(size.x, size.y);
    if (auto* peer = window->getPeer()) peer->updateBounds();
  }
}

void scalePluginWindow(juce::Component& editor) {
  auto* peer = editor.getPeer();
  if (peer == nullptr || peer->getCustomPlatformScaleFactor().has_value()) return;
  if (const auto scale = systemScale()) {
    peer->setCustomPlatformScaleFactor(scale);
    peer->updateBounds();
  }
}

}  // namespace vsx7::shell
