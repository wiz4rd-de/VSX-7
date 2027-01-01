// The desktop editor (SPEC §5, §7.6, §7.7), operated with mouse and key events. The web page has the
// same criteria in ui/e2e; both speak docs/PROTOCOL.md to the same core.
#include <catch2/catch_all.hpp>

#include <cmath>
#include <map>
#include <set>

#include "editor.h"
#include "processor.h"
#include "ui/algorithms.h"
#include "ui/controls.h"
#include "ui/physical_keys.h"
#include "vsx7/params.h"

using vsx7::EvType;
using vsx7::plugin::Vsx7Editor;
using vsx7::plugin::Vsx7Processor;
namespace params = vsx7::params;
namespace ui = vsx7::ui;
using juce::KeyPress;
using juce::ModifierKeys;

namespace {

// A processor with its editor in a window.
struct Screen {
  explicit Screen(float zoom = 1.f) {
    processor.prepareToPlay(48000.0, 512);
    processor.eventObserver = [this](const vsx7::Event& e) { events.push_back(e); };
    openEditor(zoom);
    run(1.8);  // past the splash
    REQUIRE(model().ready);
    root().grabKeyboardFocus();
    events.clear();
  }
  ~Screen() { closeEditor(); }

  void closeEditor() {
    if (editor != nullptr) processor.editorBeingDeleted(editor.get());
    editor.reset();
  }
  void openEditor(float zoom) {
    closeEditor();
    editor.reset(dynamic_cast<Vsx7Editor*>(processor.createEditorAndMakeActive()));
    REQUIRE(editor != nullptr);
    editor->setSize(juce::roundToInt(1280.f * zoom), juce::roundToInt(1000.f * zoom));
    ctx().isKeyDown = [this](int code) { return down.count(code) != 0; };
    editor->addToDesktop(0);
    editor->setVisible(true);
    for (int i = 0; i < 300 && !editor->getPeer()->isFocused(); ++i) {
      editor->toFront(true);
      pump(10);
    }
    REQUIRE(editor->getPeer()->isFocused());
  }

  ui::Root& root() { return editor->root(); }
  ui::Context& ctx() { return root().context(); }
  ui::Model& model() { return ctx().model; }
  int param(int index) { return model().param[size_t(index)]; }

  static void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

  // Handles every message posted so far.
  static void pumpPosted() {
    auto done = std::make_shared<bool>(false);
    juce::MessageManager::callAsync([done] { *done = true; });
    for (int i = 0; i < 1000 && !*done; ++i) pump(1);
  }

  // Engine time passes; the editor sees the events.
  void run(double seconds = 0.05) {
    pumpPosted();  // JUCE reports focus and text changes with a message
    juce::AudioBuffer<float> audio(2, 512);
    for (int n = juce::jmax(1, int(seconds * 48000.0 / 512.0)); n > 0; --n) {
      juce::MidiBuffer midi;
      midi.swapWith(midiIn);
      processor.processBlock(audio, midi);
      processor.drainCoreEvents();
    }
    now += juce::uint32(seconds * 1000.0);
    root().tick(now);
  }

  juce::Component& find(const juce::String& id) {
    juce::Component* found = nullptr;
    const auto visit = [&](const auto& self, juce::Component& c) -> void {
      for (auto* child : c.getChildren()) {
        if (child->getComponentID() == id && child->isShowing()) found = child;
        self(self, *child);
      }
    };
    visit(visit, root());
    INFO("component " << id);
    REQUIRE(found != nullptr);
    return *found;
  }
  bool shows(const juce::String& id) {
    bool found = false;
    const auto visit = [&](const auto& self, juce::Component& c) -> void {
      for (auto* child : c.getChildren()) {
        found = found || (child->getComponentID() == id && child->isShowing());
        self(self, *child);
      }
    };
    visit(visit, root());
    return found;
  }

  // ---- mouse: events go to the component itself, positions in its own pixels ----
  juce::MouseEvent event(juce::Component& c, juce::Point<float> p, int mods, int clicks = 1) {
    const auto t = juce::Time::getCurrentTime();
    return {juce::Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(mods), 0.f, 0.f, 0.f, 0.f, 0.f, &c, &c, t,
            start, t, clicks, p.getDistanceFrom(start) > 3.f};
  }
  static juce::Point<float> middle(juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }
  void press(juce::Component& c, juce::Point<float> p, int mods = ModifierKeys::leftButtonModifier) {
    start = p;
    if (c.getMouseClickGrabsKeyboardFocus()) c.grabKeyboardFocus();
    c.mouseDown(event(c, p, mods));
  }
  void drag(juce::Component& c, juce::Point<float> by, int mods = 0) {
    for (int i = 1; i <= 8; ++i) c.mouseDrag(event(c, start + by * (float(i) / 8.f), mods | ModifierKeys::leftButtonModifier));
  }
  void release(juce::Component& c, juce::Point<float> by = {}, int mods = ModifierKeys::leftButtonModifier) {
    c.mouseUp(event(c, start + by, mods));
  }
  void click(const juce::String& id) {
    auto& c = find(id);
    press(c, middle(c));
    release(c);
    run();
  }
  void dragOn(const juce::String& id, juce::Point<float> from, juce::Point<float> by, int mods = 0) {
    auto& c = find(id);
    press(c, from, mods | ModifierKeys::leftButtonModifier);
    drag(c, by, mods);
    release(c, by);
    run();
  }
  void wheel(const juce::String& id, float delta, int mods = 0) {
    auto& c = find(id);
    juce::MouseWheelDetails w{};
    w.deltaY = delta;
    c.mouseWheelMove(event(c, middle(c), mods), w);
    run();
  }

  // ---- keys ----
  bool keyDown(int code, int mods = 0, juce::juce_wchar text = 0) {
    down.insert(code);
    const bool used = editor->getPeer()->handleKeyPress(KeyPress(code, ModifierKeys(mods), text));
    pumpPosted();  // text fields answer Enter and Escape with a message
    return used;
  }
  void keyUp(int code) {
    down.erase(code);
    editor->getPeer()->handleKeyUpOrDown(false);
  }
  bool key(int code, int mods = 0, juce::juce_wchar text = 0) {
    const bool used = keyDown(code, mods, text);
    keyUp(code);
    run();
    return used;
  }
  bool type(char c) { return key(c, 0, juce::juce_wchar(c)); }
  void type(const char* text) {
    while (*text != 0) type(*text++);
  }
  static juce::Component* focus() { return juce::Component::getCurrentlyFocusedComponent(); }

  void play(bool on) {
    ctx().setSetting(vsx7::SettingId::KeyboardPlay, on ? 1 : 0);
    run();
  }
  // Notes that sounded since the last call, by level: simply whether the engine makes sound now.
  bool sounds() {
    juce::AudioBuffer<float> audio(2, 512);
    float peak = 0.f;
    for (int i = 0; i < 20; ++i) {
      juce::MidiBuffer midi;
      processor.processBlock(audio, midi);
      peak = juce::jmax(peak, audio.getMagnitude(0, 512));
    }
    processor.drainCoreEvents();
    return peak > 1.0e-4f;
  }

  Vsx7Processor processor;
  std::unique_ptr<Vsx7Editor> editor;
  std::vector<vsx7::Event> events;
  juce::MidiBuffer midiIn;
  std::set<int> down;
  juce::Point<float> start;
  juce::uint32 now = juce::Time::getMillisecondCounter();
};

juce::String id(int op, int offset) { return "param-" + juce::String(params::opParam(op, offset)); }

// Records the computer keyboard without an engine.
struct Played {
  std::vector<std::string> log;
  ui::ComputerKeyboard keys{{[this](int n, int v) { log.push_back("on " + std::to_string(n) + " " + std::to_string(v)); },
                             [this](int n) { log.push_back("off " + std::to_string(n)); },
                             [this](int c, int v) { log.push_back("cc " + std::to_string(c) + " " + std::to_string(v)); },
                             [this](int v) { log.push_back("bend " + std::to_string(v)); },
                             [this](bool on) { log.push_back(on ? "play" : "stop"); }}};
  std::vector<std::string> take() {
    auto l = log;
    log.clear();
    return l;
  }
};
using Log = std::vector<std::string>;

}  // namespace

TEST_CASE("AC-K1.1 desktop: every mapped key has its R-K1 effect", "[ui]") {
  Played p;
  p.keys.setPlay(true);
  const std::string notes = "awsedftgyhujkolp;'";
  for (size_t i = 0; i < notes.size(); ++i) {
    CHECK(p.keys.keyDown(notes[i], false, false));
    p.keys.keyUp(notes[i]);
    CHECK(p.take() == Log{"on " + std::to_string(60 + i) + " 100", "off " + std::to_string(60 + i)});
  }
  const int mods[] = {0, 25, 51, 76, 102, 127};
  for (int i = 0; i < 6; ++i) {
    p.keys.keyDown(char('3' + i), false, false);
    CHECK(p.take() == Log{"cc 1 " + std::to_string(mods[i])});
  }
  p.keys.keyDown(' ', false, false);
  p.keys.keyUp(' ');
  CHECK(p.take() == Log{"cc 64 127", "cc 64 0"});
  p.keys.keyDown('1', false, false);
  p.keys.keyDown('2', false, false);
  p.keys.keyUp('2');
  p.keys.keyUp('1');
  CHECK(p.take() == Log{"bend 0", "bend 16383", "bend 0", "bend 8192"});
  for (int i = 0; i < 9; ++i) p.keys.keyDown('x', false, false);
  CHECK(p.keys.base() == 108);
  p.keys.keyDown('\'', false, false);  // note 125
  CHECK(p.take() == Log{"on 125 100"});
  p.keys.releaseAll();
  p.take();
  for (int i = 0; i < 12; ++i) p.keys.keyDown('z', false, false);
  CHECK(p.keys.base() == 0);
  for (int i = 0; i < 9; ++i) p.keys.keyDown('c', false, false);
  CHECK(p.keys.velocity() == 1);
  for (int i = 0; i < 9; ++i) p.keys.keyDown('v', false, false);
  CHECK(p.keys.velocity() == 127);
  p.keys.keyDown(ui::ComputerKeyboard::kF9, false, false);
  CHECK(!p.keys.play());
  CHECK(p.take() == Log{"stop"});
  CHECK(!p.keys.keyDown('a', false, false));
}

TEST_CASE("AC-K1.1 desktop: note keys go by position on this system's keyboard layout", "[ui]") {
  // Whatever the layout is, the home row and the digits are found, each position once.
  const ui::PhysicalKeys keys;
  std::set<char> found;
  for (int c = 0x21; c < 0x250; ++c)
    if (const char us = keys.usKey(c)) found.insert(us);
  for (const char c : std::string("asdfghjkqwetyuopzxcvm12345678")) CHECK(found.count(c) == 1);
}

TEST_CASE("AC-K2.1 desktop: repeat, octave change, blur, text focus, play off, modifiers, Tab, Space and Enter", "[ui]") {
  Screen s;
  s.play(true);

  SECTION("held key: no repeated note, released with the note of its key-down") {
    CHECK(s.keyDown('a', 0, 'a'));
    s.keyDown('a', 0, 'a');
    s.key('x', 0, 'x');
    CHECK(s.sounds());
    s.keyUp('a');
    s.run(0.5);
    CHECK(!s.sounds());
  }
  SECTION("text focus releases all keys and suspends the map") {
    s.keyDown('a', 0, 'a');
    CHECK(s.sounds());
    s.find("name-entry").grabKeyboardFocus();
    s.run(0.5);
    CHECK(!s.sounds());
    s.type('d');
    CHECK(!s.sounds());
  }
  SECTION("play off releases all keys") {
    s.keyDown('a', 0, 'a');
    CHECK(s.sounds());
    s.key('m', 0, 'm');
    CHECK(s.model().get(vsx7::SettingId::KeyboardPlay) == 0);
    s.run(0.5);
    CHECK(!s.sounds());
  }
  SECTION("losing the focus releases all keys") {
    s.keyDown('a', 0, 'a');
    CHECK(s.sounds());
    juce::Component::unfocusAllComponents();
    s.run(0.5);
    CHECK(!s.sounds());
  }
  SECTION("Ctrl+A plays nothing") {
    s.key('a', ModifierKeys::ctrlModifier);
    CHECK(!s.sounds());
  }
  SECTION("Tab moves the focus; Space is sustain and Enter presses while play is on") {
    s.key(KeyPress::tabKey);
    REQUIRE(Screen::focus() != nullptr);
    CHECK(Screen::focus()->getComponentID() == "wheel-bend");
    s.find("open-settings").grabKeyboardFocus();
    s.key(KeyPress::spaceKey, 0, ' ');
    CHECK(s.root().top() == nullptr);
    s.key(KeyPress::returnKey);
    CHECK(s.root().top() != nullptr);
  }
}

TEST_CASE("AC-K2.2 desktop: play is off when the plugin opens; M turns it on", "[ui]") {
  Screen s;
  CHECK(!s.ctx().keyboard.play());
  CHECK(!s.keyDown('a', 0, 'a'));  // left to the host
  s.keyUp('a');
  CHECK(!s.sounds());
  CHECK(s.key('m', 0, 'm'));
  CHECK(s.ctx().keyboard.play());
  s.keyDown('a', 0, 'a');
  CHECK(s.sounds());
}

TEST_CASE("AC-U1.1 desktop: wheel, drag and typed entry", "[ui]") {
  const float zoom = GENERATE(1.f, 0.5f);
  Screen s(zoom);
  const auto level = id(2, params::kOpLevel);
  const int level2 = params::opParam(2, params::kOpLevel);
  s.ctx().setParam(level2, 50);
  s.run();

  s.wheel(level, 0.2f);
  CHECK(s.param(level2) == 51);
  s.wheel(level, 0.2f, ModifierKeys::shiftModifier);
  CHECK(s.param(level2) == 61);
  s.dragOn(level, {20.f, 10.f}, {0.f, -40.f / zoom});
  CHECK(s.param(level2) == 71);
  s.dragOn(level, {20.f, 10.f}, {0.f, -40.f / zoom}, ModifierKeys::ctrlModifier);
  CHECK(s.param(level2) >= 73);
  CHECK(s.param(level2) <= 74);

  s.find(level).grabKeyboardFocus();
  s.type("150");
  s.key(KeyPress::returnKey);
  CHECK(s.param(level2) == 99);
  CHECK(Screen::focus() == &s.find(level));
  s.key(KeyPress::returnKey);  // opens the entry with the value
  s.type("abc");
  s.key(KeyPress::returnKey);
  CHECK(s.param(level2) == 99);
  s.type('5');
  s.key(KeyPress::escapeKey);
  CHECK(s.param(level2) == 99);

  // The algorithm is typed 1..32.
  s.find("param-134").grabKeyboardFocus();
  s.type("17");
  s.key(KeyPress::returnKey);
  CHECK(s.param(params::kAlgorithm) == 16);
  CHECK(s.model().paramText[params::kAlgorithm].trim() == "17");

  const int sync = s.param(params::kOscKeySync);
  s.click("param-136");
  CHECK(s.param(params::kOscKeySync) == 1 - sync);
  s.click("param-136");
  CHECK(s.param(params::kOscKeySync) == sync);
}

TEST_CASE("AC-U1.1 desktop: numbers and non-numbers", "[ui]") {
  int v = -1;
  CHECK(ui::parseEntry("42", 0, 99, 0, v));
  CHECK(v == 42);
  CHECK(ui::parseEntry(" -3 ", 0, 14, -7, v));
  CHECK(v == 4);
  CHECK(ui::parseEntry("1e9", 0, 99, 0, v) == false);
  CHECK(ui::parseEntry("", 0, 99, 0, v) == false);
  CHECK(ui::parseEntry("--1", 0, 99, 0, v) == false);
  CHECK(ui::parseEntry("1.2.3", 0, 99, 0, v) == false);
  CHECK(ui::parseEntry("99999999999999", 0, 99, 0, v));
  CHECK(v == 99);
}

TEST_CASE("AC-U2.1 desktop: operator menu", "[ui]") {
  Screen s;
  for (int k = 0; k < params::kOpBytes; ++k) s.ctx().setParam(params::opParam(3, k), juce::jmin(params::kOpMax[k], k + 1));
  s.run();
  const auto bytes = [&s](int op) {
    const auto first = s.model().param.begin() + params::opBase(op);
    return std::vector<int>(first, first + params::kOpBytes);
  };
  const auto menu = [&s](int op, const char* item) {
    auto& panel = s.find("op-panel-" + juce::String(op));
    s.press(panel, {20.f, 10.f}, ModifierKeys::rightButtonModifier);
    s.click(item);
    CHECK(s.root().top() == nullptr);
  };
  const auto op1 = bytes(1), op3 = bytes(3);
  menu(3, "op-menu-copy");
  menu(5, "op-menu-paste");
  CHECK(bytes(5) == op3);
  menu(3, "op-menu-swap-1");
  CHECK(bytes(1) == op3);
  CHECK(bytes(3) == op1);
  const auto before = bytes(2);
  menu(1, "op-menu-egcopy-2");
  for (int k = 0; k < params::kOpBytes; ++k)
    CHECK(bytes(2)[size_t(k)] == (k < 8 ? op3[size_t(k)] : before[size_t(k)]));
  menu(1, "op-menu-init");
  CHECK(bytes(1) == std::vector<int>{99, 99, 99, 99, 99, 99, 99, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 7});
}

TEST_CASE("AC-U4.1 desktop: shortcuts act and play nothing", "[ui]") {
  Screen s;
  s.play(true);
  const int alt = ModifierKeys::altModifier, shift = ModifierKeys::shiftModifier;
  for (int op = 1; op <= 6; ++op) {
    s.key('0' + op, alt);
    CHECK(Screen::focus() == &s.find("op-panel-" + juce::String(op)));
  }
  const int mask = s.param(params::kOpMask);
  s.key('2', alt | shift);
  CHECK(s.param(params::kOpMask) == (mask ^ 16));
  s.key('g', alt);
  CHECK(Screen::focus() == &s.find("voice"));
  s.key('b', alt);
  REQUIRE(s.root().top() != nullptr);
  CHECK(s.root().top()->getComponentID() == "bank-manager");
  s.key(KeyPress::escapeKey);
  CHECK(s.root().top() == nullptr);
  s.key(',', alt);
  REQUIRE(s.root().top() != nullptr);
  CHECK(s.root().top()->getComponentID() == "settings");
  s.key(KeyPress::escapeKey);
  CHECK(s.root().top() == nullptr);
  CHECK(!s.sounds());
}

TEST_CASE("AC-U5.1 desktop: Tab reaches every control once, in order, with a ring and a name", "[ui]") {
  Screen s;
  const auto stops = s.root().tabStops();
  CHECK(stops.size() > 250);
  std::set<juce::Component*> seen;
  for (auto* expected : stops) {
    s.editor->getPeer()->handleKeyPress(KeyPress(KeyPress::tabKey));
    REQUIRE(Screen::focus() == expected);
    CHECK(seen.insert(expected).second);
    INFO(expected->getComponentID());
    CHECK(expected->getTitle().isNotEmpty());
    CHECK(s.ctx().focusVisible);
  }
  CHECK(stops.front()->getComponentID() == "wheel-bend");
  CHECK(stops.back()->getComponentID() == "func-77-bit2");
  // Inside a dialog, Tab stays there.
  s.click("open-settings");
  for (auto* c : s.root().tabStops()) CHECK(s.root().top()->isParentOf(c));
}

TEST_CASE("AC-F4.1 desktop: the name field turns other characters into ? and keeps ten", "[ui]") {
  CHECK(ui::sanitiseName(juce::String::fromUTF8("é😀")) == "??");
  CHECK(ui::sanitiseName(juce::String::fromUTF8("e\xcc\x81x")) == "?x");  // combining accent
  CHECK(ui::sanitiseName("ABCDEFGHIJKL") == "ABCDEFGHIJ");
  Screen s;
  auto& field = dynamic_cast<juce::TextEditor&>(s.find("name-entry"));
  field.grabKeyboardFocus();
  field.selectAll();
  field.insertTextAtCaret(juce::String::fromUTF8("Bell é😀 long name"));
  s.run();
  CHECK(s.model().voiceName() == "Bell ?? lo");
}

TEST_CASE("AC-F2.2 desktop: panel buttons press, release and light up", "[ui]") {
  Screen s;
  s.click("btn-35");  // EDIT
  s.click("btn-21");
  CHECK(s.model().lcd.line[1].substr(0, 8) == "EG  RATE");
  CHECK((s.model().lamps.numbered & (1u << 20)) != 0);
  // Held YES repeats in the core until the button is released.
  s.click("btn-27");
  auto& no = s.find("btn-no");
  const int level = params::opParam(1, params::kOpLevel);
  s.ctx().setParam(level, 50);
  s.run();
  const int before = s.param(level);
  s.press(no, Screen::middle(no));
  s.run(1.5);
  s.release(no);
  s.run(0.5);
  const int steps = before - s.param(level);
  CHECK(steps >= 10);
  CHECK(steps <= 12);
}

TEST_CASE("AC-P3.1 desktop: wheels spring back, sliders stay", "[ui]") {
  Screen s;
  auto& bend = s.find("wheel-bend");
  s.press(bend, Screen::middle(bend));
  s.drag(bend, {0.f, -200.f});
  s.run();
  CHECK(s.model().bend == 16383);
  s.release(bend, {0.f, -200.f});
  s.run();
  CHECK(s.model().bend == 8192);
  s.dragOn("slider-volume", {18.f, 10.f}, {0.f, 64.f});
  CHECK(s.model().get(vsx7::Global::Volume) >= 62);
  CHECK(s.model().get(vsx7::Global::Volume) <= 65);
}

TEST_CASE("AC-S6.1 desktop: received CC1 and pitch bend move the wheels", "[ui]") {
  Screen s;
  s.midiIn.addEvent(juce::MidiMessage::controllerEvent(1, 1, 64), 0);
  s.midiIn.addEvent(juce::MidiMessage::pitchWheel(1, 12000), 1);
  s.run(0.1);
  CHECK(s.model().mod == 64);
  CHECK(s.model().bend == 12000);
}

TEST_CASE("AC-S5.1 desktop: a reopened editor shows the state it had", "[ui]") {
  Screen s;
  s.click("btn-35");
  s.click("btn-21");
  s.ctx().setParam(params::kAlgorithm, 11);
  s.ctx().setSetting(vsx7::SettingId::OpOrder, 1);
  s.run();
  const auto picture = [&s] {
    s.root().grabKeyboardFocus();
    s.root().tick(800);  // fixed blink phase
    return s.root().createComponentSnapshot(s.root().getLocalBounds());
  };
  const auto before = picture();
  s.openEditor(1.f);
  s.run(0.2);
  const auto after = picture();
  CHECK(s.model().lcd.line[1].substr(0, 8) == "EG  RATE");
  CHECK(s.param(params::kAlgorithm) == 11);
  int different = 0;
  for (int y = 0; y < before.getHeight(); ++y)
    for (int x = 0; x < before.getWidth(); ++x) different += before.getPixelAt(x, y) != after.getPixelAt(x, y) ? 1 : 0;
  CHECK(different == 0);
}

TEST_CASE("AC-F12.1 desktop: bank files, drag and drop of voices, protection and notices", "[ui]") {
  Screen s;
  const auto dir = juce::File::createTempFile("vsx7-ui");
  REQUIRE(dir.createDirectory());
  const auto bankFile = dir.getChildFile("bank.syx");
  const auto source = juce::File(VSX7_SOURCE_DIR).getChildFile("banks/vsx7-default.syx");
  REQUIRE(source.copyFileTo(bankFile));
  const auto wrong = dir.getChildFile("noise.wav");
  REQUIRE(wrong.replaceWithText("RIFF"));
  auto& target = dynamic_cast<juce::FileDragAndDropTarget&>(s.root());

  s.click("cartridge-slot");
  CHECK(s.shows("bank-load-empty"));
  CHECK(!s.find("bank-eject").isEnabled());

  target.filesDropped({wrong.getFullPathName()}, 0, 0);
  s.run();
  CHECK(s.model().bankNotice == "Not a voice or bank file: noise.wav");
  s.run(4.1);
  CHECK(s.model().bankNotice.isEmpty());

  target.filesDropped({bankFile.getFullPathName()}, 0, 0);
  s.run();
  REQUIRE(s.root().top() != nullptr);
  CHECK(s.root().top()->getComponentID() == "import-choice");
  s.key(KeyPress::returnKey);  // the default: insert as cartridge
  CHECK(s.root().top()->getComponentID() == "bank-manager");
  CHECK(s.model().cartridge.present);
  CHECK(s.find("bank-eject").isEnabled());

  // INT 2 onto CRT 5: refused while protected, then copied.
  auto& row = s.find("bank-row-0-2");
  const auto dropOn = [&s, &row](const juce::String& id) {
    auto& to = s.find(id);
    const auto by = row.getLocalPoint(&to, Screen::middle(to)) - Screen::middle(row);
    s.press(row, Screen::middle(row));
    s.drag(row, by);
    s.release(row, by);
    s.run();
  };
  const auto old = s.model().names[1][4];
  dropOn("bank-row-1-5");
  CHECK(s.model().names[1][4] == old);
  CHECK(s.model().bankNotice == "Cartridge memory is protected.");
  s.click("bank-protect-1");
  dropOn("bank-row-1-5");
  CHECK(s.model().names[1][4] == s.model().names[0][1]);
  CHECK(s.model().cartridge.changed);

  // Double-click selects a voice; Eject asks because the cartridge has changed.
  auto& third = s.find("bank-row-0-3");
  third.mouseDoubleClick(s.event(third, Screen::middle(third), ModifierKeys::leftButtonModifier, 2));
  s.run();
  CHECK(s.model().memory.srcSlot == 3);
  CHECK(s.model().voiceName() == s.model().names[0][2]);
  s.click("bank-eject");
  CHECK(s.model().cartridge.present);
  s.click("bank-confirm-cancel");
  CHECK(s.model().cartridge.present);
  s.click("bank-eject");
  s.click("bank-confirm-replace");
  CHECK(!s.model().cartridge.present);

  // A click outside closes the overlay.
  auto& layer = *s.root().top();
  s.press(layer, {20.f, 20.f});
  s.run();
  CHECK(s.root().top() == nullptr);
  dir.deleteRecursively();
}

TEST_CASE("AC-F12.2 desktop: a dump that never arrives", "[ui]") {
  Screen s;
  s.click("cartridge-slot");
  s.click("bank-request");
  CHECK(s.model().dumpWait == ui::DumpWait::Waiting);
  s.run(9.0);
  CHECK(s.model().dumpWait == ui::DumpWait::Waiting);
  s.run(1.5);
  CHECK(s.model().dumpWait == ui::DumpWait::NoReply);
}

TEST_CASE("AC-P8.1 desktop: the programmer shows the value strings of the core", "[ui]") {
  Screen s;
  for (const bool high : {false, true}) {
    for (int i = 0; i <= params::kTranspose; ++i) s.ctx().setParam(i, high ? params::voiceMax(i) : 0);
    s.run(0.2);
    for (int i = 0; i <= params::kTranspose; ++i) {
      INFO("parameter " << i);
      CHECK(s.model().paramText[size_t(i)].isNotEmpty());
      if (i == params::kLfoWave) continue;  // six buttons and a read-out
      auto& c = dynamic_cast<ui::ParamControl&>(s.find("param-" + juce::String(i)));
      CHECK(c.content() == (s.model().paramText[size_t(i)].trim() + "|" + juce::String(s.param(i))).toStdString());
    }
  }
}

TEST_CASE("AC-P1.1 desktop: the algorithm diagrams follow the engine's table", "[ui]") {
  CHECK(ui::algorithm(0).carriers == std::vector<int>{1, 3});
  CHECK(ui::algorithm(31).carriers == std::vector<int>{1, 2, 3, 4, 5, 6});
  CHECK(ui::algorithm(3).feedbackFrom == 4);
  CHECK(ui::algorithm(3).feedbackTo == 6);
  CHECK(ui::algorithm(5).feedbackFrom == 5);
  CHECK(ui::algorithm(1).feedbackFrom == 2);
  for (int i = 0; i < 32; ++i) {
    const auto& a = ui::algorithm(i);
    for (const auto& [from, to] : a.edges) CHECK(a.row[size_t(from)] > a.row[size_t(to)]);
    CHECK(a.cols <= 6);
    CHECK(a.rows <= 4);
  }
}

TEST_CASE("AC-U1.1 desktop: dragging the graph handles", "[ui]") {
  Screen s;
  const int r1 = params::opParam(1, params::kOpR1), l1 = params::opParam(1, params::kOpL1);
  s.ctx().setParam(r1, 50);
  s.ctx().setParam(l1, 50);
  s.run();
  // Stage 1 is 4 + (38.5 - 4) * 49/99 px wide, level 50 in the middle of 78 px.
  s.dragOn("eg-graph-1", {25.1f, 44.6f}, {0.f, -200.f});
  CHECK(s.param(l1) == 99);
  CHECK(s.param(r1) == 50);
  const int bp = params::opParam(1, params::kOpBreakPoint);
  s.dragOn("ls-graph-1", {4.f + 176.f * float(s.param(bp)) / 99.f, 6.f}, {300.f, 0.f});
  CHECK(s.param(bp) == 99);
}

// Writes pictures of every screen to VSX7_SNAPSHOT_DIR, to look at.
TEST_CASE("desktop screens", "[.snapshots]") {
  const juce::File dir(juce::SystemStats::getEnvironmentVariable("VSX7_SNAPSHOT_DIR", {}));
  REQUIRE(dir.isDirectory());
  Screen s;
  const auto save = [&](const char* name, float scale = 1.f) {
    s.root().tick(800);
    const auto image = s.root().createComponentSnapshot(s.root().getLocalBounds(), true, scale);
    juce::FileOutputStream out(dir.getChildFile(juce::String(name) + ".png"));
    out.setPosition(0);
    out.truncate();
    REQUIRE(juce::PNGImageFormat().writeImageToStream(image, out));
  };
  s.click("btn-35");
  s.click("btn-21");
  s.root().grabKeyboardFocus();
  save("edit-21");
  save("edit-21-200", 2.f);
  save("edit-21-50", 0.5f);
  s.ctx().setParam(params::kAlgorithm, 4);
  s.ctx().setParam(params::opParam(2, params::kOpR2), 60);
  s.ctx().setParam(params::opParam(2, params::kOpL2), 70);
  s.ctx().setParam(params::opParam(2, params::kOpBreakPoint), 39);
  s.ctx().setParam(params::opParam(2, params::kOpLeftDepth), 60);
  s.ctx().setParam(params::opParam(2, params::kOpRightDepth), 80);
  s.ctx().setParam(params::opParam(2, params::kOpRightCurve), 1);
  s.find("op-panel-2").grabKeyboardFocus();
  s.press(s.find("op-panel-2"), {20.f, 10.f}, ModifierKeys::rightButtonModifier);
  s.run();
  save("op-menu");
  s.key(KeyPress::escapeKey);
  s.click("cartridge-slot");
  save("bank");
  s.key(KeyPress::escapeKey);
  s.click("open-settings");
  s.key(KeyPress::tabKey);
  save("settings");
}
