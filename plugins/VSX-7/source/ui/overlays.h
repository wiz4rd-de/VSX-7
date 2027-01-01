// What opens above the panel: menus, bank manager (§5.7), settings (§5.8) and the bank-file choice (F-12.1).
#pragma once

#include "controls.h"

namespace vsx7::ui {

// Covers the canvas; the content is a box on it. A click outside the box closes the layer.
class Layer : public Widget {
 public:
  Layer(Context&, const juce::String& id, const juce::String& title, Area box, bool scrim);
  bool tabStop() const override { return false; }
  void paint(juce::Graphics&) override;
  void mouseDown(const juce::MouseEvent&) override;
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
  virtual bool closesOnOutsideClick() const { return true; }
  virtual void aboutToClose() {}
  virtual juce::Component* firstFocus() { return first_; }

  juce::Component::SafePointer<juce::Component> previousFocus;

 protected:
  template <typename T, typename... Args>
  T& make(float x, float y, float w, float h, Args&&... args) {  // relative to the box
    auto c = std::make_unique<T>(ctx_, std::forward<Args>(args)...);
    c->setArea(box_.getX() + x, box_.getY() + y, w, h);
    addAndMakeVisible(*c);
    auto& ref = *c;
    parts_.push_back(std::move(c));
    return ref;
  }
  virtual void paintBox(juce::Graphics&) {}  // origin at the box

  Area box_;
  juce::Component* first_ = nullptr;
  std::vector<std::unique_ptr<juce::Component>> parts_;

 private:
  const bool scrim_;
};

class Menu final : public Layer {
 public:
  Menu(Context&, const juce::String& name, std::vector<Screens::Item>, juce::Point<float> at);
  bool handleMove(int direction);  // arrow keys

 private:
  void paintBox(juce::Graphics&) override;
  std::vector<float> separators_;
};

class BankManager final : public Layer {
 public:
  explicit BankManager(Context&);
  std::string content() const override;
  void contentChanged() override;
  void aboutToClose() override;

  // Dragging a voice row (§5.7).
  struct Target {
    int bank = -1, slot = 0;
    bool editBuffer = false;
    bool operator==(const Target& o) const { return bank == o.bank && slot == o.slot && editBuffer == o.editBuffer; }
  };
  void dragRow(int bank, int slot, juce::Point<float> at);
  void dropRow(int bank, int slot);
  const Target& target() const { return target_; }

 private:
  enum class Confirm { None, New, Eject };
  void paintBox(juce::Graphics&) override;
  void paintOverChildren(juce::Graphics&) override;
  void replaceCartridge(Confirm);
  void showConfirm(Confirm);
  Area rowArea(int bank, int slot) const;
  Area editArea() const;
  juce::String status() const;

  Confirm confirm_ = Confirm::None;
  Target target_;
  juce::Point<float> dragAt_;
  juce::String dragName_;
  std::vector<juce::Component*> rows_[2];
  juce::Component* emptyLoad_ = nullptr;
  juce::Component *replace_ = nullptr, *cancel_ = nullptr;
  std::vector<Push*> needCartridge_, needMidi_;
};

class SettingsScreen final : public Layer {
 public:
  explicit SettingsScreen(Context&);
  std::string content() const override { return model().saveError.toStdString() + (model().env.standalone ? "s" : "p"); }
  void contentChanged() override;

 private:
  void paintBox(juce::Graphics&) override;
  juce::Component* devices_ = nullptr;
};

class ImportChoice final : public Layer {
 public:
  explicit ImportChoice(Context&);
  bool closesOnOutsideClick() const override { return false; }
  void aboutToClose() override;

 private:
  void paintBox(juce::Graphics&) override;
  void choose(const char* target);
  juce::String name_;
};

}  // namespace vsx7::ui
