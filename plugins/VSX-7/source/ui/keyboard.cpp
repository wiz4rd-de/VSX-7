#include "keyboard.h"

#include <algorithm>
#include <cstring>

namespace vsx7::ui {

namespace {

constexpr char kNoteKeys[] = "awsedftgyhujkolp;'";  // semitones 0..17 above the base
constexpr char kModKeys[] = "345678";
constexpr int kModValues[] = {0, 25, 51, 76, 102, 127};
constexpr int kBendDown = 0, kBendCentre = 8192, kBendUp = 16383;

int indexIn(const char* keys, char key) {
  const char* p = key != 0 ? std::strchr(keys, key) : nullptr;
  return p != nullptr ? int(p - keys) : -1;
}

int bendOf(char key) { return key == '1' ? kBendDown : kBendUp; }

}  // namespace

bool ComputerKeyboard::isMapped(char key) {
  return indexIn(kNoteKeys, key) >= 0 || indexIn(kModKeys, key) >= 0 || indexIn("zxcv 12m", key) >= 0 || key == kF9;
}

bool ComputerKeyboard::keyDown(char key, bool repeat, bool digitsAreEntry) {
  if (key == 'm' || key == kF9) {
    if (!repeat) {
      setPlay(!play_);
      out_.playToggled(play_);
    }
    return true;
  }
  if (!play_ || !isMapped(key)) return false;
  if (digitsAreEntry && key >= '0' && key <= '9') return false;
  if (repeat) return true;

  if (const int semitone = indexIn(kNoteKeys, key); semitone >= 0) {
    const int note = base_ + semitone;
    if (held_.count(key) != 0 || note > 127) return true;
    held_[key] = note;
    out_.noteOn(note, velocity_);
    return true;
  }
  if (const int mod = indexIn(kModKeys, key); mod >= 0) {
    out_.controller(1, kModValues[mod]);
    return true;
  }
  switch (key) {
    case 'z': base_ = std::clamp(base_ - 12, 0, 108); break;
    case 'x': base_ = std::clamp(base_ + 12, 0, 108); break;
    case 'c': velocity_ = std::clamp(velocity_ - 20, 1, 127); break;
    case 'v': velocity_ = std::clamp(velocity_ + 20, 1, 127); break;
    case ' ':
      if (!sustain_) {
        sustain_ = true;
        out_.controller(64, 127);
      }
      break;
    case '1':
    case '2':
      if (std::find(bendKeys_.begin(), bendKeys_.end(), key) == bendKeys_.end()) bendKeys_.push_back(key);
      out_.bend(bendOf(key));
      break;
    default: break;
  }
  return true;
}

void ComputerKeyboard::keyUp(char key) {
  if (const auto it = held_.find(key); it != held_.end()) {
    const int note = it->second;
    held_.erase(it);
    out_.noteOff(note);
  } else if (key == ' ' && sustain_) {
    sustain_ = false;
    out_.controller(64, 0);
  } else if (const auto b = std::find(bendKeys_.begin(), bendKeys_.end(), key); b != bendKeys_.end()) {
    bendKeys_.erase(b);
    out_.bend(bendKeys_.empty() ? kBendCentre : bendOf(bendKeys_.back()));
  }
}

void ComputerKeyboard::releaseAll() {
  for (const auto& h : held_) out_.noteOff(h.second);
  held_.clear();
  if (sustain_) {
    sustain_ = false;
    out_.controller(64, 0);
  }
  if (!bendKeys_.empty()) {
    bendKeys_.clear();
    out_.bend(kBendCentre);
  }
}

void ComputerKeyboard::setPlay(bool on) {
  if (on == play_) return;
  play_ = on;
  if (!on) releaseAll();
}

}  // namespace vsx7::ui
