#include "model.h"

namespace vsx7::ui {

namespace {

constexpr juce::uint32 kNoticeMs = 4000;
constexpr juce::uint32 kDumpWaitMs = 10000;
constexpr juce::uint32 kBlinkMs = 400;

juce::String text(const bridge::Json& e, const char* key) { return juce::String::fromUTF8(e.str(key).c_str()); }

std::string sixteen(std::string s) {
  s.resize(16, ' ');
  return s;
}

juce::String rejected(const juce::String& name) { return "Not a voice or bank file: " + name; }

}  // namespace

Model::Model() : now_(juce::Time::getMillisecondCounter()) {
  lcd.line[0] = lcd.line[1] = std::string(16, ' ');
  global[size_t(Global::MasterTune)] = params::kMasterTuneDefault;
  global[size_t(Global::MidiChannel)] = params::kMidiChannelDefault;
  global[size_t(Global::Volume)] = params::kVolumeDefault;
  meter.fill(-60.0);
}

void Model::apply(const std::string& jsonEvents) {
  bridge::Json events;
  if (!bridge::parseJson(jsonEvents, events) || events.type != bridge::Json::Type::Array) return;
  for (const auto& e : events.a) applyOne(e);
}

void Model::applyOne(const bridge::Json& e) {
  const std::string type = e.str("e");
  if (type == "param") {
    const int i = e.i("i", -1);
    if (i < 0 || i >= params::kVoiceParams) return;
    param[size_t(i)] = e.i("v");
    paramText[size_t(i)] = text(e, "s");
  } else if (type == "func") {
    const int i = e.i("i", -1);
    if (i < params::kFnFirst || i > params::kFnLast) return;
    func[size_t(i)] = e.i("v");
    funcText[size_t(i)] = text(e, "s");
  } else if (type == "global") {
    Global g;
    if (!bridge::globalFromId(e.str("id"), g)) return;
    global[size_t(g)] = e.i("v");
    globalText[size_t(g)] = text(e, "s");
  } else if (type == "setting") {
    SettingId s;
    if (!bridge::settingFromId(e.str("id"), s)) return;
    setting[size_t(s)] = e.i("v");
    if (s == SettingId::KeyboardPlay) keyboardPlayKnown = true;
  } else if (type == "lcd") {
    lcd.line[0] = sixteen(e.str("l1"));
    lcd.line[1] = sixteen(e.str("l2"));
    lcd.row = e.i("row");
    lcd.col = e.i("col");
    lcd.cursor = e.flag("cursor");
    lcd.lit = e.flag("lit", true);
  } else if (type == "led") {
    led.value = e.i("v");
    led.dot = e.flag("dot");
  } else if (type == "lamps") {
    lamps.numbered = unsigned(juce::int64(e.num("num")));
    lamps.mode = unsigned(juce::int64(e.num("mode")));
    lamps.blink = unsigned(juce::int64(e.num("blink")));
  } else if (type == "panel") {
    panel.comparing = e.flag("comparing");
    panel.edited = e.flag("edited");
  } else if (type == "dataEntry") {
    dataEntry = e.num("pos");
  } else if (type == "wheels") {
    bend = e.i("bend", 8192);
    mod = e.i("mod");
  } else if (type == "voiceName") {
    const int bank = e.i("bank", -1), slot = e.i("slot");
    if (bank >= 0 && bank <= 1 && slot >= 1 && slot <= 32) names[size_t(bank)][size_t(slot - 1)] = text(e, "name");
  } else if (type == "cartridge") {
    cartridge.present = e.flag("present");
    cartridge.changed = e.flag("changed");
    cartridge.name = text(e, "name");
  } else if (type == "memory") {
    memory.srcBank = e.i("srcBank");
    memory.srcSlot = e.i("srcSlot", 1);
    memory.edited = e.flag("edited");
  } else if (type == "opFreq") {
    const int op = e.i("op");
    if (op >= 1 && op <= 6) opFreq[size_t(op)] = text(e, "s");
  } else if (type == "lfoHz") {
    lfoHz = text(e, "s");
  } else if (type == "meter") {
    const auto* db = e.get("db");
    for (size_t k = 0; k < 6; ++k)
      meter[k] = db != nullptr && k < db->a.size() ? juce::jlimit(-60.0, 0.0, db->a[k].n) : -60.0;
  } else if (type == "notice") {
    const std::string code = e.str("code");
    const auto detail = text(e, e.get("text") != nullptr ? "text" : "name");
    if (code == "protected")
      showBankNotice(e.i("bank") == kBankCrt ? "Cartridge memory is protected." : "Internal memory is protected.");
    else if (code == "rejected")
      showBankNotice(rejected(text(e, e.get("name") != nullptr ? "name" : "text")));
    else if (code == "writeError")
      showBankNotice(detail.startsWith("Could not write") ? detail : "Could not write " + detail);
    else if (code == "saveError")
      saveError = "Could not save state: " + detail;
    else if (code == "dumpReceived")
      dumpWait = DumpWait::Idle;
  } else if (type == "import") {
    const std::string kind = e.str("kind");
    if (kind == "bank") importName = text(e, "name");
    else if (kind == "reject") showBankNotice(rejected(text(e, "name")));
  } else if (type == "snapshotEnd") {
    ready = true;
  } else if (type == "env") {
    env.standalone = e.str("build") == "standalone";
    env.midiOut = e.str("midi") != "unavailable";
  }
}

void Model::showBankNotice(const juce::String& message) {
  bankNotice = message;
  noticeEnd_ = now_ + kNoticeMs;
}

void Model::startDumpWait() {
  dumpWait = DumpWait::Waiting;
  dumpEnd_ = now_ + kDumpWaitMs;
}

void Model::tick(juce::uint32 nowMs) {
  now_ = nowMs;
  blinkOn = (nowMs / kBlinkMs) % 2 == 0;
  if (bankNotice.isNotEmpty() && juce::int32(nowMs - noticeEnd_) >= 0) bankNotice.clear();
  if (dumpWait == DumpWait::Waiting && juce::int32(nowMs - dumpEnd_) >= 0) dumpWait = DumpWait::NoReply;
}

juce::String Model::voiceName() const {
  juce::String s;
  for (int k = 0; k < 10; ++k) {
    const int c = param[size_t(params::kName + k)];
    s += juce::String::charToString(c >= 0x20 && c <= 0x7e ? juce::juce_wchar(c) : juce::juce_wchar(' '));
  }
  return s;
}

juce::String sanitiseName(const juce::String& input) {
  juce::String out;
  bool joined = false;  // the next character belongs to the same symbol (zero-width joiner)
  for (const auto c : input) {
    if (out.length() >= 10) break;
    const bool mark = (c >= 0x300 && c <= 0x36f) || (c >= 0xfe00 && c <= 0xfe0f) || (c >= 0x1f3fb && c <= 0x1f3ff);
    if (c == 0x200d) {
      joined = true;
    } else if (mark) {
      // A combining mark turns a plain letter into one non-ASCII character.
      if (out.isNotEmpty()) out = out.dropLastCharacters(1) + "?";
    } else if (joined) {
      joined = false;
    } else {
      out += juce::String::charToString(c >= 0x20 && c <= 0x7e ? c : juce::juce_wchar('?'));
    }
  }
  return out;
}

}  // namespace vsx7::ui
