#include "physical_keys.h"

#include <cstddef>
#include <cstdint>

// No JUCE header here: the system headers below define macros that clash with it.
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <Carbon/Carbon.h>
#elif defined(__linux__)
#include <X11/XKBlib.h>
#include <dlfcn.h>
#endif

namespace vsx7::ui {

namespace {

struct Position {
  char us;
  int code;  // Windows: scan code; macOS: virtual key code; Linux: evdev code (X11 key code - 8)
};

#if defined(__APPLE__)
constexpr Position kPositions[] = {
    {'a', 0},  {'s', 1},  {'d', 2},  {'f', 3},  {'h', 4},  {'g', 5},   {'z', 6},   {'x', 7},  {'c', 8},
    {'v', 9},  {'b', 11}, {'q', 12}, {'w', 13}, {'e', 14}, {'r', 15},  {'y', 16},  {'t', 17}, {'1', 18},
    {'2', 19}, {'3', 20}, {'4', 21}, {'6', 22}, {'5', 23}, {'9', 25},  {'7', 26},  {'8', 28}, {'0', 29},
    {'o', 31}, {'u', 32}, {'i', 34}, {'p', 35}, {'l', 37}, {'j', 38},  {'\'', 39}, {'k', 40}, {';', 41},
    {',', 43}, {'n', 45}, {'m', 46}};
#else
// Windows scan codes (set 1) and Linux evdev codes are the same numbers for these keys.
constexpr Position kPositions[] = {
    {'1', 2},  {'2', 3},  {'3', 4},  {'4', 5},  {'5', 6},  {'6', 7},  {'7', 8},   {'8', 9},   {'9', 10},
    {'0', 11}, {'q', 16}, {'w', 17}, {'e', 18}, {'r', 19}, {'t', 20}, {'y', 21},  {'u', 22},  {'i', 23},
    {'o', 24}, {'p', 25}, {'a', 30}, {'s', 31}, {'d', 32}, {'f', 33}, {'g', 34},  {'h', 35},  {'j', 36},
    {'k', 37}, {'l', 38}, {';', 39}, {'\'', 40}, {'z', 44}, {'x', 45}, {'c', 46}, {'v', 47},  {'b', 48},
    {'n', 49}, {'m', 50}, {',', 51}};
#endif

int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : (c >= 0xC0 && c <= 0xDE && c != 0xD7 ? c + 32 : c); }

// The US layout, for systems whose layout cannot be read.
void addUsLayout(std::map<int, char>& map) {
  constexpr char shifted[][2] = {{'1', '!'}, {'2', '@'}, {'3', '#'}, {'4', '$'}, {'5', '%'},  {'6', '^'}, {'7', '&'},
                                 {'8', '*'}, {'9', '('}, {'0', ')'}, {';', ':'}, {'\'', '"'}, {',', '<'}};
  for (const auto& p : kPositions) map.emplace(p.us, p.us);
  for (const auto& s : shifted) map.emplace(s[1], s[0]);
}

}  // namespace

void PhysicalKeys::refresh() {
  std::map<int, char> map;
  // Unshifted characters first: they win when a layout has a character twice.
  const auto add = [&map](int character, char us) {
    if (character > 0x20) map.emplace(lower(character), us);
  };
#if defined(_WIN32)
  const HKL layout = GetKeyboardLayout(0);
  for (const auto& p : kPositions) {
    const UINT vk = MapVirtualKeyExW(static_cast<UINT>(p.code), MAPVK_VSC_TO_VK, layout);
    if (vk != 0) add(static_cast<int>(MapVirtualKeyExW(vk, MAPVK_VK_TO_CHAR, layout) & 0xFFFF), p.us);
  }
#elif defined(__APPLE__)
  if (TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource()) {
    const auto* data = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData));
    if (data != nullptr) {
      const auto* layout = reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(data));
      for (const UInt32 modifiers : {UInt32(0), UInt32(shiftKey >> 8)})
        for (const auto& p : kPositions) {
          UInt32 deadKeys = 0;
          UniChar text[4] = {};
          UniCharCount length = 0;
          if (UCKeyTranslate(layout, static_cast<UInt16>(p.code), kUCKeyActionDown, modifiers, LMGetKbdType(),
                             kUCKeyTranslateNoDeadKeysMask, &deadKeys, 4, &length, text) == noErr &&
              length == 1)
            add(text[0], p.us);
        }
    }
    CFRelease(source);
  }
#elif defined(__linux__)
  // Loaded at run time, like JUCE does: the plugin has no link dependency on X11.
  if (void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL)) {
    const auto open = reinterpret_cast<decltype(&XOpenDisplay)>(dlsym(lib, "XOpenDisplay"));
    const auto close = reinterpret_cast<decltype(&XCloseDisplay)>(dlsym(lib, "XCloseDisplay"));
    const auto keysym = reinterpret_cast<decltype(&XkbKeycodeToKeysym)>(dlsym(lib, "XkbKeycodeToKeysym"));
    const auto state = reinterpret_cast<decltype(&XkbGetState)>(dlsym(lib, "XkbGetState"));
    if (open != nullptr && close != nullptr && keysym != nullptr && state != nullptr)
      if (Display* display = open(nullptr)) {
        XkbStateRec now{};
        const int group = state(display, XkbUseCoreKbd, &now) == 0 ? now.group : 0;
        for (const int level : {0, 1})
          for (const auto& p : kPositions) {
            const unsigned long sym = keysym(display, static_cast<KeyCode>(p.code + 8), group, level);
            if (sym < 0x100) add(static_cast<int>(sym), p.us);  // Latin-1 key symbols are their characters
            if ((sym & 0xFF000000UL) == 0x01000000UL) add(static_cast<int>(sym & 0xFFFFFFUL), p.us);
          }
        close(display);
      }
    dlclose(lib);
  }
#endif
  if (map.size() < 20) {  // no layout, or one without Latin letters
    map.clear();
    addUsLayout(map);
  }
  byCharacter_ = std::move(map);
}

char PhysicalKeys::usKey(int character) const {
  const auto it = byCharacter_.find(lower(character));
  return it == byCharacter_.end() ? char(0) : it->second;
}

}  // namespace vsx7::ui
