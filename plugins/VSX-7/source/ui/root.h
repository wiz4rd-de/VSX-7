// The 1280 x 1000 canvas of the desktop editor: panel, programmer and the layers above them.
#pragma once

#include "front_panel.h"
#include "overlays.h"
#include "programmer.h"

namespace vsx7::ui {

class Root final : public juce::Component,
                   public juce::FileDragAndDropTarget,
                   private Screens,
                   private juce::FocusChangeListener,
                   private juce::Timer {
 public:
  static constexpr int kWidth = 1280, kHeight = 1000;

  struct Shell {
    std::function<void(const std::string&)> command;  // one command of docs/PROTOCOL.md
    std::function<void(const juce::File&)> importFile;
  };
  explicit Root(Shell);
  ~Root() override;

  Context& context() { return ctx_; }
  void apply(const std::string& jsonEvents);
  void tick(juce::uint32 nowMs);  // the timer's work; tests call it with their own clock
  Layer* top() { return layers_.empty() ? nullptr : layers_.back().get(); }
  std::vector<juce::Component*> tabStops();  // of the top layer or the panel, in Tab order

  void paint(juce::Graphics&) override;
  void mouseDown(const juce::MouseEvent&) override;
  bool keyPressed(const juce::KeyPress&) override;
  bool keyStateChanged(bool) override;
  std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override;
  bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
  void filesDropped(const juce::StringArray& files, int, int) override;

 private:
  class FocusRing;

  void openBankManager() override;
  void openSettings() override;
  void openMenu(const juce::String& name, std::vector<Item>, juce::Point<float> at, juce::Component* owner) override;
  bool closeTop() override;
  void focusOperator(int op) override;
  void focusVoice() override;
  juce::Component& canvas() override { return *this; }

  void open(std::unique_ptr<Layer>);
  void closeAll();
  void globalFocusChanged(juce::Component*) override;
  void timerCallback() override;
  void updateFocusRing();

  Shell shell_;
  Look look_;
  Context ctx_;
  FrontPanel panel_;
  Programmer programmer_;
  std::vector<std::unique_ptr<Layer>> layers_;
  std::vector<std::unique_ptr<Layer>> closed_;  // deleted by the next tick, not from inside their own callbacks
  std::unique_ptr<FocusRing> ring_;
  juce::TooltipWindow tooltips_{this};
  juce::uint32 lastTick_ = 0;
  bool focused_ = false;
};

}  // namespace vsx7::ui
