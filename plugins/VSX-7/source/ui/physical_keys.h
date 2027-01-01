// Key positions for the computer keyboard (R-K1). JUCE reports the character of a key, which
// depends on the keyboard layout; the note keys are defined by position.
#pragma once

#include <map>

namespace vsx7::ui {

// The character a position has on a US keyboard ('a'..'z', '0'..'9', ';', '\'', ',').
class PhysicalKeys {
 public:
  PhysicalKeys() { refresh(); }
  // Reads the current keyboard layout of the system (again).
  void refresh();
  // US character of the position that types `character` (shifted or not), or 0.
  char usKey(int character) const;

 private:
  std::map<int, char> byCharacter_;
};

}  // namespace vsx7::ui
