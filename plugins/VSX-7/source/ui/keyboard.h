// Computer keyboard (R-K1, R-K2): the C++ counterpart of ui/src/keyboard.ts. Keys are named by
// their US character (PhysicalKeys), Space by ' ', F9 by kF9.
#pragma once

#include <functional>
#include <map>
#include <vector>

namespace vsx7::ui {

class ComputerKeyboard {
 public:
  static constexpr char kF9 = 1;

  struct Output {
    std::function<void(int note, int velocity)> noteOn;
    std::function<void(int note)> noteOff;
    std::function<void(int cc, int value)> controller;
    std::function<void(int value)> bend;
    std::function<void(bool on)> playToggled;  // by M or F9
  };

  explicit ComputerKeyboard(Output out) : out_(std::move(out)) {}

  // True when the key was captured. `digitsAreEntry`: a numeric control has the focus and digits
  // start typed entry (R-U1).
  bool keyDown(char key, bool repeat, bool digitsAreEntry);
  void keyUp(char key);
  void releaseAll();
  void setPlay(bool on);
  bool play() const { return play_; }
  int base() const { return base_; }
  int velocity() const { return velocity_; }

  static bool isMapped(char key);

 private:
  Output out_;
  bool play_ = false;
  int base_ = 60;
  int velocity_ = 100;
  bool sustain_ = false;
  std::map<char, int> held_;  // key -> note stored at key-down
  std::vector<char> bendKeys_;
};

}  // namespace vsx7::ui
