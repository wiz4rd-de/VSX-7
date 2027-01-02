#include "overlays.h"

#include <cmath>

namespace vsx7::ui {

namespace {

using juce::KeyPress;

// ---- Menu entries ----

class MenuEntry final : public Push {
 public:
  MenuEntry(Context& c, const Screens::Item& item) : Push(c, item.id, item.text) {
    role = juce::AccessibilityRole::menuItem;
    const bool checked = item.checked;
    if (checked) isOn = [] { return true; };
    setEnabled(item.enabled);
    onPress = [&c, action = item.action] {
      c.screens.closeTop();
      action();
    };
  }
  void mouseEnter(const juce::MouseEvent&) override { repaint(); }
  void mouseExit(const juce::MouseEvent&) override { repaint(); }
  void focusGained(FocusChangeType) override { repaint(); }
  void focusLost(FocusChangeType) override { repaint(); }
  void paint(juce::Graphics& g) override {
    if (isEnabled() && (isMouseOver() || hasKeyboardFocus(false))) g.fillAll(colour::kPanel);
    const auto ink = colour::kLegend.withMultipliedAlpha(isEnabled() ? 1.f : 0.45f);
    if (isOn) {
      g.setColour(ink);
      g.fillEllipse(Area(4.f, 4.f).withCentre({7.f, area().getCentreY()}));
    }
    drawText(g, getTitle(), medium(14.f), ink, area().withTrimmedLeft(14.f), Just::centredLeft);
  }
  bool handleKey(const KeyPress& k) override {
    const bool down = k.getKeyCode() == KeyPress::downKey;
    if (down || k.getKeyCode() == KeyPress::upKey) {
      if (auto* menu = dynamic_cast<Menu*>(getParentComponent())) return menu->handleMove(down ? 1 : -1);
    }
    return Push::handleKey(k);
  }
};

// ---- Check boxes and radio buttons ----

class Check : public Push {
 public:
  Check(Context& c, const juce::String& id, const juce::String& text, std::function<bool()> on, std::function<void()> action,
        bool radio = false)
      : Push(c, id, text), radio_(radio) {
    role = radio ? juce::AccessibilityRole::radioButton : juce::AccessibilityRole::toggleButton;
    isOn = std::move(on);
    onPress = std::move(action);
  }
  static float widthFor(const juce::String& text) { return std::ceil(textWidth(medium(15.f), text)) + 24.f; }

  std::function<bool()> enabledWhen;
  // The other buttons of a radio group: one Tab stop, arrow keys move the choice (D-U23).
  std::vector<Check*> group;

  std::string content() const override { return Push::content() + (!enabledWhen || enabledWhen() ? "e" : "d"); }
  void contentChanged() override { setEnabled(!enabledWhen || enabledWhen()); }
  bool tabStop() const override { return Push::tabStop() && (!radio_ || isOn()); }

  void paint(juce::Graphics& g) override {
    const float alpha = isEnabled() ? 1.f : 0.45f;
    const Area box(0.f, area().getCentreY() - 7.f, 14.f, 14.f);
    const bool on = isOn();
    const auto green = colour::kDxGreen.withMultipliedAlpha(alpha), light = colour::kLegend.withMultipliedAlpha(alpha);
    if (radio_) {
      g.setColour(on ? green : light);
      g.drawEllipse(box.reduced(1.f), 1.5f);
      if (on) g.fillEllipse(box.reduced(3.5f));
    } else {
      g.setColour(on ? green : light);
      if (on) g.fillRoundedRectangle(box, 2.f);
      else g.drawRoundedRectangle(box.reduced(0.75f), 2.f, 1.5f);
      if (on) {
        juce::Path tick;
        tick.startNewSubPath(box.getX() + 3.f, box.getCentreY());
        tick.lineTo(box.getX() + 6.f, box.getCentreY() + 3.f);
        tick.lineTo(box.getX() + 11.f, box.getCentreY() - 3.5f);
        g.setColour(colour::kBody);
        g.strokePath(tick, juce::PathStrokeType(2.f));
      }
    }
    drawText(g, getTitle(), medium(15.f), light, area().withTrimmedLeft(22.f), Just::centredLeft);
  }

  bool handleKey(const KeyPress& k) override {
    const int code = k.getKeyCode();
    const bool next = code == KeyPress::rightKey || code == KeyPress::downKey;
    if (group.empty() || (!next && code != KeyPress::leftKey && code != KeyPress::upKey)) return Push::handleKey(k);
    const auto me = std::find(group.begin(), group.end(), this) - group.begin();
    const auto n = std::ptrdiff_t(group.size());
    auto* other = group[size_t((me + (next ? 1 : n - 1)) % n)];
    other->press();
    other->grabKeyboardFocus();
    return true;
  }

 private:
  const bool radio_;
};

class ProtectButton final : public TextButton {
 public:
  ProtectButton(Context& c, int bank) : TextButton(c, "bank-protect-" + juce::String(bank), {}, nullptr) {
    const auto g = bank == kBankInt ? Global::ProtectInt : Global::ProtectCrt;
    setTitle(bank == kBankInt ? "Memory protect internal" : "Memory protect cartridge");
    role = juce::AccessibilityRole::toggleButton;
    isOn = [this, g] { return model().get(g) == 1; };
    label = [this, g] { return juce::String("PROTECT ") + (model().get(g) == 1 ? "ON" : "OFF"); };
    onPress = [this, g] { ctx_.setGlobal(g, model().get(g) == 1 ? 0 : 1); };
  }
};

class VoiceRow final : public Widget {
 public:
  VoiceRow(Context& c, BankManager& manager, int bank, int slot)
      : Widget(c, "bank-row-" + juce::String(bank) + "-" + juce::String(slot), {}), manager_(manager), bank_(bank), slot_(slot) {}

  std::string content() const override {
    return name().toStdString() + (isSource() ? "*" : "") + (isTarget() ? "t" : "");
  }
  void contentChanged() override {
    setTitle((bank_ == kBankInt ? "INT " : "CRT ") + juce::String(slot_) + " " + name().trimEnd());
  }
  void paint(juce::Graphics& g) override {
    if (slot_ % 2 == 1) g.fillAll(colour::kBody);
    const auto ink = isSource() ? colour::kDxGreenLit : colour::kLegend;
    drawText(g, juce::String(slot_), medium(12.f), ink, {8.f, 0.f, 16.f, area().getHeight()}, Just::centredRight);
    drawText(g, name(), medium(12.f, 0.08f), ink, area().withTrimmedLeft(34.f), Just::centredLeft);
    if (isTarget()) {
      g.setColour(colour::kLegend);
      g.drawRect(area(), 2.f);
    }
  }
  void mouseDrag(const juce::MouseEvent& e) override {
    if (!e.mods.isLeftButtonDown() || float(e.getDistanceFromDragStart()) * ctx_.scale < 3.f) return;
    dragging_ = true;
    manager_.dragRow(bank_, slot_, e.position + getPosition().toFloat());
  }
  void mouseUp(const juce::MouseEvent&) override {
    if (!dragging_) return;
    dragging_ = false;
    manager_.dropRow(bank_, slot_);
  }
  void mouseDoubleClick(const juce::MouseEvent& e) override {
    if (e.mods.isLeftButtonDown()) select();
  }
  bool handleKey(const KeyPress& k) override {
    if (k.getKeyCode() != KeyPress::returnKey) return false;
    if (!ctx_.repeated()) select();
    return true;
  }
  std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::button,
        juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { select(); }));
  }

 private:
  juce::String name() const { return model().ready ? model().names[size_t(bank_)][size_t(slot_ - 1)] : juce::String(); }
  bool isSource() const { return model().ready && model().memory.srcBank == bank_ && model().memory.srcSlot == slot_; }
  bool isTarget() const { return manager_.target().bank == bank_ && manager_.target().slot == slot_; }
  void select() { ctx_.send("selectVoice", "\"bank\":" + std::to_string(bank_) + ",\"slot\":" + std::to_string(slot_)); }

  BankManager& manager_;
  const int bank_, slot_;
  bool dragging_ = false;
};

}  // namespace

// ==== Layer =======================================================================

Layer::Layer(Context& c, const juce::String& id, const juce::String& title, Area box, bool scrim)
    : Widget(c, id, title), box_(box), scrim_(scrim) {
  setBounds(0, 0, 1280, 1000);
}

void Layer::paint(juce::Graphics& g) {
  if (scrim_) g.fillAll(colour::kBody.withAlpha(0.72f));
  g.setColour(colour::kOverlay);
  g.fillRoundedRectangle(box_, 4.f);
  g.setColour(scrim_ ? colour::kPanel : colour::kLegend);
  g.drawRoundedRectangle(box_.reduced(0.5f), 4.f, 1.f);
  juce::Graphics::ScopedSaveState state(g);
  g.addTransform(juce::AffineTransform::translation(box_.getX(), box_.getY()));
  paintBox(g);
}

void Layer::mouseDown(const juce::MouseEvent& e) {
  if (!box_.contains(e.position) && closesOnOutsideClick()) ctx_.screens.closeTop();
}

std::unique_ptr<juce::AccessibilityHandler> Layer::createAccessibilityHandler() {
  return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::dialogWindow);
}

// ==== Menu ========================================================================

static constexpr float kEntryH = 23.f, kSeparatorH = 7.f, kMenuW = 150.f;

static Area menuBox(const std::vector<Screens::Item>& items, juce::Point<float> at) {
  float h = 10.f;
  for (const auto& i : items) h += kEntryH + (i.separatorBefore ? kSeparatorH : 0.f);
  return {juce::jlimit(0.f, 1280.f - kMenuW, at.x), juce::jlimit(0.f, 1000.f - h, at.y), kMenuW, h};
}

Menu::Menu(Context& c, const juce::String& name, std::vector<Screens::Item> items, juce::Point<float> at)
    : Layer(c, "menu", name, menuBox(items, at), false) {
  float y = 5.f;
  for (const auto& i : items) {
    if (i.separatorBefore) {
      separators_.push_back(y + 3.f);
      y += kSeparatorH;
    }
    auto& entry = make<MenuEntry>(1, y, kMenuW - 2.f, kEntryH, i);
    if (i.enabled && (first_ == nullptr || i.checked)) first_ = &entry;
    y += kEntryH;
  }
}

void Menu::paintBox(juce::Graphics& g) {
  g.setColour(colour::kPanel);
  for (const float y : separators_) g.fillRect(1.f, y, kMenuW - 2.f, 1.f);
}

bool Menu::handleMove(int direction) {
  const int n = int(parts_.size());
  int i = 0;
  while (i < n && !parts_[size_t(i)]->hasKeyboardFocus(false)) ++i;
  for (int step = 1; step <= n; ++step) {
    auto& c = *parts_[size_t((i + direction * step + n * step) % n)];
    if (!c.isEnabled()) continue;
    c.grabKeyboardFocus();
    return true;
  }
  return true;
}

// ==== BankManager =================================================================

static constexpr float kRowH = 13.f, kRowsY = 54.f, kColumnW = 456.f;
static float columnX(int bank) { return 17.f + 472.f * float(bank); }

BankManager::BankManager(Context& c) : Layer(c, "bank-manager", "Bank manager", {160, 180, 960, 640}, true) {
  const auto pick = [&c] { c.send("pickFile"); };
  for (int bank = 0; bank < 2; ++bank) {
    const float right = columnX(bank) + kColumnW, exportW = TextButton::widthFor(utf8("Export…"));
    const float protectW = TextButton::widthFor("PROTECT OFF");
    make<ProtectButton>(right - exportW - 8.f - protectW, 19, protectW, 24, bank);
    auto& ex = make<TextButton>(right - exportW, 19, exportW, 24, "bank-export-" + juce::String(bank), utf8("Export…"),
                                [&c, bank] { c.send("export", bank == 0 ? "\"what\":\"int\"" : "\"what\":\"crt\""); });
    if (bank == 1) needCartridge_.push_back(&ex);
    for (int slot = 1; slot <= 32; ++slot)
      rows_[bank].push_back(&make<VoiceRow>(columnX(bank) + 1.f, kRowsY + kRowH * float(slot - 1), kColumnW - 2.f, kRowH,
                                            *this, bank, slot));
  }
  const float emptyW = TextButton::widthFor(utf8("Load file…"));
  emptyLoad_ = &make<TextButton>(columnX(1) + (kColumnW - emptyW) / 2.f, 265, emptyW, 24, "bank-load-empty", utf8("Load file…"), pick);

  replace_ = &make<TextButton>(390, 537, TextButton::widthFor("Replace"), 24, "bank-confirm-replace", "Replace",
                               [this] { replaceCartridge(confirm_); });
  cancel_ = &make<TextButton>(400.f + TextButton::widthFor("Replace"), 537, TextButton::widthFor("Cancel"), 24,
                              "bank-confirm-cancel", "Cancel", [this] { showConfirm(Confirm::None); });

  struct Entry {
    const char *id, *text;
    std::function<void()> action;
  };
  const Entry entries[] = {
      {"bank-load", "Load file…", pick},
      {"bank-new", "New cartridge",
       [this] { model().cartridge.present && model().cartridge.changed ? showConfirm(Confirm::New) : replaceCartridge(Confirm::New); }},
      {"bank-eject", "Eject cartridge",
       [this] { model().cartridge.present && model().cartridge.changed ? showConfirm(Confirm::Eject) : replaceCartridge(Confirm::Eject); }},
      {"bank-export-voice", "Export voice…", [&c] { c.send("export", "\"what\":\"voice\""); }},
      {"bank-send", "Send bank (MIDI)", [&c] { c.send("sendBank"); }},
      {"bank-request", "Request dump (MIDI)",
       [this] {
         ctx_.send("requestDump");
         model().startDumpWait();
         update();
       }},
      {"bank-close", "Close", [&c] { c.screens.closeTop(); }}};
  float total = 0.f;
  for (const auto& e : entries) total += TextButton::widthFor(utf8(e.text));
  const float gap = (926.f - total) / float(std::size(entries) - 1);
  float x = 17.f;
  for (const auto& e : entries) {
    const float w = TextButton::widthFor(utf8(e.text));
    auto& b = make<TextButton>(x, 599, w, 24, e.id, utf8(e.text), e.action);
    x += w + gap;
    const juce::String id(e.id);
    if (id == "bank-load") first_ = &b;
    if (id == "bank-eject") needCartridge_.push_back(&b);
    if (id == "bank-send" || id == "bank-request") needMidi_.push_back(&b);
  }
  contentChanged();
}

juce::String BankManager::status() const {
  if (confirm_ != Confirm::None) return "Replace the current cartridge? Unsaved changes will be lost.";
  if (model().bankNotice.isNotEmpty()) return model().bankNotice;
  if (model().dumpWait == DumpWait::Waiting) return utf8("Waiting for bank…");
  if (model().dumpWait == DumpWait::NoReply) return "No reply.";
  return {};
}

std::string BankManager::content() const {
  const auto& c = model().cartridge;
  return status().toStdString() + "|" + c.name.toStdString() + (c.present ? "p" : "") + (c.changed ? "c" : "") + "|" +
         model().voiceName().toStdString() + (model().ready ? "r" : "") + (model().env.midiOut ? "m" : "");
}

void BankManager::contentChanged() {
  const bool present = model().cartridge.present;
  for (auto* r : rows_[1]) r->setVisible(present);
  emptyLoad_->setVisible(!present);
  for (auto* p : needCartridge_) p->setEnabled(present);
  for (auto* p : needMidi_) {
    p->setEnabled(model().env.midiOut);
    p->setTooltip(model().env.midiOut ? juce::String() : juce::String("MIDI output not available"));
  }
  replace_->setVisible(confirm_ != Confirm::None);
  cancel_->setVisible(confirm_ != Confirm::None);
}

void BankManager::aboutToClose() {
  if (model().dumpWait == DumpWait::NoReply) model().dumpWait = DumpWait::Idle;
}

void BankManager::showConfirm(Confirm c) {
  confirm_ = c;
  update();
  (c != Confirm::None ? cancel_ : first_)->grabKeyboardFocus();
}

void BankManager::replaceCartridge(Confirm c) {
  ctx_.send(c == Confirm::Eject ? "ejectCartridge" : "newCartridge");
  if (confirm_ != Confirm::None) showConfirm(Confirm::None);
}

Area BankManager::rowArea(int bank, int slot) const {
  return {box_.getX() + columnX(bank), box_.getY() + kRowsY + kRowH * float(slot - 1), kColumnW, kRowH};
}

Area BankManager::editArea() const { return {box_.getX() + 17.f, box_.getY() + 485.f, 926.f, 36.f}; }

void BankManager::dragRow(int bank, int slot, juce::Point<float> at) {
  Target t;
  t.editBuffer = editArea().contains(at);
  for (int b = 0; b < (model().cartridge.present ? 2 : 1); ++b)
    for (int s = 1; s <= 32; ++s)
      if (rowArea(b, s).contains(at)) {
        t.bank = b;
        t.slot = s;
      }
  target_ = t;
  dragAt_ = at;
  dragName_ = model().names[size_t(bank)][size_t(slot - 1)].trimEnd();
  ctx_.refresh();
  repaint();
}

void BankManager::dropRow(int bank, int slot) {
  const auto t = target_;
  target_ = {};
  dragName_.clear();
  ctx_.refresh();
  repaint();
  const std::string from = std::to_string(bank), fromSlot = std::to_string(slot);
  if (t.editBuffer) ctx_.send("selectVoice", "\"bank\":" + from + ",\"slot\":" + fromSlot);
  else if (t.bank >= 0 && (t.bank != bank || t.slot != slot))
    ctx_.send("copyVoice", "\"fromBank\":" + from + ",\"fromSlot\":" + fromSlot + ",\"toBank\":" + std::to_string(t.bank) +
                               ",\"toSlot\":" + std::to_string(t.slot));
}

void BankManager::paintBox(juce::Graphics& g) {
  const auto& cart = model().cartridge;
  const auto title = semiBold(15.f, 0.08f);
  const juce::String names[] = {"INTERNAL",
                                cart.present ? cart.name + (cart.changed ? utf8(" •") : juce::String()) : juce::String("NO CARTRIDGE")};
  for (int bank = 0; bank < 2; ++bank) {
    drawText(g, fitted(names[bank], title, 260.f), title, colour::kLegend, {columnX(bank), 20.f, 270.f, 22.f}, Just::centredLeft);
    g.setColour(colour::kPanel);
    g.drawRoundedRectangle(Area(columnX(bank), kRowsY - 1.f, kColumnW, 32.f * kRowH + 2.f).reduced(0.5f), 2.f, 1.f);
  }
  if (!cart.present)
    drawText(g, "NO CARTRIDGE", semiBold(15.f, 0.1f), colour::kLegend, {columnX(1), 233.f, kColumnW, 20.f});

  juce::Path border, dashed;
  border.addRoundedRectangle(Area(17.f, 485.f, 926.f, 36.f).reduced(0.5f), 3.f);
  const float dash[] = {3.f, 3.f};
  juce::PathStrokeType(1.f).createDashedStroke(dashed, border, dash, 2);
  g.setColour(colour::kBrownLegend);
  g.fillPath(dashed);
  drawText(g, "EDIT BUFFER", semiBold(9.f, 0.05f), colour::kLegend, {30.f, 485.f, 60.f, 36.f}, Just::centredLeft);
  if (model().ready)
    drawText(g, model().voiceName(), semiBold(15.f, 0.12f), colour::kLegend, {89.f, 485.f, 300.f, 36.f}, Just::centredLeft);
  drawText(g, fitted(status(), medium(14.f), 920.f), medium(14.f), colour::kLegend, {17.f, 533.f, 926.f, 32.f}, Just::centredLeft);
}

void BankManager::paintOverChildren(juce::Graphics& g) {
  if (dragName_.isEmpty()) return;
  g.setColour(colour::kLegend);
  if (target_.editBuffer) g.drawRect(editArea(), 2.f);
  const auto f = medium(12.f, 0.08f);
  const Area tag(dragAt_.x + 10.f, dragAt_.y + 6.f, textWidth(f, dragName_) + 12.f, 17.f);
  g.setColour(colour::kPanel);
  g.fillRoundedRectangle(tag, 2.f);
  drawText(g, dragName_, f, colour::kLegend, tag);
}

// ==== SettingsScreen ==============================================================

SettingsScreen::SettingsScreen(Context& c) : Layer(c, "settings", "Settings", {160, 180, 960, 640}, true) {
  const auto check = [&](float x, float y, const char* id, const char* text, SettingId s) -> Check& {
    return make<Check>(x, y - 11.f, Check::widthFor(text), 22, juce::String("setting-") + id, juce::String(text),
                       [&c, s] { return c.model.get(s) == 1; }, [&c, s] { c.setSetting(s, c.model.get(s) == 1 ? 0 : 1); });
  };
  const auto pair = [&](float x, float y, SettingId s, const char* idA, const char* a, const char* idB, const char* b) -> Check& {
    Check* made[2];
    const char* ids[] = {idA, idB};
    const char* texts[] = {a, b};
    for (int v = 0; v < 2; ++v) {
      const auto text = utf8(texts[v]);
      made[v] = &make<Check>(x, y - 11.f, Check::widthFor(text), 22, juce::String("setting-") + ids[v], text,
                             [&c, s, v] { return c.model.get(s) == v; },
                             [&c, s, v] {
                               if (c.model.get(s) != v) c.setSetting(s, v);
                             },
                             true);
      x += Check::widthFor(text) + 16.f;
    }
    made[0]->group = made[1]->group = {made[0], made[1]};
    return *(c.model.get(s) == 1 ? made[1] : made[0]);
  };

  first_ = &pair(83, 105, SettingId::Engine, "engine-mk1", "Mk I", "engine-modern", "Modern");
  auto& dac = check(25, 133, "dac", "DAC emulation (Mk I only)", SettingId::Dac);
  dac.enabledWhen = [&c] { return c.model.get(SettingId::Engine) == 0; };
  auto& oversample = check(25, 161, "mk1Oversample", "Oversampling (Mk I only)", SettingId::Mk1Oversample);
  oversample.enabledWhen = dac.enabledWhen;
  check(25, 189, "hostRate", "Render at host rate", SettingId::HostRate);
  check(25, 217, "classicVelocity", "Classic velocity scaling", SettingId::ClassicVelocity);
  check(25, 276, "keyboardPlay", "Computer keyboard play", SettingId::KeyboardPlay);

  auto& zoom = make<TextButton>(61, 295, 72, 24, "setting-zoom", "", nullptr);
  zoom.setTitle("Zoom");
  zoom.arrow = true;
  zoom.textFont = medium(14.f);
  zoom.label = [&c] {
    const int z = c.model.get(SettingId::Zoom);
    return z == 0 ? juce::String("Fit") : juce::String(z) + " %";
  };
  zoom.onPress = [&c, &zoom] {
    std::vector<Screens::Item> items;
    for (int z = 50; z <= 200; z += 10)
      items.push_back({juce::String(z) + " %", [&c, z] { c.setSetting(SettingId::Zoom, z); }, true, false,
                       c.model.get(SettingId::Zoom) == z, "zoom-" + juce::String(z)});
    c.screens.openMenu("Zoom", std::move(items), {221, 499}, &zoom);
  };
  pair(208, 338, SettingId::OpOrder, "opOrder-0", "OP1→OP6", "opOrder-1", "OP6→OP1");

  auto& channel = make<TextButton>(587, 96, 48, 24, "setting-midiChannel", "", nullptr);
  channel.setTitle("Receive channel");
  channel.arrow = true;
  channel.textFont = medium(14.f);
  channel.label = [&c] { return juce::String(c.model.get(Global::MidiChannel)); };
  channel.onPress = [&c, &channel] {
    std::vector<Screens::Item> items;
    for (int ch = 1; ch <= 16; ++ch)
      items.push_back({juce::String(ch), [&c, ch] { c.setGlobal(Global::MidiChannel, ch); }, true, false,
                       c.model.get(Global::MidiChannel) == ch, "channel-" + juce::String(ch)});
    c.screens.openMenu("Receive channel", std::move(items), {747, 300}, &channel);
  };
  make<Check>(497, 128, Check::widthFor("Omni"), 22, "setting-omni", "Omni", [&c] { return c.model.get(Global::Omni) == 1; },
              [&c] { c.setGlobal(Global::Omni, c.model.get(Global::Omni) == 1 ? 0 : 1); });

  const auto devices = utf8("Audio/MIDI devices…");
  devices_ = &make<TextButton>(497, 190, TextButton::widthFor(devices), 24, "open-devices", devices,
                               [&c] { c.send("openDevices"); });
  const float closeW = TextButton::widthFor("Close");
  make<TextButton>(935.f - closeW, 599, closeW, 24, "settings-close", "Close", [&c] { c.screens.closeTop(); });
  contentChanged();
}

void SettingsScreen::contentChanged() { devices_->setVisible(model().env.standalone); }

void SettingsScreen::paintBox(juce::Graphics& g) {
  const auto heading = [&](float x, float y, const char* text) {
    drawText(g, text, semiBold(13.f, 0.12f), colour::kBrownLegend, {x, y - 10.f, 200.f, 20.f}, Just::centredLeft);
  };
  const auto label = [&](float x, float y, const char* text) {
    drawText(g, text, medium(15.f), colour::kLegend, {x, y - 10.f, 240.f, 20.f}, Just::centredLeft);
  };
  drawText(g, "SETTINGS", semiBold(18.f, 0.12f), colour::kLegend, {25.f, 20.f, 200.f, 22.f}, Just::centredLeft);
  heading(25, 79, "SOUND");
  label(25, 105, "Engine");
  heading(25, 250, "INTERFACE");
  label(25, 307, "Zoom");
  label(25, 338, "Operator order in programmer");
  heading(497, 79, "MIDI");
  label(497, 108, "Receive channel");
  if (model().env.standalone) heading(497, 172, "DEVICES");
  drawText(g, fitted(model().saveError, medium(14.f), 820.f), medium(14.f), colour::kLegend, {25.f, 601.f, 830.f, 20.f}, Just::centredLeft);
}

// ==== ImportChoice ================================================================

ImportChoice::ImportChoice(Context& c)
    : Layer(c, "import-choice", "Bank file", {440, 420, 400, 120}, true), name_(c.model.importName) {
  const auto add = [this](float x, const char* id, const char* text, std::function<void()> action) -> TextButton& {
    return make<TextButton>(x, 62, TextButton::widthFor(text), 24, id, text, std::move(action));
  };
  auto& insert = add(21, "import-crt", "Insert as cartridge", [this] { choose("crt"); });
  insert.primary = true;
  first_ = &insert;
  float x = 29.f + TextButton::widthFor("Insert as cartridge");
  add(x, "import-int", "Load into internal", [this] { choose("int"); });
  x += 8.f + TextButton::widthFor("Load into internal");
  add(x, "import-cancel", "Cancel", [&c] { c.screens.closeTop(); });
}

void ImportChoice::choose(const char* target) {
  model().importName.clear();
  auto& c = ctx_;
  c.screens.closeTop();
  c.send("importChoice", "\"target\":\"" + std::string(target) + "\"");
}

void ImportChoice::aboutToClose() {
  if (model().importName.isEmpty()) return;  // a choice was made
  model().importName.clear();
  ctx_.send("importCancel");
}

void ImportChoice::paintBox(juce::Graphics& g) {
  const auto f = semiBold(15.f);
  drawText(g, fitted(utf8("Bank file “") + name_ + utf8("”"), f, 358.f), f, colour::kLegend, {21.f, 20.f, 358.f, 24.f}, Just::centredLeft);
}

}  // namespace vsx7::ui
