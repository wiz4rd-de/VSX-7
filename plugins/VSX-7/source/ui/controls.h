// The controls of the desktop editor (R-U1, R-U5) and what they share.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "keyboard.h"
#include "model.h"
#include "physical_keys.h"
#include "theme.h"

namespace vsx7::ui {

class Widget;

// The screens a control can open; implemented by Root.
class Screens {
 public:
  struct Item {
    juce::String text;
    std::function<void()> action;
    bool enabled = true;
    bool separatorBefore = false;
    bool checked = false;
    juce::String id;
  };
  virtual ~Screens() = default;
  virtual void openBankManager() = 0;
  virtual void openSettings() = 0;
  virtual void openMenu(const juce::String& name, std::vector<Item> items, juce::Point<float> at, juce::Component* owner) = 0;
  virtual bool closeTop() = 0;  // false: nothing was open
  virtual void focusOperator(int op) = 0;
  virtual void focusVoice() = 0;
  virtual juce::Component& canvas() = 0;
};

// Model, commands and keyboard, shared by every control.
class Context {
 public:
  // `post` takes one command of docs/PROTOCOL.md.
  Context(Screens& screens, std::function<void(const std::string&)> post);

  Model model;
  Screens& screens;
  ComputerKeyboard keyboard;
  float scale = 1.f;                 // screen px per canvas px
  std::vector<int> opClipboard;      // R-U2, per editor
  bool focusVisible = false;         // the focus last moved by key: show the ring (R-U5)
  std::function<bool(int)> isKeyDown = [](int code) { return juce::KeyPress::isKeyCurrentlyDown(code); };

  // ---- commands. `final` = false: continuous change, at most one message per frame (R-U1) ----
  void setParam(int index, int value, bool final = true);
  void setFunc(int number, int value, bool final = true);
  void setGlobal(Global g, int value, bool final = true);
  void setSetting(SettingId s, int value);
  void setBend(int value);
  void setMod(int value);
  void setDataEntry(double pos);
  void button(int id, bool down);
  // A command without continuous form: {"t":type,<fields>}.
  void send(const std::string& type, const std::string& fields = {});
  void flush();

  void apply(const std::string& jsonEvents);
  void tick(juce::uint32 nowMs);
  void refresh();  // repaints the controls whose content changed

  // ---- keys ----
  bool keyPressed(const juce::KeyPress&, juce::Component* target);  // computer keyboard, before the control
  bool shortcut(const juce::KeyPress&);                             // R-U4, after the control
  void keysChanged();                                               // some key went up
  void releaseKeys();
  void readKeyboardLayout() { keys_.refresh(); }
  bool repeated() const { return repeated_; }  // the key press being handled is an auto-repeat

  void add(Widget* w) { widgets_.push_back(w); }
  void remove(Widget* w) { widgets_.erase(std::remove(widgets_.begin(), widgets_.end(), w), widgets_.end()); }

 private:
  char usKey(const juce::KeyPress&) const;
  // A change that goes out with the next flush; `local` shows it in the model at once.
  struct Queued {
    std::string key, json;
    std::function<void()> local;
  };
  void queue(const std::string& key, const std::string& json, std::function<void()> local);

  struct Pressed {
    int code;
    char us;
  };
  std::function<void(const std::string&)> post_;
  std::vector<Queued> queued_;
  std::vector<Widget*> widgets_;
  std::vector<Pressed> pressed_;
  PhysicalKeys keys_;
  bool repeated_ = false;
};

// Base of every control: repaints when its content changes, gives the computer keyboard the first
// look at a key, and takes part in the Tab order when it is a tab stop.
class Widget : public juce::Component, public juce::SettableTooltipClient {
 public:
  Widget(Context& c, const juce::String& id, const juce::String& title);
  ~Widget() override;

  // Everything the picture depends on; a change repaints.
  virtual std::string content() const { return {}; }
  virtual void contentChanged() {}
  virtual bool tabStop() const { return getWantsKeyboardFocus() && isEnabled(); }
  void update();

  bool keyPressed(const juce::KeyPress&) final;
  bool keyStateChanged(bool) override;
  virtual bool handleKey(const juce::KeyPress&) { return false; }

  void setArea(float x, float y, float w, float h);
  Area area() const { return getLocalBounds().toFloat(); }

 protected:
  Context& ctx_;
  Model& model() const { return ctx_.model; }

 private:
  std::string last_;
  bool first_ = true;
};

// Something that is pressed: buttons, switches, menu entries. Enter and Space press it.
class Push : public Widget {
 public:
  using Widget::Widget;
  std::function<void()> onPress;
  juce::AccessibilityRole role = juce::AccessibilityRole::button;
  std::function<bool()> isOn;  // for switches, radio buttons and the like

  void mouseUp(const juce::MouseEvent&) override;
  bool handleKey(const juce::KeyPress&) override;
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
  void press();
  std::string content() const override { return isOn && isOn() ? "1" : "0"; }
};

// An outlined text button; filled while on (or always, when `primary`).
class TextButton : public Push {
 public:
  TextButton(Context&, const juce::String& id, const juce::String& text, std::function<void()> action);
  static float widthFor(const juce::String& text) { return std::ceil(textWidth(semiBold(13.f, 0.04f), text)) + 22.f; }
  std::function<juce::String()> label;  // instead of a fixed text
  bool primary = false;
  bool arrow = false;  // opens a menu
  juce::Font textFont = semiBold(13.f, 0.04f);

  std::string content() const override;
  void paint(juce::Graphics&) override;

 private:
  juce::String text() const { return label ? label() : text_; }
  juce::String text_;
};

// A programmer value (R-U1): always visible; double-click or type to enter a number, wheel +-1 (Shift
// +-10), drag 1 step per 4 px (Ctrl/Cmd 16 px), arrow keys.
class ParamControl : public Widget {
 public:
  enum class Kind { Number, Toggle, Cycle };
  struct Binding {
    juce::String id, name, range;
    int min = 0, max = 99, offset = 0;  // the number typed is value + offset
    std::function<int()> value;
    std::function<juce::String()> text;  // display string of the core
    std::function<void(int, bool)> change;
  };
  ParamControl(Context&, Binding, Kind = Kind::Number, float fontSize = 13.f);
  ~ParamControl() override;

  static Binding voice(Context&, int index);
  static Binding function(Context&, int number);
  static Binding global(Context&, Global, const juce::String& name);

  const Binding& binding() const { return b_; }
  juce::TextEditor* entry() { return entry_ != nullptr && entry_->isVisible() ? entry_.get() : nullptr; }

  std::string content() const override;
  void paint(juce::Graphics&) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent&) override;
  void mouseDrag(const juce::MouseEvent&) override;
  void mouseUp(const juce::MouseEvent&) override;
  void mouseDoubleClick(const juce::MouseEvent&) override;
  void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
  bool handleKey(const juce::KeyPress&) override;
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
  void set(int value, bool final);

 private:
  juce::String shown() const;
  void startEntry(const juce::String& initial, bool selectAll);
  void endEntry(bool commit, bool refocus);
  void step(int delta, bool final) { set(b_.value() + delta, final); }
  void advance();  // toggle or next choice

  Binding b_;
  Kind kind_;
  float fontSize_;
  std::unique_ptr<juce::TextEditor> entry_;
  bool dragging_ = false, dragged_ = false, fine_ = false;
  float startY_ = 0;
  int startValue_ = 0;
  int beforeClick_ = 0;
  float wheelRest_ = 0;
};

// Parses typed entry; false for anything that is not a number.
bool parseEntry(const juce::String& text, int min, int max, int offset, int& value);

}  // namespace vsx7::ui
