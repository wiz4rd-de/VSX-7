#include "programmer.h"

#include <cmath>

#include "algorithms.h"

namespace vsx7::ui {

namespace {

using namespace params;
using Kind = ParamControl::Kind;

const juce::PathStrokeType kLineStroke(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

int clamp99(double v) { return juce::jlimit(0, 99, juce::roundToInt(v)); }

// Carriers on the bottom row, modulators above, the feedback loop (§5.5). Drawn in 184 x 196 units.
void drawAlgorithm(juce::Graphics& g, int index, Area box, bool numbers) {
  constexpr float kW = 184.f, kH = 196.f, kNodeW = 26.f, kNodeH = 20.f;
  const auto& a = algorithm(index);
  const float scale = juce::jmin(box.getWidth() / kW, box.getHeight() / kH);
  const float ox = box.getCentreX() - kW * scale / 2.f, oy = box.getCentreY() - kH * scale / 2.f;
  const float colPitch = juce::jmin(kW / float(a.cols), 34.f), rowPitch = juce::jmin((kH - 26.f) / float(a.rows), 44.f);
  const auto x = [&](int op) { return (kW - float(a.cols) * colPitch) / 2.f + (a.col[size_t(op)] + 0.5f) * colPitch; };
  const auto y = [&](int op) { return kH - 16.f - kNodeH / 2.f - float(a.row[size_t(op)]) * rowPitch; };

  juce::Path p;
  const float bus = kH - 6.f;
  p.startNewSubPath(x(a.carriers.front()), bus);
  float left = x(a.carriers.front()), right = left;
  for (const int c : a.carriers) {
    left = juce::jmin(left, x(c));
    right = juce::jmax(right, x(c));
    p.startNewSubPath(x(c), y(c) + kNodeH / 2.f);
    p.lineTo(x(c), bus);
  }
  p.startNewSubPath(left, bus);
  p.lineTo(right, bus);
  for (const auto& [from, to] : a.edges) {
    const float y0 = y(from) + kNodeH / 2.f, y1 = y(to) - kNodeH / 2.f;
    p.startNewSubPath(x(from), y0);
    p.lineTo(x(from), (y0 + y1) / 2.f);
    p.lineTo(x(to), (y0 + y1) / 2.f);
    p.lineTo(x(to), y1);
  }
  const float fy = y(a.feedbackFrom) + kNodeH / 2.f, ty = y(a.feedbackTo) - kNodeH / 2.f;
  const float rx = juce::jmax(x(a.feedbackFrom), x(a.feedbackTo)) + kNodeW / 2.f + 6.f;
  p.startNewSubPath(x(a.feedbackFrom), fy);
  p.lineTo(x(a.feedbackFrom), fy + 4.f);
  p.lineTo(rx, fy + 4.f);
  p.lineTo(rx, ty - 5.f);
  p.lineTo(x(a.feedbackTo), ty - 5.f);
  p.lineTo(x(a.feedbackTo), ty);
  g.setColour(colour::kLegend);
  g.strokePath(p, juce::PathStrokeType(1.5f), juce::AffineTransform::scale(scale).translated(ox, oy));

  for (int op = 1; op <= 6; ++op) {
    const Area node(ox + (x(op) - kNodeW / 2.f) * scale, oy + (y(op) - kNodeH / 2.f) * scale, kNodeW * scale, kNodeH * scale);
    g.setColour(a.isCarrier(op) ? colour::kCarrier : colour::kModulator);
    g.fillRoundedRectangle(node, 2.f * scale);
    if (numbers) drawText(g, juce::String(op), semiBold(13.f), colour::kBody, node);
  }
}

// ---- Algorithm chart -----------------------------------------------------------------

class Thumbnail final : public Push {
 public:
  Thumbnail(Context& c, int index)
      : Push(c, "algo-thumb-" + juce::String(index + 1), "Algorithm " + juce::String(index + 1)), index_(index) {
    setTooltip(getTitle());
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    role = juce::AccessibilityRole::radioButton;
    isOn = [this] { return model().ready && model().param[kAlgorithm] == index_; };
    onPress = [this] { ctx_.setParam(kAlgorithm, index_); };
  }
  void paint(juce::Graphics& g) override {
    const juce::Colour tints[] = {colour::kViolet, colour::kDxGreen, colour::kBrownLegend, colour::kModulator};
    g.setColour(colour::kProgrammer.interpolatedWith(tints[algorithmGroup(index_)], 0.22f));
    g.fillRoundedRectangle(area(), 2.f);
    if (isOn()) {
      g.setColour(colour::kLegend);
      g.drawRoundedRectangle(area().reduced(1.f), 2.f, 2.f);
    }
    drawText(g, juce::String(index_ + 1), semiBold(10.f), colour::kLegend, {4.f, 2.f, 20.f, 12.f}, Just::centredLeft);
    drawAlgorithm(g, index_, {3.f, 14.f, 44.f, 42.f}, false);
  }

 private:
  const int index_;
};

class AlgorithmChart final : public Block {
 public:
  explicit AlgorithmChart(Context& c) : Block(c, "algo-chart", "Algorithm chart", {}, {16, 270, 400, 250}) {
    for (int i = 0; i < 32; ++i) make<Thumbnail>(float(i % 8) * 50.f, 5.f + float(i / 8) * 60.f, 48, 58, i);
  }
};

class Diagram final : public Widget {
 public:
  explicit Diagram(Context& c) : Widget(c, "algo-diagram", {}) {
    setWantsKeyboardFocus(false);
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
  }
  std::string content() const override { return model().ready ? std::to_string(model().param[kAlgorithm]) : ""; }
  void paint(juce::Graphics& g) override {
    if (model().ready) drawAlgorithm(g, model().param[kAlgorithm], area(), true);
  }
};

class AlgorithmDetail final : public Block {
 public:
  explicit AlgorithmDetail(Context& c) : Block(c, "algo-detail", "Algorithm", "ALGORITHM", {428, 270, 200, 250}) {
    make<ParamControl>(146, 8, 44, 20, ParamControl::voice(c, kAlgorithm));
    make<Diagram>(8, 44, 184, 196);
  }
};

// ---- Voice ---------------------------------------------------------------------------

// F-4.5: follows the core while it is not being edited.
class NameField final : public Widget, private juce::TextEditor::InputFilter {
 public:
  explicit NameField(Context& c) : Widget(c, "name-field", {}) {
    setWantsKeyboardFocus(false);
    setAccessible(false);
    editor_.setComponentID("name-entry");
    editor_.setTitle("Voice Name");
    editor_.setTooltip(utf8("Voice Name (10 characters, 0x20–0x7E)"));
    editor_.setFont(semiBold(14.f, 0.12f));
    editor_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    editor_.setColour(juce::TextEditor::textColourId, colour::kLegend);
    editor_.setBorder({});
    editor_.setIndents(5, 0);
    editor_.setJustification(Just::centredLeft);
    editor_.setInputFilter(this, false);
    editor_.onTextChange = [this] { store(); };
    editor_.onReturnKey = editor_.onEscapeKey = [this] { ctx_.screens.canvas().grabKeyboardFocus(); };
    editor_.onFocusLost = [this] { follow(); };
    addAndMakeVisible(editor_);
  }
  ~NameField() override { editor_.onFocusLost = nullptr; }

  std::string content() const override { return model().ready ? model().voiceName().toStdString() : ""; }
  void contentChanged() override {
    if (!editor_.hasKeyboardFocus(true)) follow();
  }
  void paint(juce::Graphics& g) override {
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 2.f);
    g.setColour(colour::kPanel);
    g.drawRoundedRectangle(area().reduced(0.5f), 2.f, 1.f);
  }
  void resized() override { editor_.setBounds(getLocalBounds().reduced(1)); }

 private:
  juce::String filterNewText(juce::TextEditor& e, const juce::String& input) override {
    const int room = 10 - (e.getTotalNumChars() - e.getHighlightedRegion().getLength());
    return sanitiseName(input).substring(0, juce::jmax(0, room));
  }
  void follow() {
    editor_.setReadOnly(!model().ready);
    editor_.setText(model().ready ? model().voiceName().trimEnd() : juce::String(), false);
  }
  void store() {
    const auto name = editor_.getText().paddedRight(' ', 10);
    for (int k = 0; k < 10; ++k)
      if (const int v = int(name[k]); model().param[size_t(kName + k)] != v) ctx_.setParam(kName + k, v);
  }
  juce::TextEditor editor_;
};

class VoiceGlobals final : public Block {
 public:
  explicit VoiceGlobals(Context& c) : Block(c, "voice", "Voice", "VOICE", {640, 270, 220, 250}) {
    auto& menu = make<TextButton>(164, 8, 46, 20, "voice-menu-button", "MENU", std::function<void()>());
    menu.setTitle("Voice menu");
    menu.textFont = semiBold(11.f, 0.04f);
    menu.arrow = true;
    menu.onPress = [&c, &menu] { openVoiceMenu(c, &menu); };
    const auto row = [](int i) { return 44.f + 36.f * float(i); };
    label(10, row(0) + 6.f, "NAME");
    make<NameField>(88, row(0), 120, 22);
    const auto line = [&](int i, const char* text, int index, Kind kind) {
      label(10, row(i) + 6.f, text);
      make<ParamControl>(144, row(i) + 1.f, 64, 20, ParamControl::voice(c, index), kind);
    };
    line(1, "FEEDBACK", kFeedback, Kind::Number);
    line(2, "OSC KEY SYNC", kOscKeySync, Kind::Toggle);
    line(3, "TRANSPOSE", kTranspose, Kind::Number);
    line(4, "P MOD SENS", kPitchModSens, Kind::Number);
  }

 private:
  static void openVoiceMenu(Context& c, juce::Component* owner) {  // R-U3
    const auto& m = c.model;
    const bool edited = m.memory.edited || m.panel.edited || m.panel.comparing;
    c.screens.openMenu("Voice menu",
                       {{"Init voice", [&c] { c.send("initVoice"); }, true, false, false, "voice-menu-init"},
                        {"Compare", [&c] { c.send("compare"); }, edited, false, m.panel.comparing, "voice-menu-compare"},
                        {"Randomise",
                         [&c] {
                           const auto seed = juce::Time::currentTimeMillis() & 0x7fffffff;
                           c.send("randomise", "\"seed\":" + std::to_string(seed));
                         },
                         true, false, false, "voice-menu-randomise"}},
                       {744, 298}, owner);
  }
};

// ---- LFO -----------------------------------------------------------------------------

class WaveButton final : public Push {
 public:
  WaveButton(Context& c, int wave) : Push(c, "lfo-wave-" + juce::String(wave), {}), wave_(wave) {
    static constexpr const char* kNames[] = {"TRI", "SAW DN", "SAW UP", "SQU", "SIN", "S/H"};
    setTitle(juce::String("LFO Wave: ") + kNames[wave]);
    setTooltip(getTitle());
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    role = juce::AccessibilityRole::radioButton;
    isOn = [this] { return model().ready && model().param[kLfoWave] == wave_; };
    onPress = [this] {
      if (model().ready) ctx_.setParam(kLfoWave, wave_);
    };
  }
  void paint(juce::Graphics& g) override {
    static constexpr const char* kIcons[] = {"M1 11L5.5 1L10.5 11L15.5 1L20 11",
                                             "M1 1L10 11V1L19 11",
                                             "M1 11L10 1V11L19 1",
                                             "M1 11V1H10.5V11H20V1",
                                             "M1 6C3 -1.5 8 -1.5 10.5 6S18 13.5 20 6",
                                             "M1 8H4.5V2H8V10H11.5V4H15V9H18.5V3H20"};
    g.setColour(isOn() ? colour::kDxGreen : colour::kBody);
    g.fillRoundedRectangle(area(), 2.f);
    g.setColour(isOn() ? colour::kDxGreen : colour::kPanel);
    g.drawRoundedRectangle(area().reduced(0.5f), 2.f, 1.f);
    g.setColour(isOn() ? colour::kBody : colour::kLegend);
    g.strokePath(juce::Drawable::parseSVGPath(kIcons[wave_]),
                 juce::PathStrokeType(1.4f, juce::PathStrokeType::curved), juce::AffineTransform::translation(3.5f, 6.f));
  }

 private:
  const int wave_;
};

// A text that follows the model.
class Readout final : public Widget {
 public:
  Readout(Context& c, const juce::String& id, const juce::String& title, juce::Font f, Just just,
          std::function<juce::String()> text)
      : Widget(c, id, title), font_(f), just_(just), text_(std::move(text)) {
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
  }
  std::string content() const override { return model().ready ? text_().trim().toStdString() : ""; }
  void contentChanged() override { setDescription(juce::String::fromUTF8(content().c_str())); }
  void paint(juce::Graphics& g) override {
    drawText(g, juce::String::fromUTF8(content().c_str()), font_, colour::kLegend, area(), just_);
  }
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
  }

 private:
  juce::Font font_;
  Just just_;
  std::function<juce::String()> text_;
};

class Lfo final : public Block {
 public:
  explicit Lfo(Context& c) : Block(c, "lfo", "LFO", "LFO", {872, 270, 196, 250}) {
    make<Readout>(90, 8, 96, 20, "lfo-wave-name", "LFO Wave", semiBold(11.f, 0.06f), Just::centredRight,
                  [&c] { return c.model.paramText[kLfoWave]; });
    for (int i = 0; i < 6; ++i) make<WaveButton>(8.f + 30.f * float(i), 38, 28, 24, i);
    const auto line = [&](int i, const char* text, int index, Kind kind = Kind::Number) {
      const float y = 76.f + 34.f * float(i);
      label(10, y + 6.f, text);
      make<ParamControl>(132, y + 1.f, 52, 20, ParamControl::voice(c, index), kind);
    };
    line(0, "SPEED", kLfoSpeed);
    make<Readout>(70, 77, 56, 20, "lfo-hz", "LFO Frequency", semiBold(11.f), Just::centredRight,
                  [&c] { return c.model.lfoHz; });
    line(1, "DELAY", kLfoDelay);
    line(2, "PM DEPTH", kLfoPmd);
    line(3, "AM DEPTH", kLfoAmd);
    line(4, "KEY SYNC", kLfoKeySync, Kind::Toggle);
  }
};

// ---- Graphs --------------------------------------------------------------------------

// Pointer shortcut for fields that carry the focus and the names, hence not a tab stop.
class Graph : public Widget {
 public:
  Graph(Context& c, const juce::String& id) : Widget(c, id, {}) {
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    setAccessible(false);
  }
  void mouseMove(const juce::MouseEvent& e) override { hover(model().ready ? handleAt(e.position) : -1); }
  void mouseExit(const juce::MouseEvent&) override { hover(-1); }
  void mouseDown(const juce::MouseEvent& e) override {
    grabbed_ = e.mods.isLeftButtonDown() && !e.mods.isPopupMenu() && model().ready ? handleAt(e.position) : -1;
    if (grabbed_ >= 0) grab(grabbed_);
  }
  void mouseDrag(const juce::MouseEvent& e) override {
    if (grabbed_ >= 0) move(grabbed_, e.position - e.mouseDownPosition);
  }
  void mouseUp(const juce::MouseEvent&) override {
    if (grabbed_ >= 0) ctx_.flush();
    grabbed_ = -1;
  }

  virtual juce::Point<float> handle(int index) const = 0;
  virtual int handles() const = 0;

 protected:
  virtual void grab(int index) = 0;
  virtual void move(int index, juce::Point<float> by) = 0;
  int hovered() const { return hovered_; }

  void drag(int index, double value) {
    const int v = clamp99(value);
    if (v != model().param[size_t(index)]) ctx_.setParam(index, v, false);
  }

 private:
  int handleAt(juce::Point<float> p) const {
    for (int i = handles(); --i >= 0;)  // the last one is on top
      if (handle(i).getDistanceFrom(p) <= 6.f) return i;
    return -1;
  }
  void hover(int index) {
    if (index == hovered_) return;
    hovered_ = index;
    setMouseCursor(index >= 0 ? cursor() : juce::MouseCursor::NormalCursor);
    repaint();
  }
  virtual juce::MouseCursor cursor() const { return juce::MouseCursor::DraggingHandCursor; }

  int grabbed_ = -1, hovered_ = -1;
};

// Envelope: right = slower rate, up = higher level.
class EnvGraph final : public Graph {
 public:
  EnvGraph(Context& c, const juce::String& id, int rate1, bool centreLine)
      : Graph(c, id), rate1_(rate1), centreLine_(centreLine) {}

  std::string content() const override {
    std::string s = model().ready ? "1" : "0";
    for (int k = 0; k < 8; ++k) s += "," + std::to_string(model().param[size_t(rate1_ + k)]);
    return s;
  }
  int handles() const override { return 4; }
  juce::Point<float> handle(int k) const override {
    float x = kPadX + (k == 3 ? kSustain : 0.f);
    for (int i = 0; i <= k; ++i) x += 4.f + (stage() - 4.f) * float(99 - rate(i)) / 99.f;
    return {x, levelY(level(k))};
  }

  void paint(juce::Graphics& g) override {
    const float w = area().getWidth(), h = area().getHeight();
    const float dash[] = {2.f, 2.f};
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 2.f);
    if (centreLine_) {
      g.setColour(colour::kPanel);
      g.drawDashedLine({kPadX, levelY(50), w - kPadX, levelY(50)}, dash, 2, 1.f);
    }
    if (!model().ready) return;
    const float sustainEnd = handle(2).x + kSustain;
    juce::Path line;
    line.startNewSubPath(kPadX, levelY(level(3)));
    for (int k = 0; k < 3; ++k) line.lineTo(handle(k));
    line.lineTo(sustainEnd, handle(2).y);
    line.lineTo(handle(3));
    juce::Path fill(line);
    fill.lineTo(handle(3).x, h - kPadY);
    fill.lineTo(kPadX, h - kPadY);
    fill.closeSubPath();
    g.setColour(colour::kPanel.withAlpha(0.7f));
    g.fillPath(fill);
    g.setColour(colour::kBrownLegend);
    g.drawDashedLine({sustainEnd, kPadY - 2.f, sustainEnd, h - kPadY + 2.f}, dash, 2, 1.f);
    g.setColour(colour::kLegend);
    g.strokePath(line, kLineStroke);
    for (int k = 0; k < 4; ++k) {
      const auto p = handle(k);
      const auto dot = Area(8.f, 8.f).withCentre(p);
      g.setColour(k == hovered() ? colour::kLegend : colour::kProgrammer);
      g.fillEllipse(dot);
      g.setColour(colour::kLegend);
      g.drawEllipse(dot, 1.5f);
      drawLegend(g, juce::String(k + 1), semiBold(8.f), colour::kBrownLegend, p.x, p.y < 16.f ? p.y + 13.f : p.y - 6.f);
    }
  }

 private:
  static constexpr float kPadX = 4.f, kPadY = 6.f, kSustain = 22.f;
  float stage() const { return (area().getWidth() - 2.f * kPadX - kSustain) / 4.f; }
  float levelY(int l) const { return kPadY + float(99 - l) / 99.f * (area().getHeight() - 2.f * kPadY); }
  int rate(int k) const { return model().param[size_t(rate1_ + k)]; }
  int level(int k) const { return model().param[size_t(rate1_ + 4 + k)]; }
  void grab(int k) override {
    rateAtStart_ = rate(k);
    levelAtStart_ = level(k);
  }
  void move(int k, juce::Point<float> by) override {
    drag(rate1_ + k, rateAtStart_ - double(by.x) * 99.0 / double(stage() - 4.f));
    drag(rate1_ + 4 + k, levelAtStart_ - double(by.y) * 99.0 / double(area().getHeight() - 2.f * kPadY));
  }

  const int rate1_;
  const bool centreLine_;
  int rateAtStart_ = 0, levelAtStart_ = 0;
};

// Keyboard level scaling: break point and the two curves, drawn schematically.
class ScalingGraph final : public Graph {
 public:
  ScalingGraph(Context& c, int op) : Graph(c, "ls-graph-" + juce::String(op)), op_(op) {}

  std::string content() const override {
    std::string s = model().ready ? "1" : "0";
    for (int k = kOpBreakPoint; k <= kOpRightCurve; ++k) s += "," + std::to_string(value(k));
    return s;
  }
  int handles() const override { return 1; }
  juce::Point<float> handle(int) const override { return {breakX(), 6.f}; }

  void paint(juce::Graphics& g) override {
    const float w = area().getWidth(), h = area().getHeight(), mid = h / 2.f;
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 2.f);
    g.setColour(colour::kPanel);
    g.fillRect(kPad, mid - 0.5f, w - 2.f * kPad, 1.f);
    if (!model().ready) return;
    const float xb = breakX();
    const auto side = [&](int curve, int depth, float direction) {
      juce::Path p;
      p.startNewSubPath(xb, mid);
      for (float d = 0.f; direction > 0.f ? xb + d <= w - kPad : xb - d >= kPad; d += 2.f) {
        const float semitones = d / (w - 2.f * kPad) * 99.f;
        const bool linear = curve == 0 || curve == 3;
        const float shape = juce::jmin(1.f, linear ? semitones / 48.f : (std::exp2(semitones / 12.f) - 1.f) / 15.f);
        p.lineTo(xb + direction * d, mid - (curve >= 2 ? 1.f : -1.f) * float(depth) / 99.f * shape * (h / 2.f - 5.f));
      }
      g.strokePath(p, kLineStroke);
    };
    g.setColour(colour::kLegend);
    side(value(kOpLeftCurve), value(kOpLeftDepth), -1.f);
    side(value(kOpRightCurve), value(kOpRightDepth), 1.f);
    g.setColour(colour::kBrownLegend);
    g.fillRect(xb - 0.5f, 3.f, 1.f, h - 6.f);
    const auto box = Area(8.f, 8.f).withCentre(handle(0));
    g.setColour(hovered() == 0 ? colour::kLegend : colour::kProgrammer);
    g.fillRoundedRectangle(box, 1.f);
    g.setColour(colour::kLegend);
    g.drawRoundedRectangle(box, 1.f, 1.5f);
  }

 private:
  static constexpr float kPad = 4.f;
  int value(int offset) const { return model().param[size_t(opParam(op_, offset))]; }
  float breakX() const { return kPad + float(value(kOpBreakPoint)) / 99.f * (area().getWidth() - 2.f * kPad); }
  void grab(int) override { start_ = value(kOpBreakPoint); }
  void move(int, juce::Point<float> by) override {
    drag(opParam(op_, kOpBreakPoint), start_ + double(by.x) * 99.0 / double(area().getWidth() - 2.f * kPad));
  }
  juce::MouseCursor cursor() const override { return juce::MouseCursor::LeftRightResizeCursor; }

  const int op_;
  int start_ = 0;
};

class PitchEg final : public Block {
 public:
  explicit PitchEg(Context& c) : Block(c, "peg", "Pitch EG", "PITCH EG", {1080, 270, 184, 250}) {
    make<EnvGraph>(8, 38, 166, 118, "peg-graph", int(kPegR1), true);
    for (int k = 0; k < 8; ++k) {
      const float x = 8.f + 42.7f * float(k % 4), y = k < 4 ? 166.f : 206.f;
      label(x, y, (k < 4 ? "R" : "L") + juce::String(k % 4 + 1));
      make<ParamControl>(x, y + 12.f, 38, 20, ParamControl::voice(c, kPegR1 + k));
    }
  }
};

// ---- Operators -----------------------------------------------------------------------

// Output meter: rises at once, falls 60 dB in 300 ms.
class Meter final : public Widget {
 public:
  Meter(Context& c, int op) : Widget(c, "meter-" + juce::String(op), "OP" + juce::String(op) + " output level"), op_(op) {
    setWantsKeyboardFocus(false);
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
  }
  void tick(double milliseconds) {
    const double level = juce::jmax(model().meter[size_t(op_ - 1)], shown_ - 0.2 * milliseconds, -60.0);
    if (juce::approximatelyEqual(level, shown_)) return;
    shown_ = level;
    repaint();
  }
  void paint(juce::Graphics& g) override {
    const float w = area().getWidth(), h = area().getHeight();
    g.setColour(colour::kBody);
    g.fillRoundedRectangle(area(), 1.f);
    g.setColour(colour::kDxGreen);
    g.fillRoundedRectangle(area().withWidth(float(shown_ + 60.0) / 60.f * w), 1.f);
    g.setColour(colour::kProgrammer);
    for (int i = 1; i < 5; ++i) g.fillRect(float(i) / 5.f * w - 0.5f, 0.f, 1.f, h);
  }

 private:
  const int op_;
  double shown_ = -60.0;
};

// CARRIER / MODULATOR for the current algorithm.
class Badge final : public Widget {
 public:
  Badge(Context& c, int op) : Widget(c, "op-badge-" + juce::String(op), {}), op_(op) {
    setWantsKeyboardFocus(false);
    setInterceptsMouseClicks(false, false);
  }
  std::string content() const override { return !model().ready ? "" : (carrier() ? "CARRIER" : "MODULATOR"); }
  void contentChanged() override { setTitle(content()); }
  void paint(juce::Graphics& g) override {
    if (!model().ready) return;
    const auto f = semiBold(10.f, 0.06f);
    const auto box = area().withLeft(area().getRight() - std::ceil(textWidth(f, content())) - 10.f);
    g.setColour(carrier() ? colour::kCarrier : colour::kModulator);
    g.fillRoundedRectangle(box, 2.f);
    drawText(g, content(), f, colour::kBody, box);
  }

 private:
  bool carrier() const { return algorithm(model().param[kAlgorithm]).isCarrier(op_); }
  const int op_;
};

void openOperatorMenu(Context& c, int op, juce::Point<float> at, juce::Component* owner) {  // R-U2
  static constexpr int kInit[kOpBytes] = {99, 99, 99, 99, 99, 99, 99, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 7};  // R-P10
  const auto write = [&c, op](const std::vector<int>& bytes) {
    std::string list;
    for (const int b : bytes) list += (list.empty() ? "" : ",") + std::to_string(b);
    c.send("writeOp", "\"op\":" + std::to_string(op) + ",\"bytes\":[" + list + "]");
  };
  const auto pair = [](const char* a, int x, const char* b, int y) {
    return "\"" + std::string(a) + "\":" + std::to_string(x) + ",\"" + b + "\":" + std::to_string(y);
  };
  std::vector<Screens::Item> items;
  items.push_back({"Copy",
                   [&c, op] {
                     const auto first = c.model.param.begin() + opBase(op);
                     c.opClipboard.assign(first, first + kOpBytes);
                   },
                   true, false, false, "op-menu-copy"});
  items.push_back({"Paste", [&c, write] { write(c.opClipboard); }, !c.opClipboard.empty(), false, false, "op-menu-paste"});
  bool separator = true;
  for (int n = 1; n <= 6; ++n) {
    if (n == op) continue;
    items.push_back({"Swap with OP " + juce::String(n), [&c, op, n, pair] { c.send("swapOps", pair("a", op, "b", n)); }, true,
                     separator, false, "op-menu-swap-" + juce::String(n)});
    separator = false;
  }
  separator = true;
  for (int n = 1; n <= 6; ++n) {
    if (n == op) continue;
    items.push_back({"EG copy to OP " + juce::String(n), [&c, op, n, pair] { c.send("egCopy", pair("from", op, "to", n)); },
                     true, separator, false, "op-menu-egcopy-" + juce::String(n)});
    separator = false;
  }
  items.push_back({"Init operator", [write] { write(std::vector<int>(std::begin(kInit), std::end(kInit))); }, true, true,
                   false, "op-menu-init"});
  c.screens.openMenu("OP" + juce::String(op) + " menu", std::move(items), at, owner);
}

// ---- Function strip --------------------------------------------------------------------

ParamControl::Binding assignBit(Context& c, int number, int bit, const juce::String& source) {
  static constexpr const char* kLabels[] = {"PITCH", "AMP", "EG B"};
  static constexpr const char* kNames[] = {"Pitch", "Amp", "EG Bias"};
  ParamControl::Binding b;
  b.id = "func-" + juce::String(number) + "-bit" + juce::String(bit);
  b.name = source + " " + kNames[bit];
  b.range = "OFF, ON";
  b.max = 1;
  b.value = [&c, number, bit] { return (c.model.func[size_t(number)] >> bit) & 1; };
  b.text = [bit] { return juce::String(kLabels[bit]); };
  b.change = [&c, number, bit](int v, bool final) {
    const int now = c.model.func[size_t(number)];
    c.setFunc(number, v != 0 ? now | (1 << bit) : now & ~(1 << bit), final);
  };
  return b;
}

class FunctionStrip final : public Block {
 public:
  explicit FunctionStrip(Context& c) : Block(c, "function", "Function", "FUNCTION", {16, 912, 1248, 76}) {
    headingY_ = 11.f;
    constexpr float kGap = 56.f / 11.f, kLabelY = 24.f, kY = 36.f;
    float x = 10.f;
    const auto single = [&](const char* text, float w, ParamControl::Binding b, Kind kind = Kind::Number) {
      label(x, kLabelY, text);
      make<ParamControl>(x, kY, w, 20, std::move(b), kind);
      x += w + kGap;
    };
    single("POLY/MONO", 66, ParamControl::function(c, kFnMono), Kind::Cycle);
    single("BEND RANGE", 44, ParamControl::function(c, kFnBendRange));
    single("BEND STEP", 44, ParamControl::function(c, kFnBendStep));
    single("PORTA MODE", 104, ParamControl::function(c, kFnPortaMode), Kind::Cycle);
    single("GLISSANDO", 48, ParamControl::function(c, kFnGlissando), Kind::Toggle);
    single("PORTA TIME", 44, ParamControl::function(c, kFnPortaTime));
    single("MASTER TUNE", 80, ParamControl::global(c, Global::MasterTune, "Master Tune"));
    single("VOLUME", 44, ParamControl::global(c, Global::Volume, "Master Volume"));
    static constexpr const char* kSources[] = {"WHEEL", "FOOT", "BREATH", "AFTER"};
    for (int s = 0; s < 4; ++s) {
      rules_.push_back(x + 1.f);
      const int range = kFnWheelRange + 2 * s;
      label(x + 11.f, kLabelY, juce::String(kSources[s]) + " RANGE");
      make<ParamControl>(x + 11.f, kY, 40, 20, ParamControl::function(c, range));
      for (int bit = 0; bit < 3; ++bit)
        make<ParamControl>(x + 56.f + 41.f * float(bit), kY, 36, 20, assignBit(c, range + 1, bit, kCtlSourceName[s]),
                           Kind::Toggle);
      x += 174.f + kGap;
    }
  }
  void paint(juce::Graphics& g) override {
    Block::paint(g);
    g.setColour(colour::kPanel);
    for (const float r : rules_) g.fillRect(r, 25.f, 1.f, 32.f);
  }

 private:
  std::vector<float> rules_;
};

}  // namespace

// ==== Block =======================================================================

Block::Block(Context& c, const juce::String& id, const juce::String& title, const juce::String& heading, Area box)
    : Widget(c, id, title), heading_(heading) {
  setArea(box.getX(), box.getY(), box.getWidth(), box.getHeight());
}

void Block::paint(juce::Graphics& g) {
  g.setColour(colour::kProgrammer);
  g.fillRoundedRectangle(area(), 3.f);
  g.setColour(colour::kPanel);
  g.drawRoundedRectangle(area().reduced(0.5f), 3.f, 1.f);
  drawText(g, heading_, semiBold(14.f, 0.12f), colour::kLegend, {9.f, headingY_ - 8.f, 140.f, 18.f}, Just::centredLeft);
  const auto f = semiBold(9.f, 0.05f);
  for (const auto& l : labels_) drawText(g, l.text, f, colour::kLegend, {l.at.x, l.at.y, 110.f, 10.f}, Just::centredLeft);
}

std::unique_ptr<juce::AccessibilityHandler> Block::createAccessibilityHandler() {
  return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
}

// ==== OperatorPanel ===============================================================

class Programmer::OperatorPanel final : public Block {
 public:
  OperatorPanel(Context& c, int op)
      : Block(c, "op-panel-" + juce::String(op), "Operator " + juce::String(op), "OP " + juce::String(op), {0, 532, 200, 368}),
        op_(op) {
    headingY_ = 14.f;
    const auto p = [op](int offset) { return opParam(op, offset); };
    make<Badge>(70, 5, 75, 16, op);
    ParamControl::Binding sw;
    sw.id = "op-switch-" + juce::String(op);
    sw.name = "OP" + juce::String(op) + " On/Off";
    sw.range = "OFF, ON";
    sw.max = 1;
    sw.value = [&c, op] { return (c.model.param[kOpMask] >> (6 - op)) & 1; };
    sw.text = [&c, op] { return juce::String((c.model.param[kOpMask] >> (6 - op)) & 1 ? "ON" : "OFF"); };
    sw.change = [&c, op](int v, bool final) {
      const int mask = c.model.param[kOpMask], bit = 1 << (6 - op);
      c.setParam(kOpMask, v != 0 ? mask | bit : mask & ~bit, final);
    };
    make<ParamControl>(152, 3, 38, 20, std::move(sw), Kind::Toggle);

    const auto field = [&](float x, float y, float w, const char* text, int offset, Kind kind = Kind::Number) {
      label(x, y, text);
      make<ParamControl>(x, y + 10.f, w, 18, ParamControl::voice(c, p(offset)), kind, 12.f);
    };
    field(8, 27, 126, "MODE", kOpMode, Kind::Cycle);
    field(142, 27, 50, "DETUNE", kOpDetune);
    field(8, 57, 62, "COARSE", kOpCoarse);
    field(75, 57, 62, "FINE", kOpFine);
    label(142, 57, "FREQ");
    auto& freq = make<Readout>(142, 67, 50, 18, "op-freq-" + juce::String(op), "OP" + juce::String(op) + " frequency",
                               semiBold(12.f), Just::centred, [&c, op] { return c.model.opFreq[size_t(op)]; });
    freq.setTooltip("OP" + juce::String(op) + " frequency");
    label(8, 95, "OUTPUT LEVEL");
    make<ParamControl>(122, 88, 70, 24, ParamControl::voice(c, p(kOpLevel)), Kind::Number, 20.f);
    field(8, 115, 58, "KEY VEL", kOpKvs);
    field(71, 115, 58, "AMS", kOpAms);
    field(134, 115, 58, "RATE SCL", kOpRateScaling);
    make<EnvGraph>(8, 146, 184, 90, "eg-graph-" + juce::String(op), p(kOpR1), false);
    static constexpr const char* kEg[] = {"R1", "R2", "R3", "R4", "L1", "L2", "L3", "L4"};
    for (int k = 0; k < 8; ++k) field(8.f + 23.14f * float(k), 238, 22, kEg[k], kOpR1 + k);
    make<ScalingGraph>(8, 269, 184, 60, op);
    field(8, 331, 34, "L CURVE", kOpLeftCurve, Kind::Cycle);
    field(46, 331, 30, "L DEPTH", kOpLeftDepth);
    field(80, 331, 40, "BREAK PT", kOpBreakPoint);
    field(124, 331, 30, "R DEPTH", kOpRightDepth);
    field(158, 331, 34, "R CURVE", kOpRightCurve, Kind::Cycle);
    meter_ = &make<Meter>(8, 361, 184, 5, op);
  }

  void tick(double milliseconds) { meter_->tick(milliseconds); }

  void mouseDown(const juce::MouseEvent& e) override {
    if (e.mods.isPopupMenu() && e.position.y <= 26.f && model().ready)
      openOperatorMenu(ctx_, op_, e.position + getPosition().toFloat(), this);
  }

 private:
  const int op_;
  Meter* meter_ = nullptr;
};

// ==== Programmer ==================================================================

Programmer::Programmer(Context& c) : ctx_(c) {
  setBounds(0, 0, 1280, 1000);
  setInterceptsMouseClicks(false, true);
  top_.push_back(std::make_unique<AlgorithmChart>(c));
  top_.push_back(std::make_unique<AlgorithmDetail>(c));
  top_.push_back(std::make_unique<VoiceGlobals>(c));
  top_.push_back(std::make_unique<Lfo>(c));
  top_.push_back(std::make_unique<PitchEg>(c));
  for (auto& b : top_) addAndMakeVisible(*b);
  for (int op = 1; op <= 6; ++op) ops_.push_back(std::make_unique<OperatorPanel>(c, op));
  strip_ = std::make_unique<FunctionStrip>(c);
  refreshOrder();
}

Programmer::~Programmer() = default;

void Programmer::paint(juce::Graphics& g) {
  g.setColour(colour::kProgrammer);
  g.fillRect(0, 270, 1280, 730);
}

void Programmer::refreshOrder() {
  const int order = ctx_.model.get(SettingId::OpOrder);
  if (order == order_) return;
  order_ = order;
  // Added again in reading order, which is the Tab order.
  for (int i = 0; i < 6; ++i) {
    auto& panel = *ops_[size_t(order == 1 ? 5 - i : i)];
    removeChildComponent(&panel);
    addAndMakeVisible(panel);
    panel.setTopLeftPosition(16 + i * 208, 532);
  }
  removeChildComponent(strip_.get());
  addAndMakeVisible(*strip_);
}

void Programmer::tickMeters(double milliseconds) {
  for (auto& p : ops_) p->tick(milliseconds);
}

Block& Programmer::operatorPanel(int op) { return *ops_[size_t(op - 1)]; }
Block& Programmer::voice() { return *top_[2]; }

}  // namespace vsx7::ui
