// The display scale of the desktop on Linux (SPEC §5.1, D-PL23). JUCE runs on X11, under Wayland through
// Xwayland, and takes the scale from an integer setting there, so 125 % or 175 % is lost. The exact
// value is the X resource Xft.dpi (96 = 100 %). Elsewhere JUCE knows the scale and nothing here acts.
//
// It works on windows, not on what they show: the interface draws in logical pixels as before.
// Message thread only.
#pragma once

#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace vsx7::shell {

// Xft.dpi / 96 from the text of the X resources; nothing if it is missing or not within 50..500 %.
std::optional<double> scaleFromXResources(const juce::String& resources);

// The scale the desktop asks for now; nothing if it does not say or JUCE knows better.
std::optional<double> systemScale();

// Standalone: every window of the process follows the scale, now and when it changes. The windows keep
// their size in logical pixels.
class DesktopScaler final : private juce::Timer {
 public:
  DesktopScaler();
  ~DesktopScaler() override;

  void update();

 private:
  void timerCallback() override { update(); }

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DesktopScaler)
};

// Plugin: gives the window that holds the editor the scale of the desktop, unless the host has set one.
// A scale that the host sets later replaces it.
void scalePluginWindow(juce::Component& editor);

}  // namespace vsx7::shell
