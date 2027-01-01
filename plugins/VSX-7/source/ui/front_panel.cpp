#include "front_panel.h"

#include <array>
#include <cmath>

namespace vsx7::ui {

namespace {

using juce::KeyPress;

constexpr float kButtonX0 = 712.f, kPitch = 29.f, kButtonW = 26.f, kButtonH = 36.f, kLine = 7.5f;
constexpr float kModeX = 566.f, kModeY = 70.f, kModeCellW = 66.f, kModeCellH = 37.5f, kModeW = 44.f, kModeH = 16.f;

float buttonX(int n) { return kButtonX0 + float((n - 1) % 16) * kPitch + (kPitch - kButtonW) / 2.f; }
float buttonY(int n) { return n <= 16 ? 92.f : 182.f; }

struct ModeButton {
  int id;
  const char* lines[2];
  const char* name;
  int col, row;
};
constexpr ModeButton kModeButtons[] = {
    {kBtnMemInt, {"MEMORY SELECT", "INTERNAL"}, "MEMORY SELECT INTERNAL", 0, 0},
    {kBtnMemCrt, {"MEMORY SELECT", "CARTRIDGE"}, "MEMORY SELECT CARTRIDGE", 0, 1},
    {kBtnEdit, {"EDIT", "COMPARE"}, "EDIT/COMPARE", 0, 2},
    {kBtnFunction, {"FUNCTION", nullptr}, "FUNCTION", 0, 3},
    {kBtnStore, {"STORE", nullptr}, "STORE", 1, 0},
    {kBtnProtInt, {"MEMORY PROTECT", "INTERNAL"}, "MEMORY PROTECT INTERNAL", 1, 1},
    {kBtnProtCrt, {"MEMORY PROTECT", "CARTRIDGE"}, "MEMORY PROTECT CARTRIDGE", 1, 2},
    {kBtnOpSelect, {"OPERATOR", "SELECT"}, "OPERATOR SELECT", 1, 3},
};

// A membrane button: down on press, up on release (YES/NO auto-repeat is the core's).
class PanelButton final : public Widget {
 public:
  PanelButton(Context& c, int id, const juce::String& title, const juce::String& testId = {})
      : Widget(c, testId.isEmpty() ? "btn-" + juce::String(id) : testId, title), id_(id) {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
  }

  std::string content() const override { return std::string(lit() ? "1" : "0") + (down_ ? "d" : "u"); }

  void paint(juce::Graphics& g) override {
    const auto box = area().translated(0.f, down_ ? 1.f : 0.f);
    const bool store = id_ == kBtnStore;
    g.setColour(store ? colour::kSalmon : (lit() ? colour::kDxGreenLit : colour::kDxGreen));
    g.fillRoundedRectangle(box, 2.f);
    if (store && lit()) {
      g.setColour(colour::kLegend);
      g.drawRoundedRectangle(box.reduced(1.f), 2.f, 2.f);
    }
    if (id_ <= 32) {
      const auto f = semiBold(10.f);
      drawText(g, juce::String(id_), f, colour::kLegend, {3.f, box.getY() + 2.f, 20.f, 12.f}, Just::centredLeft);
      drawText(g, juce::String::charToString(juce::juce_wchar(kNameChars[id_ - 1])), f, colour::kBody,
               {3.f, box.getBottom() - 14.f, kButtonW - 6.f, 12.f}, Just::centredRight);
    }
  }

  void mouseDown(const juce::MouseEvent& e) override {
    if (e.mods.isLeftButtonDown() && !e.mods.isPopupMenu()) press(true);
  }
  void mouseUp(const juce::MouseEvent&) override { press(false); }
  void focusLost(FocusChangeType) override { press(false); }
  bool handleKey(const KeyPress& k) override {
    if (k.getModifiers().isAnyModifierKeyDown()) return false;
    const int code = k.getKeyCode();
    if (code != KeyPress::returnKey && code != KeyPress::spaceKey) return false;
    if (!ctx_.repeated()) {
      key_ = code;
      press(true);
    }
    return true;
  }
  bool keyStateChanged(bool down) override {
    if (key_ != 0 && !ctx_.isKeyDown(key_)) press(false);
    return Widget::keyStateChanged(down);
  }
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::button,
        juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] {
          press(true);
          press(false);
        }));
  }

 private:
  bool lit() const {
    const auto& m = model();
    if (!m.ready) return false;
    if (id_ <= 32) return (m.lamps.numbered & (1u << (id_ - 1))) != 0;
    if (id_ > kBtnOpSelect) return false;
    const unsigned bit = 1u << (id_ - 33);
    return (m.lamps.mode & bit) != 0 && ((m.lamps.blink & bit) == 0 || m.blinkOn);
  }
  void press(bool down) {
    if (down == down_) return;
    down_ = down;
    if (!down) key_ = 0;
    ctx_.button(id_, down);
    update();
  }

  const int id_;
  bool down_ = false;
  int key_ = 0;
};

class RangeValue final : public juce::AccessibilityValueInterface {
 public:
  RangeValue(std::function<double()> get, std::function<void(double)> set, double max)
      : get_(std::move(get)), set_(std::move(set)), max_(max) {}
  bool isReadOnly() const override { return false; }
  double getCurrentValue() const override { return get_(); }
  void setValue(double v) override { set_(juce::jlimit(0.0, max_, v)); }
  juce::String getCurrentValueAsString() const override { return juce::String(juce::roundToInt(get_())); }
  void setValueAsString(const juce::String& s) override { setValue(s.getDoubleValue()); }
  AccessibleValueRange getRange() const override { return AccessibleValueRange({0.0, max_}, 1.0); }

 private:
  std::function<double()> get_;
  std::function<void(double)> set_;
  double max_;
};

// The two wheels and the two sliders: one vertical drag control.
class Fader final : public Widget {
 public:
  enum class Kind { Bend, Mod, Volume, Data };

  Fader(Context& c, Kind kind, const juce::String& id, const juce::String& title) : Widget(c, id, title), kind_(kind) {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
  }

  std::string content() const override { return std::to_string(value()); }

  void paint(juce::Graphics& g) override {
    const float w = area().getWidth(), h = area().getHeight();
    const float pos = float(value() / max());
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 3.f);
    if (isWheel()) {
      g.setColour(colour::kProgrammer);
      g.fillRoundedRectangle(5.f, 4.f, w - 10.f, h - 8.f, 4.f);
      g.setColour(colour::kPanel);
      constexpr float kRidge = 7.f;  // the ridges move with the wheel
      for (float y = 6.f + std::fmod(pos * travel() * 1.6f, kRidge); y < h - 6.f; y += kRidge)
        g.fillRect(7.f, y - 1.f, w - 14.f, 2.f);
      g.setColour(colour::kLegend);
      if (kind_ == Kind::Bend) {
        g.fillRect(1.f, h / 2.f - 0.5f, 3.f, 1.f);
        g.fillRect(w - 4.f, h / 2.f - 0.5f, 3.f, 1.f);
      }
      g.fillRect(5.f, 10.f + (1.f - pos) * travel() - 2.f, w - 10.f, 4.f);
      return;
    }
    g.setColour(colour::kProgrammer);
    g.fillRoundedRectangle(w / 2.f - 2.f, 6.f, 4.f, h - 12.f, 2.f);
    g.setColour(colour::kPanel);
    for (const float t : {0.f, 0.25f, 0.5f, 0.75f, 1.f}) {
      const float y = 4.f + kThumb / 2.f + (1.f - t) * travel() - 0.5f;
      g.fillRect(3.f, y, 5.f, 1.f);
      g.fillRect(w - 8.f, y, 5.f, 1.f);
    }
    const Area thumb(4.f, 4.f + (1.f - pos) * travel(), w - 8.f, kThumb);
    g.fillRoundedRectangle(thumb, 2.f);
    g.setColour(colour::kLegend);
    g.drawRoundedRectangle(thumb, 2.f, 1.f);
    g.fillRect(6.f, thumb.getCentreY() - 0.75f, w - 12.f, 1.5f);
  }

  void mouseDown(const juce::MouseEvent& e) override {
    if (!e.mods.isLeftButtonDown() || e.mods.isPopupMenu()) return;
    dragging_ = true;
    startY_ = e.position.y;
    start_ = value();
  }
  void mouseDrag(const juce::MouseEvent& e) override {
    if (dragging_) set(start_ + double((startY_ - e.position.y) / travel()) * max());
  }
  void mouseUp(const juce::MouseEvent&) override { endDrag(); }
  void focusLost(FocusChangeType) override {
    endDrag();
    endKey();
  }

  bool handleKey(const KeyPress& k) override {
    if (k.getModifiers().isCtrlDown() || k.getModifiers().isAltDown() || k.getModifiers().isCommandDown()) return false;
    const int code = k.getKeyCode();
    const bool up = code == KeyPress::upKey || code == KeyPress::rightKey;
    if (!up && code != KeyPress::downKey && code != KeyPress::leftKey) return false;
    const double sign = up ? 1.0 : -1.0;
    switch (kind_) {
      case Kind::Bend:
        key_ = code;
        set(up ? max() : 0.0);
        break;
      case Kind::Mod: set(value() + 8.0 * sign); break;
      case Kind::Volume: set(value() + sign); break;
      case Kind::Data: set(value() + 0.01 * sign); break;
    }
    ctx_.flush();
    return true;
  }
  bool keyStateChanged(bool down) override {
    if (key_ != 0 && !ctx_.isKeyDown(key_)) endKey();
    return Widget::keyStateChanged(down);
  }

  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    const double unit = kind_ == Kind::Data ? 100.0 : 1.0;
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
        juce::AccessibilityHandler::Interfaces(std::make_unique<RangeValue>(
            [this, unit] { return value() * unit; }, [this, unit](double v) { set(v / unit); }, max() * unit)));
  }

 private:
  static constexpr float kThumb = 14.f;

  bool isWheel() const { return kind_ == Kind::Bend || kind_ == Kind::Mod; }
  float travel() const { return area().getHeight() - (isWheel() ? 20.f : kThumb + 8.f); }
  double max() const { return kind_ == Kind::Bend ? 16383.0 : (kind_ == Kind::Data ? 1.0 : 127.0); }
  double value() const {
    switch (kind_) {
      case Kind::Bend: return model().bend;
      case Kind::Mod: return model().mod;
      case Kind::Volume: return model().get(Global::Volume);
      case Kind::Data: break;
    }
    return juce::jlimit(0.0, 1.0, model().dataEntry);
  }
  void set(double v) {
    v = juce::jlimit(0.0, max(), v);
    if (kind_ != Kind::Data) v = std::round(v);
    if (juce::approximatelyEqual(v, value())) return;
    switch (kind_) {
      case Kind::Bend: ctx_.setBend(int(v)); break;
      case Kind::Mod: ctx_.setMod(int(v)); break;
      case Kind::Volume: ctx_.setGlobal(Global::Volume, int(v), false); break;
      case Kind::Data: ctx_.setDataEntry(v); break;
    }
  }
  void endDrag() {
    if (!dragging_) return;
    dragging_ = false;
    if (kind_ == Kind::Bend) ctx_.setBend(8192);  // springs back
    ctx_.flush();
  }
  void endKey() {
    if (key_ == 0) return;
    key_ = 0;
    ctx_.setBend(8192);
    ctx_.flush();
  }

  const Kind kind_;
  bool dragging_ = false;
  float startY_ = 0.f;
  double start_ = 0.0;
  int key_ = 0;
};

// 16 x 2 characters of 5 x 8 dots (§5.3).
class Lcd final : public Widget {
 public:
  explicit Lcd(Context& c) : Widget(c, "lcd", "LCD") {
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    for (int row = 0; row < 2; ++row)
      for (int col = 0; col < 16; ++col) addCell(allDots_, row, col, ' ', true);
  }

  std::string content() const override {
    const auto& l = model().lcd;
    if (!model().ready || !l.lit) return "off";
    return l.line[0] + l.line[1] + std::to_string(l.row * 16 + l.col) + (l.cursor && model().blinkOn ? "c" : "");
  }
  void contentChanged() override {
    const auto& l = model().lcd;
    const bool on = model().ready && l.lit;
    setDescription(on ? juce::String(l.line[0] + " " + l.line[1]) : juce::String());
  }

  void paint(juce::Graphics& g) override {
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 4.f);
    g.setColour(colour::kLcdBg);
    g.fillRoundedRectangle(2.f, 8.f, area().getWidth() - 4.f, area().getHeight() - 16.f, 1.f);
    g.setColour(colour::kLcdOff);
    g.fillPath(allDots_);
    const auto& l = model().lcd;
    if (!model().ready || !l.lit) return;
    juce::Path ink;
    for (int row = 0; row < 2; ++row)
      for (int col = 0; col < 16; ++col)
        addCell(ink, row, col, l.line[row][size_t(col)],
                l.cursor && model().blinkOn && l.row == row && l.col == col);
    g.setColour(colour::kLcdInk);
    g.fillPath(ink);
  }
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
  }

 private:
  static void addCell(juce::Path& p, int row, int col, char ch, bool block) {
    constexpr float kDotPitch = 2.4f, kDot = 2.f;
    const int code = ch >= 0x20 && ch <= 0x7e ? ch - 0x20 : 0;
    for (int r = 0; r < 8; ++r)
      for (int c = 0; c < 5; ++c)
        if (block || (r < 7 && (kGlyphs[code][r] & (0x10 >> c)) != 0))
          p.addRectangle(5.f + float(col) * 14.f + float(c) * kDotPitch, 15.4f + float(row) * 24.f + float(r) * kDotPitch,
                         kDot, kDot);
  }
  juce::Path allDots_;
};

// 2-digit 7-segment LED; the point after the last digit means EDITED (§5.4).
class Led final : public Widget {
 public:
  explicit Led(Context& c) : Widget(c, "led", "LED") {
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
  }
  std::string content() const override {
    return std::to_string(model().ready ? model().led.value : 0) + (dot() ? "." : "");
  }
  void contentChanged() override { setDescription(content()); }

  void paint(juce::Graphics& g) override {
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 3.f);
    const int v = model().ready && model().led.value <= 99 ? juce::jmax(0, model().led.value) : 0;
    // Segments a..g as bits 0..6 of the digits 0..9.
    static constexpr int kSegments[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    g.addTransform(juce::AffineTransform::translation(4.f, 0.f)
                       .followedBy(juce::AffineTransform::shear(-std::tan(juce::degreesToRadians(6.f)), 0.f)));
    drawDigit(g, 12.f, v >= 10 ? kSegments[v / 10] : 0);
    drawDigit(g, 38.f, v > 0 ? kSegments[v % 10] : 0);
    g.setColour(dot() ? colour::kLedOn : colour::kLedOff);
    g.fillEllipse(63.f - 2.2f, 37.5f - 2.2f, 4.4f, 4.4f);
  }
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
  }

 private:
  bool dot() const { return model().ready && model().led.dot; }

  static void drawDigit(juce::Graphics& g, float x, int lit) {
    constexpr float w = 20.f, h = 32.f, y = 7.f, half = 2.f, gap = 0.6f;
    const float mid = y + h / 2.f;
    const auto segment = [&](int index, std::array<juce::Point<float>, 6> p) {
      juce::Path path;
      path.startNewSubPath(p[0]);
      for (size_t i = 1; i < p.size(); ++i) path.lineTo(p[i]);
      path.closeSubPath();
      g.setColour((lit >> index) & 1 ? colour::kLedOn : colour::kLedOff);
      g.fillPath(path);
    };
    const auto across = [&](int index, float cy) {
      const float a = x + half + gap, b = x + w - half - gap;
      segment(index, {{{a, cy}, {a + half, cy - half}, {b - half, cy - half}, {b, cy}, {b - half, cy + half}, {a + half, cy + half}}});
    };
    const auto down = [&](int index, float cx, float a, float b) {
      segment(index, {{{cx, a + gap},
                       {cx + half, a + half + gap},
                       {cx + half, b - half - gap},
                       {cx, b - gap},
                       {cx - half, b - half - gap},
                       {cx - half, a + half + gap}}});
    };
    across(0, y + half);
    down(1, x + w - half, y + half, mid);
    down(2, x + w - half, mid, y + h - half);
    across(3, y + h - half);
    down(4, x + half, mid, y + h - half);
    down(5, x + half, y + half, mid);
    across(6, mid);
  }
};

class CartridgeSlot final : public Push {
 public:
  explicit CartridgeSlot(Context& c) : Push(c, "cartridge-slot", "Cartridge") {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    onPress = [&c] { c.screens.openBankManager(); };
  }
  std::string content() const override { return std::string(present() ? "1" : "0") + full().toStdString(); }
  void contentChanged() override {
    setTooltip(full());
    setTitle("Cartridge: " + full());
  }
  void paint(juce::Graphics& g) override {
    const auto box = area();
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(box, 3.f);
    if (present()) {
      g.setColour(colour::kProgrammer);
      g.fillRoundedRectangle(box.reduced(6.f), 2.f);
    }
    g.setColour(colour::kPanel);
    g.drawRoundedRectangle(box.reduced(6.f), 2.f, 1.f);
    if (present()) {
      g.setColour(colour::kOverlay);
      g.fillRoundedRectangle(box.reduced(14.f), 1.f);
      g.setColour(colour::kBrownLegend);
      g.drawRoundedRectangle(box.reduced(14.f), 1.f, 0.75f);
    }
    const auto name = full().length() > 18 ? full().substring(0, 18) + utf8("…") : full();
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, box.getCentreX(), box.getCentreY()));
    drawText(g, name, semiBold(12.f, 0.06f), present() ? colour::kLegend : colour::kBrownLegend,
             Area(180.f, 20.f).withCentre(box.getCentre()));
  }

 private:
  bool present() const { return model().ready && model().cartridge.present; }
  juce::String full() const { return present() ? model().cartridge.name : juce::String("NO CARTRIDGE"); }
};

}  // namespace

FrontPanel::FrontPanel(Context& c) : ctx_(c) {
  setBounds(0, 0, 1280, 260);
  setInterceptsMouseClicks(false, true);
  // In Tab order (D-U9).
  make<Fader>(20, 70, 34, 150, Fader::Kind::Bend, "wheel-bend", "PITCH");
  make<Fader>(64, 70, 34, 150, Fader::Kind::Mod, "wheel-mod", "MODULATION");
  make<Fader>(124, 70, 36, 150, Fader::Kind::Volume, "slider-volume", "VOLUME");
  make<Fader>(176, 70, 36, 150, Fader::Kind::Data, "slider-data", "DATA ENTRY");
  make<PanelButton>(226, 96, 64, 40, int(kBtnNo), utf8("NO / OFF / −1 / <"), "btn-no");
  make<PanelButton>(226, 152, 64, 40, int(kBtnYes), utf8("YES / ON / +1 / >"), "btn-yes");
  make<Led>(316, 60, 72, 46);
  make<Lcd>(316, 118, 232, 74);
  for (const auto& m : kModeButtons)
    make<PanelButton>(kModeX + float(m.col) * kModeCellW + (kModeCellW - kModeW) / 2.f,
                      kModeY + float(m.row) * kModeCellH + kModeCellH - kModeH - 1.f, kModeW, kModeH, m.id,
                      juce::String(m.name));
  for (int n = 1; n <= 32; ++n) {
    juce::String name = juce::String(n) + " " + utf8(kEditName[n - 1]);
    if (*kFunctionName[n - 1] != 0) name += juce::String(" / ") + kFunctionName[n - 1];
    make<PanelButton>(buttonX(n), buttonY(n), kButtonW, kButtonH, n, name);
  }
  make<CartridgeSlot>(1192, 60, 72, 180);
  auto& settings = make<TextButton>(1192, 20, 72, 22, "open-settings", "SETTINGS", [&c] { c.screens.openSettings(); });
  settings.textFont = semiBold(10.f, 0.08f);
}

void FrontPanel::paint(juce::Graphics& g) {
  g.fillAll(colour::kPanel);
  const auto legend = semiBold(10.f, 0.04f), small = semiBold(9.f, 0.04f), tiny = semiBold(7.5f, 0.02f);

  drawText(g, "VSX-7", font(Face::Wordmark, 28.f, 0.12f), colour::kLegend, {120, 14, 90, 30}, Just::centredLeft);
  drawText(g, "6-OPERATOR FM SYNTHESIZER", semiBold(13.f, 0.08f), colour::kLegend, {214, 27, 330, 18}, Just::centredLeft);

  drawLegend(g, "PITCH", legend, colour::kLegend, 37, 236);
  drawLegend(g, "MODULATION", legend, colour::kLegend, 81, 236);
  drawLegend(g, "VOLUME", legend, colour::kLegend, 142, 236);
  drawLegend(g, "DATA ENTRY", legend, colour::kLegend, 194, 236);
  drawLegend(g, utf8("NO · OFF · −1 · <"), small, colour::kLegend, 258, 91);
  drawLegend(g, utf8("YES · ON · +1 · >"), small, colour::kLegend, 258, 147);

  for (const auto& m : kModeButtons) {
    const int lines = m.lines[1] != nullptr ? 2 : 1;
    for (int k = 0; k < lines; ++k)
      drawLegend(g, m.lines[k], tiny, colour::kLegend, kModeX + (float(m.col) + 0.5f) * kModeCellW,
                 kModeY + float(m.row + 1) * kModeCellH - kModeH - 3.f - float(lines - 1 - k) * kLine);
  }

  drawLegend(g, "OPERATOR ON/OFF", tiny, colour::kViolet, kButtonX0 + 3.f * kPitch, 80);
  juce::Path bracket;
  bracket.startNewSubPath(buttonX(1), 88);
  bracket.lineTo(buttonX(1), 84);
  bracket.lineTo(buttonX(6) + kButtonW, 84);
  bracket.lineTo(buttonX(6) + kButtonW, 88);
  g.setColour(colour::kViolet);
  g.strokePath(bracket, juce::PathStrokeType(1.f));

  for (int n = 1; n <= 32; ++n) {
    const float cx = buttonX(n) + kButtonW / 2.f, top = buttonY(n);
    const auto& edit = kEditLegend[n - 1];
    const auto& function = kFunctionLegend[n - 1];
    int lines = 0;
    while (lines < 3 && edit[lines] != nullptr) ++lines;
    for (int k = 0; k < lines; ++k)
      drawLegend(g, utf8(edit[k]), tiny, colour::kViolet, cx, top - 3.f - float(lines - 1 - k) * kLine);
    for (int k = 0; k < 3 && function[k] != nullptr; ++k)
      drawLegend(g, utf8(function[k]), tiny, colour::kBrownLegend, cx, top + kButtonH + 8.f + float(k) * kLine);
  }
}

}  // namespace vsx7::ui
