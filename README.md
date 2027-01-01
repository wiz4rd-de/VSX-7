# VSX-7

A 6-operator FM synthesizer that reproduces the sound and front-panel workflow
of a first-generation 6-operator FM instrument — 32 buttons, a 16×2 LCD, a
2-digit LED, data entry, voice and bank SysEx — plus a "programmer" view that
shows every parameter at once. One C++17 engine (`vsx7_core`) runs in three
builds: a standalone app, a VST3/AU/LV2 plugin and a locally hosted web page. The
desktop builds draw their interface with JUCE and need no web view; the web page
is written in Svelte. The repository is built on
[AudioPluginsTemplate](https://github.com/wiz4rd-de/AudioPluginsTemplate). SPEC.md
is the product specification; DECISIONS.md records the choices made where it left
room.

## Install a release

[GitHub Releases](https://github.com/wiz4rd-de/VSX-7/releases) has packages for
macOS, Windows and Linux. They are **not code-signed**, so the operating
system warns the first time.

- **macOS 13 or later (Apple silicon and Intel):** open `VSX-7-<version>-macOS.pkg`.
  macOS refuses it the first time: open System Settings → Privacy & Security,
  click "Open Anyway" next to the message about the package, and confirm. It
  puts `VSX-7.app` into /Applications and the VST3 and AU plugins into
  /Library/Audio/Plug-Ins; "Customize" lets you leave parts out.
- **Windows 10 22H2 or later / Windows 11 (x64):** run
  `VSX-7-<version>-Windows-x64-Setup.exe`. If SmartScreen says "Windows protected
  your PC", choose "More info", then "Run anyway". It puts the app into
  Program Files\VSX-7 and the VST3 plugin into Common Files\VST3. The zip holds
  the same files to copy by hand.
- **Linux (Ubuntu 24.04, x64):** unpack `VSX-7-<version>-Linux-x64.tar.gz` and
  run `./VSX-7`. For the plugin, copy `VSX-7.vst3` into `~/.vst3` or `VSX-7.lv2`
  into `~/.lv2`. `INSTALL.txt` has the details.

`SHA256SUMS` lists the checksums. Every package carries `NOTICES.txt` with the
licences of VSX-7 and of the third-party code built into it.

### Coming from VDX 0.1.0

VSX-7 was called VDX in the 0.1.0 pre-release. The plugin identity and the state
format changed with the name (DECISIONS.md D-PL16):

- **Before updating:** export the banks and voices you want to keep as `.syx`
  files from the VDX bank manager, and load them into VSX-7 afterwards. VSX-7
  does not read VDX's saved state.
- DAW projects that use VDX do not find VSX-7 in its place. Add VSX-7 as a new
  plugin.
- The installers do not remove VDX. Uninstall it first. This matters most on
  Windows, where the VSX-7 installer otherwise reuses VDX's folder and uninstall
  entry and leaves the VDX files behind.

## Requirements

| Build | Tools |
| --- | --- |
| Desktop (all) | CMake ≥ 3.25, Ninja, a C++20 compiler (Xcode 15+, MSVC 2022, GCC 13), Git, Python 3 (tests) |
| Linux | Docker only, or on Ubuntu 24.04 the packages that `scripts/install-deps.sh` installs |
| Windows | Visual Studio 2022; run the commands in its Developer PowerShell |
| WebAssembly / web | Emscripten SDK 6.0.13 (`./emsdk install 6.0.13 && ./emsdk activate 6.0.13 && source ./emsdk_env.sh`), Node.js 26 |

The first configure downloads AudioPluginsCore, JUCE, Catch2 and pluginval, at the
versions pinned in `cmake/Versions.cmake`, into `.cache/deps/`.

## Desktop: configure, build, test

```sh
scripts/docker-build.sh                      # Linux: in the container that GitHub uses too
cmake --workflow --preset macos-release      # macOS (universal)
cmake --workflow --preset windows-release    # Windows
```

This configures, builds and runs every test in `build/<preset>/`: the core suite,
the plugin and its interface, pluginval (VST3, LV2), the licence checks and the
benchmark. On Linux the tests open a virtual screen by themselves. The single
steps are `cmake --preset <p>`, `cmake --build --preset <p>` and
`ctest --preset <p>`. `scripts/docker-build.sh linux-asan` runs the unit tests with ASan and UBSan.
CI and the release workflow call the same script, so a local Linux build matches
theirs. `cmake --workflow --preset linux-release` builds without the container.

Options: `VSX7_BUILD_PLUGIN` (default ON), `TEMPLATE_BUILD_TESTS` (default ON),
`TEMPLATE_COPY_PLUGIN_AFTER_BUILD` (default OFF: copies the plugins into your
plug-in folders), `VSX7_BUILD_WEB` (Emscripten only; use `web/build.sh`).

Artefacts are in `build/<preset>/plugins/VSX-7/VSX-7_artefacts/Release/{Standalone,VST3,AU,LV2}`.
On macOS, `scripts/validate-au-macos.sh build/macos-release` installs the AU and
runs `auval` on it. The standalone keeps its state in
`~/Library/Application Support/VSX-7/`, `%APPDATA%\VSX-7\` or `~/.config/VSX-7/`
(`VSX7_STATE_DIR` overrides it).

The core alone, without JUCE:

```sh
cmake -S . -B build/dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DVSX7_BUILD_PLUGIN=OFF
cmake --build build/dev --parallel
ctest --test-dir build/dev --output-on-failure
```

Useful targets: `vsx7_tests` (Catch2 core suite: `./build/dev/tests/vsx7_tests "[tier1]"`),
`VSX-7Tests` (plugin and interface), `vsx7_bench` (§9.1 benchmark).

## WebAssembly: core tests under Node

The same Catch2 binary, compiled with Emscripten and run with Node:

```sh
source <emsdk>/emsdk_env.sh
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DTEMPLATE_BUILD_TESTS=ON
cmake --build build-wasm --parallel
ctest --test-dir build-wasm --output-on-failure
node build-wasm/tools/bench/vsx7_bench.js
```

## Web page (`npm run web`)

```sh
source <emsdk>/emsdk_env.sh
web/build.sh                  # -> ui/public/vsx7.js + vsx7.wasm (Wasm Audio Worklets)
cd ui && npm ci
npm run web                   # Vite on http://localhost:5173 with COOP/COEP
```

Open http://localhost:5173 in Chrome or Edge (Web MIDI) or Safari 17+
(computer keyboard only), click or press a key to start. `npm run web` builds
the WASM module first when it is missing and `emcc` is available.

UI checks: `npm run check`, `npm test` (Vitest), `npm run contrast`,
`npm run build && npm run raster-check`, `npm run e2e` (Playwright, Chromium + WebKit).

## Repository layout

```
core/            vsx7_core: engine (core/fm), SysEx/state (core/sysex), front panel (core/panel), Instrument
bridge/          JSON UI protocol shared by the desktop editor and the WASM module (docs/PROTOCOL.md)
plugins/VSX-7/   JUCE processor, desktop interface (source/ui), standalone app, their tests
web/             worklet.cpp + build.sh (browser module)
ui/              Svelte 5 + TypeScript UI of the web page
tests/           Catch2 suites (tier1 engine, tier2 panel/data) and goldens
banks/           default bank sources (JSON) and banks/vsx7-default.syx
tools/           table generator, default-bank generator, licence check, benchmark, AC coverage, packaging
cmake/, docker/, scripts/, CMakePresets.json
                 from AudioPluginsTemplate, kept up to date by its sync workflow
docs/            LICENSES.md, STATE.md (state blob layout), PROTOCOL.md; from the template:
                 ADDING_A_PLUGIN.md, FIXED_DECISIONS.md, REALTIME_RULES.md (German)
```

`tools/fetch_banks.sh` downloads community banks into the git-ignored
`banks/external/` for local round-trip testing. `python3 tools/ac_coverage.py`
lists every acceptance criterion and the tests that cover it.

## Making a release

1. Set the new version in `CMakeLists.txt` (`project(VSX7 VERSION …)`) and
   `plugins/VSX-7/CMakeLists.txt` (`VERSION`), which the workflow checks, and in
   `ui/package.json`, `ui/package-lock.json` and SPEC.md §9.3. Merge that to `main`
   through a PR.
2. Run the Release workflow on `main`: Actions → Release → Run workflow, or
   `gh workflow run release.yml -f version=X.Y.Z` (add `-f prerelease=false`
   for a full release).
3. It builds the three platforms, packages them with `tools/package/`, checks
   the packaged plugins with pluginval and creates a draft release with the
   packages and `SHA256SUMS`. Check the draft, then publish it.

Signing runs only when the signing secrets exist (`tools/sign/`); without them
the packages are unsigned. DECISIONS.md D-PL16–D-PL21 describe the packages.

## Licences

VSX-7's own code is released under the [MIT License](LICENSE). Third-party
components keep their own licences; [docs/LICENSES.md](docs/LICENSES.md) lists
them. This includes the MSFA-derived engine files, which stay Apache-2.0 (see
`core/fm/third_party/msfa/NOTICE`).

JUCE is not covered by the MIT License. The build fetches it from the upstream
JUCE repository, and the plugin and standalone builds use it under the
JUCE 9 Starter licence. Anyone who builds or distributes those builds must use
JUCE under its own terms: one of the JUCE 9 EULA tiers, or the AGPLv3. The core
library, its Catch2 suite and the web build do not use JUCE.

No copyleft code is linked or shipped (`python3 tools/licence_check.py --self-test`).
