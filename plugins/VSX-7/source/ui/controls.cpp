#include "controls.h"

#include <algorithm>
#include <cmath>

namespace vsx7::ui {

namespace {

using juce::KeyPress;

std::string num(const char* name, int v) { return "\"" + std::string(name) + "\":" + std::to_string(v); }

bool isTextField(const juce::Component* c) { return dynamic_cast<const juce::TextEditor*>(c) != nullptr; }

juce::String noteName(int midi) {
  static constexpr const char* kNames[] = {"C ", "C#", "D ", "D#", "E ", "F ", "F#", "G ", "G#", "A ", "A#", "B "};
  return juce::String(kNames[midi % 12]) + juce::String(midi / 12 - 2);
}

juce::String dash(const juce::String& a, const juce::String& b) { return a + utf8(" – ") + b; }

// Range descriptions of the tooltips (R-U1).
juce::String voiceRange(int i) {
  using namespace params;
  if (i < 126) {
    switch (offsetOfIndex(i)) {
      case kOpBreakPoint: return dash(noteName(21), noteName(120));
      case kOpLeftCurve:
      case kOpRightCurve: return "-LIN, -EXP, +EXP, +LIN";
      case kOpMode: return "RATIO, FIXED";
      case kOpDetune: return dash("-7", "+7");
      default: break;
    }
  }
  switch (i) {
    case kAlgorithm: return dash("1", "32");
    case kOscKeySync:
    case kLfoKeySync: return "OFF, ON";
    case kTranspose: return dash(noteName(36), noteName(84));
    default: return dash("0", juce::String(voiceMax(i)));
  }
}

juce::String functionRange(int n) {
  switch (n) {
    case params::kFnMono: return "POLY, MONO";
    case params::kFnPortaMode: return "RETAIN/FOLLOW (poly), FINGERED/FULL TIME (mono)";
    case params::kFnGlissando: return "OFF, ON";
    default: return dash("0", juce::String(params::functionMax(n)));
  }
}

const char* functionName(int n) {
  static constexpr const char* kNames[] = {"Poly/Mono",   "Pitch Bend Range", "Pitch Bend Step", "Portamento Mode",
                                           "Glissando",   "Portamento Time",  "Wheel Range",     "Wheel Assign",
                                           "Foot Range",  "Foot Assign",      "Breath Range",    "Breath Assign",
                                           "Aftertouch Range", "Aftertouch Assign"};
  return kNames[n - params::kFnFirst];
}

class SwitchHandler final : public juce::AccessibilityHandler {
 public:
  SwitchHandler(Push& p)
      : juce::AccessibilityHandler(p, p.role,
                                   juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press,
                                                                          [&p] { p.press(); })),
        push_(p) {}
  juce::AccessibleState getCurrentState() const override {
    auto s = juce::AccessibilityHandler::getCurrentState();
    if (!push_.isOn) return s;
    s = s.withCheckable();
    return push_.isOn() ? s.withChecked() : s;
  }

 private:
  Push& push_;
};

class ParamValue final : public juce::AccessibilityValueInterface {
 public:
  explicit ParamValue(ParamControl& c) : c_(c) {}
  bool isReadOnly() const override { return false; }
  double getCurrentValue() const override { return c_.binding().value() + c_.binding().offset; }
  void setValue(double v) override { c_.set(juce::roundToInt(v) - c_.binding().offset, true); }
  juce::String getCurrentValueAsString() const override { return c_.binding().text().trim(); }
  void setValueAsString(const juce::String& s) override { setValue(s.getDoubleValue()); }
  AccessibleValueRange getRange() const override {
    const auto& b = c_.binding();
    return AccessibleValueRange({double(b.min + b.offset), double(b.max + b.offset)}, 1.0);
  }

 private:
  ParamControl& c_;
};

}  // namespace

// ==== Context =====================================================================

Context::Context(Screens& s, std::function<void(const std::string&)> post)
    : screens(s),
      keyboard({[this](int note, int vel) { send("noteOn", num("note", note) + "," + num("vel", vel)); },
                [this](int note) { send("noteOff", num("note", note)); },
                [this](int cc, int v) {
                  if (cc == 1) model.mod = v;
                  send("cc", num("cc", cc) + "," + num("v", v));
                },
                [this](int v) {
                  model.bend = v;
                  send("bend", num("v", v));
                },
                [this](bool on) { setSetting(SettingId::KeyboardPlay, on ? 1 : 0); }}),
      post_(std::move(post)) {}

void Context::queue(const std::string& key, const std::string& json, std::function<void()> local) {
  local();
  for (auto& q : queued_)
    if (q.key == key) {
      q.json = json;
      q.local = std::move(local);
      return;
    }
  queued_.push_back({key, json, std::move(local)});
}

void Context::flush() {
  const auto pending = std::move(queued_);
  queued_.clear();
  for (const auto& q : pending) post_(q.json);
}

void Context::send(const std::string& type, const std::string& fields) {
  flush();  // keeps the order
  post_("{\"t\":\"" + type + "\"" + (fields.empty() ? "" : "," + fields) + "}");
}

void Context::setParam(int index, int value, bool final) {
  queue("p" + std::to_string(index), "{\"t\":\"setParam\"," + num("i", index) + "," + num("v", value) + "}",
        [this, index, value] { model.param[size_t(index)] = value; });
  if (final) flush();
  refresh();
}

void Context::setFunc(int number, int value, bool final) {
  queue("f" + std::to_string(number), "{\"t\":\"setFunc\"," + num("i", number) + "," + num("v", value) + "}",
        [this, number, value] { model.func[size_t(number)] = value; });
  if (final) flush();
  refresh();
}

void Context::setGlobal(Global g, int value, bool final) {
  const std::string id = bridge::globalId(g);
  queue("g" + id, "{\"t\":\"setGlobal\",\"id\":\"" + id + "\"," + num("v", value) + "}",
        [this, g, value] { model.global[size_t(g)] = value; });
  if (final) flush();
  refresh();
}

void Context::setSetting(SettingId s, int value) {
  model.setting[size_t(s)] = value;
  send("setSetting", "\"id\":\"" + std::string(bridge::settingId(s)) + "\"," + num("v", value));
  if (s == SettingId::KeyboardPlay) keyboard.setPlay(value == 1);
  refresh();
}

void Context::setBend(int value) {
  queue("bend", "{\"t\":\"bend\"," + num("v", value) + "}",
        [this, value] { model.bend = value; });
  refresh();
}

void Context::setMod(int value) {
  queue("mod", "{\"t\":\"cc\",\"cc\":1," + num("v", value) + "}",
        [this, value] { model.mod = value; });
  refresh();
}

void Context::setDataEntry(double pos) {
  queue("data", "{\"t\":\"dataEntry\",\"pos\":" + juce::String(pos, 6).toStdString() + "}",
        [this, pos] { model.dataEntry = pos; });
  refresh();
}

void Context::button(int id, bool down) {
  send("button", num("id", id) + ",\"down\":" + (down ? "true" : "false"));
}

void Context::apply(const std::string& jsonEvents) {
  model.apply(jsonEvents);
  for (const auto& q : queued_) q.local();  // newer than the echo of an earlier value
  if (model.keyboardPlayKnown) keyboard.setPlay(model.get(SettingId::KeyboardPlay) == 1);
  refresh();
}

void Context::tick(juce::uint32 nowMs) {
  flush();
  keysChanged();
  model.tick(nowMs);
  refresh();
}

void Context::refresh() {
  for (size_t i = 0; i < widgets_.size(); ++i) widgets_[i]->update();
}

char Context::usKey(const KeyPress& k) const {
  const int code = k.getKeyCode();
  if (code == KeyPress::spaceKey) return ' ';
  if (code == KeyPress::F9Key) return ComputerKeyboard::kF9;
  return code > 0x20 && code < 0x10000 ? keys_.usKey(code) : char(0);
}

bool Context::keyPressed(const KeyPress& k, juce::Component* target) {
  const char us = usKey(k);
  const auto held = std::find_if(pressed_.begin(), pressed_.end(), [&](const Pressed& p) { return p.code == k.getKeyCode(); });
  repeated_ = held != pressed_.end();
  if (!repeated_) pressed_.push_back({k.getKeyCode(), us});
  if (k.getKeyCode() == KeyPress::tabKey) focusVisible = true;

  // R-K2: text fields and Ctrl/Cmd/Alt combinations never play.
  if (isTextField(juce::Component::getCurrentlyFocusedComponent())) return false;
  const auto mods = k.getModifiers();
  if (us == 0 || mods.isCtrlDown() || mods.isCommandDown() || mods.isAltDown()) return false;
  const bool entry = dynamic_cast<ParamControl*>(target) != nullptr;
  return keyboard.keyDown(us, repeated_, entry);
}

void Context::keysChanged() {
  for (size_t i = 0; i < pressed_.size();) {
    if (isKeyDown(pressed_[i].code)) {
      ++i;
      continue;
    }
    const char us = pressed_[i].us;
    pressed_.erase(pressed_.begin() + std::ptrdiff_t(i));
    if (us != 0) keyboard.keyUp(us);
  }
}

void Context::releaseKeys() {
  pressed_.clear();
  keyboard.releaseAll();
  flush();
}

bool Context::shortcut(const KeyPress& k) {
  const auto mods = k.getModifiers();
  if (k.getKeyCode() == KeyPress::escapeKey && !mods.isAltDown() && !mods.isCtrlDown() && !mods.isCommandDown()) {
    return screens.closeTop();
  }
  if (!mods.isAltDown() || mods.isCtrlDown() || mods.isCommandDown()) return false;
  const char us = usKey(k);
  if (us >= '1' && us <= '6') {
    const int op = us - '0';
    if (repeated_) return true;
    if (mods.isShiftDown()) {
      setParam(params::kOpMask, model.param[params::kOpMask] ^ (1 << (6 - op)));
    } else {
      screens.focusOperator(op);
      send("selectOp", num("op", op));
    }
    return true;
  }
  if (mods.isShiftDown()) return false;
  switch (us) {
    case 'g': screens.focusVoice(); return true;
    case 'b': screens.openBankManager(); return true;
    case ',': screens.openSettings(); return true;
    default: return false;
  }
}

// ==== Widget ======================================================================

Widget::Widget(Context& c, const juce::String& id, const juce::String& title) : ctx_(c) {
  setComponentID(id);
  setTitle(title);
  setWantsKeyboardFocus(true);
  ctx_.add(this);
}

Widget::~Widget() { ctx_.remove(this); }

void Widget::setArea(float x, float y, float w, float h) {
  setBounds(juce::roundToInt(x), juce::roundToInt(y), juce::roundToInt(w), juce::roundToInt(h));
}

void Widget::update() {
  auto now = content();
  if (!first_ && now == last_) return;
  first_ = false;
  last_ = std::move(now);
  contentChanged();
  repaint();
}

bool Widget::keyPressed(const KeyPress& k) {
  // Keys bubble up to the parents; only the focused control asks the computer keyboard.
  if (hasKeyboardFocus(false)) {
    if (ctx_.keyPressed(k, this)) return true;
    return handleKey(k);
  }
  return false;
}

bool Widget::keyStateChanged(bool) {
  ctx_.keysChanged();
  return false;
}

// ==== Push ========================================================================

void Push::press() {
  if (!isEnabled() || !onPress) return;
  const auto action = onPress;  // it may delete this control
  action();
}

void Push::mouseUp(const juce::MouseEvent& e) {
  if (e.mods.isLeftButtonDown() && contains(e.position)) press();
}

bool Push::handleKey(const KeyPress& k) {
  if (k.getModifiers().isAnyModifierKeyDown()) return false;
  if (k.getKeyCode() != KeyPress::returnKey && k.getKeyCode() != KeyPress::spaceKey) return false;
  if (!ctx_.repeated()) press();
  return true;
}

std::unique_ptr<juce::AccessibilityHandler> Push::createAccessibilityHandler() {
  return std::make_unique<SwitchHandler>(*this);
}

// ==== TextButton ==================================================================

TextButton::TextButton(Context& c, const juce::String& id, const juce::String& text, std::function<void()> action)
    : Push(c, id, text), text_(text) {
  onPress = std::move(action);
}

std::string TextButton::content() const {
  return Push::content() + (isEnabled() ? "e" : "d") + text().toStdString();
}

void TextButton::paint(juce::Graphics& g) {
  const bool filled = primary || (isOn && isOn());
  const float alpha = isEnabled() ? 1.f : 0.45f;
  if (filled) {
    g.setColour(colour::kLegend.withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(area(), 2.f);
  }
  g.setColour(colour::kLegend.withMultipliedAlpha(alpha));
  g.drawRoundedRectangle(area().reduced(0.5f), 2.f, 1.f);
  const auto ink = (filled ? colour::kOverlay : colour::kLegend).withMultipliedAlpha(alpha);
  if (arrow) {
    drawText(g, text(), textFont, ink, area().withTrimmedRight(10.f));
    drawMenuArrow(g, ink, area().getRight() - 11.f, area().getCentreY());
  } else {
    drawText(g, text(), textFont, ink, area());
  }
}

// ==== ParamControl ================================================================

bool parseEntry(const juce::String& text, int min, int max, int offset, int& value) {
  auto t = text.trim();
  if (t.startsWith(utf8("−"))) t = "-" + t.substring(1);
  const auto digits = t.trimCharactersAtStart("+-");
  if (t.length() - digits.length() > 1 || !digits.containsAnyOf("0123456789") || !digits.containsOnly("0123456789.") ||
      digits.indexOfChar('.') != digits.lastIndexOfChar('.'))
    return false;
  const double n = juce::jlimit(-1.0e6, 1.0e6, t.getDoubleValue());
  value = juce::jlimit(min, max, int(std::floor(n + 0.5)) - offset);
  return true;
}

ParamControl::ParamControl(Context& c, Binding b, Kind kind, float fontSize)
    : Widget(c, b.id, b.name), b_(std::move(b)), kind_(kind), fontSize_(fontSize) {
  setTooltip(b_.name + " (" + b_.range + ")");
  setMouseCursor(kind == Kind::Number ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
}

ParamControl::~ParamControl() {
  if (entry_ != nullptr) entry_->onFocusLost = nullptr;
}

ParamControl::Binding ParamControl::voice(Context& c, int index) {
  using namespace params;
  Binding b;
  b.id = "param-" + juce::String(index);
  b.name = index < 126 ? "OP" + juce::String(opOfIndex(index)) + " " + kOpParamName[offsetOfIndex(index)]
                       : juce::String(kGlobalParamName[index - 126]);
  b.range = voiceRange(index);
  b.max = voiceMax(index);
  b.offset = index == kAlgorithm ? 1 : (index < 126 && offsetOfIndex(index) == kOpDetune ? -7 : 0);
  b.value = [&c, index] { return c.model.param[size_t(index)]; };
  b.text = [&c, index] { return c.model.paramText[size_t(index)]; };
  b.change = [&c, index](int v, bool final) { c.setParam(index, v, final); };
  return b;
}

ParamControl::Binding ParamControl::function(Context& c, int n) {
  Binding b;
  b.id = "func-" + juce::String(n);
  b.name = functionName(n);
  b.range = functionRange(n);
  b.max = params::functionMax(n);
  b.value = [&c, n] { return c.model.func[size_t(n)]; };
  b.text = [&c, n] { return c.model.funcText[size_t(n)]; };
  b.change = [&c, n](int v, bool final) { c.setFunc(n, v, final); };
  return b;
}

ParamControl::Binding ParamControl::global(Context& c, Global g, const juce::String& name) {
  Binding b;
  b.id = "global-" + juce::String(bridge::globalId(g));
  b.name = name;
  b.range = dash("0", "127");
  b.max = 127;
  b.value = [&c, g] { return c.model.get(g); };
  b.text = [&c, g] { return c.model.globalText[size_t(g)]; };
  b.change = [&c, g](int v, bool final) { c.setGlobal(g, v, final); };
  return b;
}

juce::String ParamControl::shown() const {
  if (!model().ready) return {};
  const auto s = b_.text().trim();
  return s.isNotEmpty() ? s : juce::String(b_.value() + b_.offset);
}

std::string ParamControl::content() const { return shown().toStdString() + "|" + std::to_string(b_.value()); }

void ParamControl::paint(juce::Graphics& g) {
  const bool on = kind_ == Kind::Toggle && model().ready && b_.value() > b_.min;
  g.setColour(on ? colour::kDxGreen : colour::kBody);
  g.fillRoundedRectangle(area(), 2.f);
  g.setColour(on ? colour::kDxGreen : colour::kPanel);
  g.drawRoundedRectangle(area().reduced(0.5f), 2.f, 1.f);
  drawText(g, shown(), semiBold(fontSize_), on ? colour::kBody : colour::kLegend, area());
}

void ParamControl::resized() {
  if (entry_ != nullptr) entry_->setBounds(getLocalBounds().reduced(1));
}

void ParamControl::set(int value, bool final) {
  value = juce::jlimit(b_.min, b_.max, value);
  if (model().ready && value != b_.value()) b_.change(value, final);
}

void ParamControl::advance() {
  const int v = b_.value();
  if (kind_ == Kind::Toggle) set(v > b_.min ? b_.min : b_.max, true);
  else set(v >= b_.max ? b_.min : v + 1, true);
}

void ParamControl::mouseDown(const juce::MouseEvent& e) {
  if (!e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || !model().ready) return;
  dragging_ = true;
  dragged_ = false;
  fine_ = e.mods.isCtrlDown() || e.mods.isCommandDown();
  startY_ = e.position.y;
  startValue_ = b_.value();
}

void ParamControl::mouseDrag(const juce::MouseEvent& e) {
  if (!dragging_) return;
  constexpr float kClickSlop = 3.f;
  if (float(e.getDistanceFromDragStart()) * ctx_.scale >= kClickSlop) dragged_ = true;
  const bool fine = e.mods.isCtrlDown() || e.mods.isCommandDown();
  const auto at = [&](float y) {
    const float steps = (startY_ - y) * ctx_.scale / (fine_ ? 16.f : 4.f);
    return juce::jlimit(b_.min, b_.max, startValue_ + int(steps));
  };
  if (fine != fine_) {  // re-based, so that changing the speed never jumps
    startValue_ = at(e.position.y);
    startY_ = e.position.y;
    fine_ = fine;
  }
  if (dragged_) set(at(e.position.y), false);
}

void ParamControl::mouseUp(const juce::MouseEvent& e) {
  if (!dragging_) return;
  dragging_ = false;
  ctx_.flush();
  if (dragged_ || kind_ == Kind::Number || e.getNumberOfClicks() > 1) return;
  beforeClick_ = b_.value();
  advance();
}

void ParamControl::mouseDoubleClick(const juce::MouseEvent& e) {
  if (!e.mods.isLeftButtonDown() || dragged_ || !model().ready) return;
  if (kind_ != Kind::Number) set(beforeClick_, true);  // undoes the first click
  startEntry(juce::String(b_.value() + b_.offset), true);
}

void ParamControl::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
  if (!model().ready || entry() != nullptr || w.isInertial) return;
  float d = w.deltaY != 0.f ? w.deltaY : w.deltaX;  // Shift turns the wheel sideways on some systems
  if (w.isReversed) d = -d;
  if (w.isSmooth) {  // trackpads send many small movements: one step per notch of a wheel
    constexpr float kNotch = 0.1f;
    wheelRest_ += d;
    if (std::abs(wheelRest_) < kNotch) return;
    d = wheelRest_;
    wheelRest_ = 0.f;
  }
  if (d != 0.f) step((d > 0.f ? 1 : -1) * (e.mods.isShiftDown() ? 10 : 1), false);
}

bool ParamControl::handleKey(const KeyPress& k) {
  const auto mods = k.getModifiers();
  if (mods.isCtrlDown() || mods.isCommandDown() || mods.isAltDown() || !model().ready) return false;
  const int code = k.getKeyCode();
  if (code == KeyPress::upKey || code == KeyPress::rightKey) step(1, true);
  else if (code == KeyPress::downKey || code == KeyPress::leftKey) step(-1, true);
  else if (code == KeyPress::pageUpKey) step(10, true);
  else if (code == KeyPress::pageDownKey) step(-10, true);
  else if (code == KeyPress::homeKey) set(b_.min, true);
  else if (code == KeyPress::endKey) set(b_.max, true);
  else if (code == KeyPress::returnKey || code == KeyPress::spaceKey) {
    if (kind_ == Kind::Number) {
      if (code == KeyPress::spaceKey) return false;
      startEntry(juce::String(b_.value() + b_.offset), true);
    } else if (!ctx_.repeated()) {
      advance();
    }
  } else {
    const auto c = k.getTextCharacter();
    if (!((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) return false;
    startEntry(juce::String::charToString(c), false);
  }
  return true;
}

void ParamControl::startEntry(const juce::String& initial, bool selectAll) {
  if (entry_ == nullptr) {
    entry_ = std::make_unique<juce::TextEditor>();
    entry_->setComponentID(getComponentID() + "-entry");
    entry_->setTitle(getTitle());
    entry_->setColour(juce::TextEditor::backgroundColourId, colour::kLegend);
    entry_->setColour(juce::TextEditor::textColourId, colour::kBody);
    entry_->setColour(juce::CaretComponent::caretColourId, colour::kBody);
    entry_->setBorder({});
    entry_->setIndents(1, 0);
    entry_->setJustification(Just::centred);
    entry_->setFont(semiBold(fontSize_));
    entry_->onReturnKey = [this] { endEntry(true, true); };
    entry_->onEscapeKey = [this] { endEntry(false, true); };
    addChildComponent(*entry_);
  }
  entry_->onFocusLost = nullptr;
  resized();
  entry_->setText(initial, false);
  entry_->setVisible(true);
  entry_->grabKeyboardFocus();
  if (selectAll) entry_->selectAll();
  else entry_->moveCaretToEnd();
  entry_->onFocusLost = [this] { endEntry(true, false); };
}

void ParamControl::endEntry(bool commit, bool refocus) {
  if (entry() == nullptr) return;
  entry_->onFocusLost = nullptr;
  const auto text = entry_->getText();
  if (refocus) grabKeyboardFocus();
  entry_->setVisible(false);
  int v = 0;
  if (commit && parseEntry(text, b_.min, b_.max, b_.offset, v)) set(v, true);
}

std::unique_ptr<juce::AccessibilityHandler> ParamControl::createAccessibilityHandler() {
  return std::make_unique<juce::AccessibilityHandler>(
      *this, juce::AccessibilityRole::slider,
      juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] {
        if (kind_ != Kind::Number && model().ready) advance();
      }),
      juce::AccessibilityHandler::Interfaces(std::make_unique<ParamValue>(*this)));
}

}  // namespace vsx7::ui
