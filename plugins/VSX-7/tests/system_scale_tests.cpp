// The windows follow the display scale of the desktop (SPEC §5.1, D-PL23).
#include <catch2/catch_all.hpp>

#include <string>

#include "editor.h"
#include "processor.h"
#include "system_scale.h"

using vsx7::plugin::Vsx7Editor;
using vsx7::plugin::Vsx7Processor;
namespace shell = vsx7::shell;

TEST_CASE("D-PL23 display scale from the X resources", "[scale]") {
  CHECK(shell::scaleFromXResources("Xft.dpi:\t96\n") == 1.0);
  CHECK(shell::scaleFromXResources("Xcursor.size:\t24\nXft.dpi:\t168\nXft.hinting:\t1\n") == 1.75);
  CHECK(shell::scaleFromXResources("Xft.dpi: 120") == 1.25);
  CHECK_FALSE(shell::scaleFromXResources(""));
  CHECK_FALSE(shell::scaleFromXResources("Xft.antialias: 1\n*Xft.dpix: 192\n"));
  CHECK_FALSE(shell::scaleFromXResources("Xft.dpi: none"));
  CHECK_FALSE(shell::scaleFromXResources("Xft.dpi: 9600"));
}

#if JUCE_LINUX

namespace {

// A connection to the X server. Sets the X resources of the screen, as a desktop does, and puts the old ones back at the end.
class XResources {
 public:
  XResources() {
    REQUIRE(display_ != nullptr);
    if (const char* text = function<char* (*)(void*)>("XResourceManagerString")(display_)) before_ = text;
  }
  ~XResources() {
    set(before_);
    function<int (*)(void*)>("XCloseDisplay")(display_);
  }
  void set(const std::string& text) {
    constexpr unsigned long kResourceManager = 23, kString = 31;  // predefined atoms of the X protocol
    function<int (*)(void*, unsigned long, unsigned long, unsigned long, int, int, const unsigned char*, int)>(
        "XChangeProperty")(display_, root_, kResourceManager, kString, 8, 0,
                           reinterpret_cast<const unsigned char*>(text.data()), int(text.size()));
    function<int (*)(void*, int)>("XSync")(display_, 0);
  }

  // What the X server says about the window, in physical pixels.
  juce::Point<int> physicalSize(const juce::Component& window) {
    juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    unsigned long root = 0;
    int x = 0, y = 0;
    unsigned int width = 0, height = 0, border = 0, depth = 0;
    const auto id = reinterpret_cast<unsigned long>(window.getWindowHandle());
    function<int (*)(void*, unsigned long, unsigned long*, int*, int*, unsigned int*, unsigned int*, unsigned int*,
                     unsigned int*)>("XGetGeometry")(display_, id, &root, &x, &y, &width, &height, &border, &depth);
    return {int(width), int(height)};
  }

 private:
  template <typename F>
  F function(const char* name) {
    return reinterpret_cast<F>(x11_.getFunction(name));
  }
  // Never unloaded: Xlib's own tables would count as leaks if JUCE unloaded it before the leak check.
  static inline auto& x11_ = *new juce::DynamicLibrary("libX11.so.6");
  void* display_ = function<void* (*)(const char*)>("XOpenDisplay")(nullptr);
  unsigned long root_ = function<unsigned long (*)(void*)>("XDefaultRootWindow")(display_);
  std::string before_;
};

}  // namespace

TEST_CASE("D-PL23 the standalone's windows follow the scale while they are open", "[scale]") {
  XResources resources;
  resources.set("Xft.dpi:\t144\n");
  {
    shell::DesktopScaler scaler;
    juce::Component window;
    window.setSize(400, 300);
    window.addToDesktop(0);
    window.setVisible(true);
    CHECK(resources.physicalSize(window) == juce::Point<int>(600, 450));

    resources.set("Xft.dpi:\t120\n");
    scaler.update();
    CHECK(window.getWidth() == 400);
    CHECK(window.getHeight() == 300);
    CHECK(resources.physicalSize(window) == juce::Point<int>(500, 375));
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);  // the X server's answers change nothing
    CHECK(window.getWidth() == 400);
    CHECK(resources.physicalSize(window) == juce::Point<int>(500, 375));

    resources.set("");  // the desktop no longer says: JUCE's own scale
    scaler.update();
    CHECK(juce::Desktop::getInstance().getGlobalScaleFactor() == 1.f);
  }
  juce::Desktop::getInstance().setGlobalScaleFactor(1.f);
}

TEST_CASE("D-PL23 the plugin window takes the desktop's scale unless the host sets one", "[scale]") {
  XResources resources;
  resources.set("Xft.dpi:\t168\n");
  Vsx7Processor processor;
  processor.prepareToPlay(48000.0, 512);
  std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorAndMakeActive());
  REQUIRE(editor != nullptr);
  editor->setSize(640, 500);

  // The format wrappers put the editor into a component of their own, which is the host's child window.
  struct Wrapper : juce::Component {
    std::optional<double> hostScale;
    void parentHierarchyChanged() override {
      if (auto* peer = getPeer()) peer->setCustomPlatformScaleFactor(hostScale);
    }
  } wrapper;
  wrapper.setSize(640, 500);
  wrapper.addAndMakeVisible(*editor);

  SECTION("no scale from the host") {
    wrapper.addToDesktop(0);
    CHECK(wrapper.getPeer()->getPlatformScaleFactor() == 1.75);
    CHECK(resources.physicalSize(wrapper) == juce::Point<int>(1120, 875));
  }
  SECTION("the host's scale wins") {
    wrapper.hostScale = 1.25;
    wrapper.addToDesktop(0);
    CHECK(wrapper.getPeer()->getPlatformScaleFactor() == 1.25);
  }
  SECTION("so does one that the host sets later") {
    wrapper.addToDesktop(0);
    wrapper.getPeer()->setCustomPlatformScaleFactor(2.0);
    CHECK(wrapper.getPeer()->getPlatformScaleFactor() == 2.0);
  }
  CHECK(editor->getWidth() == 640);
  processor.editorBeingDeleted(editor.get());
}

#endif
