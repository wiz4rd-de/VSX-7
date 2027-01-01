// What the editor shows: the C++ counterpart of ui/src/store.svelte.ts. It applies the event batches
// of docs/PROTOCOL.md; display strings always come from the core.
#pragma once

#include <array>
#include <string>

#include <juce_core/juce_core.h>

#include "bridge.h"
#include "vsx7/params.h"
#include "vsx7/vsx7.h"

namespace vsx7::ui {

enum class DumpWait { Idle, Waiting, NoReply };

struct Model {
  Model();

  bool ready = false;  // values show only after the first `snapshotEnd`
  std::array<int, params::kVoiceParams> param{};
  std::array<juce::String, params::kVoiceParams> paramText;
  std::array<int, params::kFnLast + 1> func{};  // 64..77
  std::array<juce::String, params::kFnLast + 1> funcText;
  std::array<int, size_t(Global::Count)> global{};
  std::array<juce::String, size_t(Global::Count)> globalText;
  std::array<int, size_t(SettingId::Count)> setting{};
  bool keyboardPlayKnown = false;

  struct {
    std::string line[2];
    int row = 0, col = 0;
    bool cursor = false, lit = true;
  } lcd;
  struct {
    int value = 0;
    bool dot = false;
  } led;
  struct {
    unsigned numbered = 0, mode = 0, blink = 0;
  } lamps;
  struct {
    bool comparing = false, edited = false;
  } panel;
  double dataEntry = 0;
  int bend = 8192, mod = 0;
  std::array<std::array<juce::String, 32>, 2> names;  // names[bank][slot - 1]
  struct {
    bool present = false, changed = false;
    juce::String name;
  } cartridge;
  struct {
    int srcBank = 0, srcSlot = 1;
    bool edited = false;
  } memory;
  std::array<juce::String, 7> opFreq;  // 1..6
  juce::String lfoHz;
  std::array<double, 6> meter;  // dBFS, OP1..OP6
  struct {
    bool standalone = false;
    bool midiOut = true;
  } env;

  juce::String bankNotice;    // 4 s, bank manager status line
  juce::String importName;    // pending bank file (F-12.1); empty: none
  DumpWait dumpWait = DumpWait::Idle;
  juce::String saveError;     // settings status line (F-15)
  bool blinkOn = true;        // 400 ms phase of the LCD cursor and the blinking lamps

  void apply(const std::string& jsonEvents);
  void tick(juce::uint32 nowMs);  // blink phase, end of notices and of the wait for a dump
  void startDumpWait();
  juce::String voiceName() const;  // edit buffer, 10 characters

  int get(Global g) const { return global[size_t(g)]; }
  int get(SettingId s) const { return setting[size_t(s)]; }

 private:
  void applyOne(const bridge::Json& e);
  void showBankNotice(const juce::String& text);

  juce::uint32 now_ = 0;
  juce::uint32 noticeEnd_ = 0;
  juce::uint32 dumpEnd_ = 0;
};

// F-4.5: 10 characters of 0x20..0x7E; every other character becomes '?'.
juce::String sanitiseName(const juce::String& text);

}  // namespace vsx7::ui
