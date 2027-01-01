#include "root.h"

namespace vsx7::ui {

// R-U5: 2 px ring around the control that has the focus.
class Root::FocusRing final : public juce::Component {
 public:
  FocusRing() {
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
  }
  void paint(juce::Graphics& g) override {
    g.setColour(colour::kLegend);
    g.drawRect(getLocalBounds(), 2);
  }
};

namespace {

class Traverser final : public juce::ComponentTraverser {
 public:
  explicit Traverser(Root& r) : root_(r) {}
  juce::Component* getDefaultComponent(juce::Component*) override {
    const auto all = root_.tabStops();
    return all.empty() ? nullptr : all.front();
  }
  juce::Component* getNextComponent(juce::Component* c) override { return step(c, 1); }
  juce::Component* getPreviousComponent(juce::Component* c) override { return step(c, -1); }
  std::vector<juce::Component*> getAllComponents(juce::Component*) override { return root_.tabStops(); }

 private:
  juce::Component* step(juce::Component* from, int direction) {
    const auto all = root_.tabStops();
    if (all.empty()) return nullptr;
    const int n = int(all.size());
    for (int i = 0; i < n; ++i)
      if (all[size_t(i)] == from) return all[size_t((i + direction + n) % n)];
    // From a group: on to its first control.
    for (int i = 0; i < n; ++i)
      if (from != &root_ && from->isParentOf(all[size_t(i)])) return all[size_t(direction > 0 ? i : (i + n - 1) % n)];
    return direction > 0 ? all.front() : all.back();
  }
  Root& root_;
};

}  // namespace

Root::Root(Shell shell)
    : shell_(std::move(shell)),
      ctx_(*this, [this](const std::string& json) { shell_.command(json); }),
      panel_(ctx_),
      programmer_(ctx_),
      ring_(std::make_unique<FocusRing>()) {
  setComponentID("canvas");
  setLookAndFeel(&look_);
  setSize(kWidth, kHeight);
  setOpaque(true);
  setWantsKeyboardFocus(true);
  setFocusContainerType(FocusContainerType::keyboardFocusContainer);
  addAndMakeVisible(panel_);
  addAndMakeVisible(programmer_);
  addChildComponent(*ring_);
  ring_->setAlwaysOnTop(true);
  juce::Desktop::getInstance().addFocusChangeListener(this);
  lastTick_ = juce::Time::getMillisecondCounter();
  startTimerHz(60);
}

Root::~Root() {
  stopTimer();
  giveAwayKeyboardFocus();  // or JUCE looks for the next tab stop among controls that are being destroyed
  juce::Desktop::getInstance().removeFocusChangeListener(this);
  ctx_.releaseKeys();
  layers_.clear();
  closed_.clear();
  setLookAndFeel(nullptr);
}

void Root::paint(juce::Graphics& g) { g.fillAll(colour::kBody); }

void Root::apply(const std::string& jsonEvents) {
  ctx_.apply(jsonEvents);
  programmer_.refreshOrder();
  if (ctx_.model.importName.isNotEmpty() && dynamic_cast<ImportChoice*>(top()) == nullptr)
    open(std::make_unique<ImportChoice>(ctx_));
}

void Root::timerCallback() { tick(juce::Time::getMillisecondCounter()); }

void Root::tick(juce::uint32 nowMs) {
  closed_.clear();
  ctx_.tick(nowMs);
  programmer_.refreshOrder();
  programmer_.tickMeters(juce::jmin(100.0, double(nowMs - lastTick_)));
  lastTick_ = nowMs;
  updateFocusRing();
}

// ---- Layers ----

void Root::open(std::unique_ptr<Layer> layer) {
  layer->previousFocus = juce::Component::getCurrentlyFocusedComponent();
  addAndMakeVisible(*layer);
  layers_.push_back(std::move(layer));
  ctx_.refresh();
  if (auto* first = top()->firstFocus()) first->grabKeyboardFocus();
}

bool Root::closeTop() {
  if (layers_.empty()) return false;
  auto layer = std::move(layers_.back());
  layers_.pop_back();
  layer->aboutToClose();
  auto* back = layer->previousFocus.getComponent();
  if (back == nullptr || !isParentOf(back) || !back->isShowing() || !back->getWantsKeyboardFocus()) back = this;
  if (hasKeyboardFocus(true)) back->grabKeyboardFocus();
  layer->setVisible(false);
  removeChildComponent(layer.get());
  closed_.push_back(std::move(layer));
  return true;
}

void Root::closeAll() {
  while (closeTop()) {
  }
}

void Root::openBankManager() {
  if (dynamic_cast<BankManager*>(top()) != nullptr) return;
  closeAll();
  open(std::make_unique<BankManager>(ctx_));
}

void Root::openSettings() {
  if (dynamic_cast<SettingsScreen*>(top()) != nullptr) return;
  closeAll();
  open(std::make_unique<SettingsScreen>(ctx_));
}

void Root::openMenu(const juce::String& name, std::vector<Item> items, juce::Point<float> at, juce::Component* owner) {
  if (dynamic_cast<Menu*>(top()) != nullptr) closeTop();
  auto menu = std::make_unique<Menu>(ctx_, name, std::move(items), at);
  open(std::move(menu));
  top()->previousFocus = owner;
}

void Root::focusOperator(int op) {
  ctx_.focusVisible = true;
  programmer_.operatorPanel(op).grabKeyboardFocus();
}

void Root::focusVoice() {
  ctx_.focusVisible = true;
  programmer_.voice().grabKeyboardFocus();
}

// ---- Focus ----

std::vector<juce::Component*> Root::tabStops() {
  std::vector<juce::Component*> out;
  const auto visit = [&out](const auto& self, juce::Component& parent) -> void {
    for (auto* c : parent.getChildren()) {
      if (!c->isVisible()) continue;
      const auto* w = dynamic_cast<const Widget*>(c);
      if (w != nullptr ? w->tabStop() : dynamic_cast<const juce::TextEditor*>(c) != nullptr) out.push_back(c);
      if (dynamic_cast<const juce::TextEditor*>(c) == nullptr) self(self, *c);
    }
  };
  if (auto* layer = top()) {
    visit(visit, *layer);
  } else {
    visit(visit, panel_);
    visit(visit, programmer_);
  }
  return out;
}

std::unique_ptr<juce::ComponentTraverser> Root::createKeyboardFocusTraverser() { return std::make_unique<Traverser>(*this); }

void Root::globalFocusChanged(juce::Component* c) {
  const bool inside = c != nullptr && (c == this || isParentOf(c));
  // R-K2: the window lost the focus, or a text field has it.
  if (!inside || dynamic_cast<juce::TextEditor*>(c) != nullptr) ctx_.releaseKeys();
  if (inside && !focused_) ctx_.readKeyboardLayout();
  focused_ = inside;
  updateFocusRing();
}

void Root::updateFocusRing() {
  auto* c = juce::Component::getCurrentlyFocusedComponent();
  const bool show = ctx_.focusVisible && c != nullptr && isParentOf(c) && c->isShowing();
  if (show) {
    const bool group = dynamic_cast<Block*>(c) != nullptr;
    ring_->setBounds(getLocalArea(c, c->getLocalBounds()).expanded(group ? 0 : 3));
  }
  ring_->setVisible(show);
}

// ---- Input ----

void Root::mouseDown(const juce::MouseEvent&) {
  if (top() == nullptr) grabKeyboardFocus();
}

bool Root::keyPressed(const juce::KeyPress& k) {
  auto* focus = juce::Component::getCurrentlyFocusedComponent();
  if (dynamic_cast<Widget*>(focus) == nullptr && ctx_.keyPressed(k, focus)) return true;
  return ctx_.shortcut(k);
}

bool Root::keyStateChanged(bool) {
  ctx_.keysChanged();
  return false;
}

void Root::filesDropped(const juce::StringArray& files, int, int) {
  if (!files.isEmpty()) shell_.importFile(juce::File(files[0]));
}

}  // namespace vsx7::ui
