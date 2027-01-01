# Licences

VSX-7 is a personal project owned by Marco Funk. Its own code is released under
the MIT License (`LICENSE` in the repository root). The third-party components
below keep their own licences and are not covered by it. Nothing under a copyleft licence
is linked into or shipped with VSX-7 (SPEC R-L1, R-L2); `tools/licence_check.py`
enforces it in CI (R-L3).

## Shipped components

| Component | Licence | Where | Notes |
| --- | --- | --- | --- |
| JUCE 9.0.7 | JUCE 9 Starter EULA (free while revenue/funding over the previous 12 months is at most $20,000; otherwise Indie or relicensing VSX-7, see SPEC R-L1) | fetched into `.cache/deps/` by AudioPluginsCore, unmodified | Standalone, VST3, AU and LV2 shells, desktop interface |
| AudioPluginsCore v2.0.0 | MIT | fetched into `.cache/deps/` | Build functions, test entry point |
| VST3 SDK | MIT | via JUCE | VST3 format |
| LV2 1.18.0 | ISC | via JUCE | LV2 format (Linux) |
| MSFA (Music Synthesizer for Android, as distributed in Dexed `source/msfa`, without `tuning.cc/.h`) | Apache-2.0, with NOTICE (`core/fm/third_party/msfa/NOTICE`) | `core/fm/third_party/msfa/`; derived files `core/fm/dx7tables.h`, `core/fm/lfo_pitchenv.h`, parts of `core/fm/engine.cpp` | Engine tables, Modern kernel, LFO, pitch EG, detune and portamento formulas |
| r8brain-free-src | MIT | `third_party/r8brain` | Resampler (Ooura FFT `fft4g.h`, same licence terms) |
| Svelte 5 | MIT | web page (`ui/dist`) | UI framework |
| clsx, esm-env | MIT | web page (`ui/dist`), via Svelte | Svelte runtime dependencies |
| Barlow Condensed (500, 600) | SIL OFL 1.1 | `ui/src/fonts` (woff2), `plugins/VSX-7/resources` (the same files as TrueType) | Legends and numbers |
| Oswald (500) | SIL OFL 1.1 | `ui/src/fonts` (woff2), `plugins/VSX-7/resources` (the same file as TrueType) | Wordmark |
| Inno Setup 6 | Inno Setup License | Windows installer (`VSX-7-*-Setup.exe`) | Installer runtime; only in release packages |

### Vendored by JUCE, compiled into the plugin and standalone

JUCE's SPDX inventory (`JUCE.spdx.json` in the JUCE checkout) lists these inside
the JUCE modules VSX-7 links. Release packages carry their licence texts in
`NOTICES.txt`, which `tools/package/notices.py` generates (D-PL19).

| Component | Licence |
| --- | --- |
| zlib | Zlib |
| HarfBuzz | MIT-Modern-Variant |
| SheenBidi | Apache-2.0 |
| LunaSVG, PlutoVG | MIT |
| libpng | libpng-2.0 |
| IJG jpeglib | IJG |
| libwebp | BSD-3-Clause |
| FLAC, libogg, libvorbis, Opus, opusfile, libopusenc | BSD-3-Clause |
| AudioUnitSDK (macOS AU only) | Apache-2.0 |

## Build and test tools (not shipped)

| Tool | Licence | Use |
| --- | --- | --- |
| CMake, Ninja | BSD-3-Clause / Apache-2.0 | Build |
| Emscripten | MIT / University of Illinois NCSA | WebAssembly build |
| Vite, Vitest, svelte-check, TypeScript | MIT / MIT / MIT / Apache-2.0 | UI build and unit tests |
| Playwright | Apache-2.0 | End-to-end tests |
| axe-core (via @axe-core/playwright) | MPL-2.0 | Accessibility test (AC-U5.1) |
| Catch2 v3.16.1 | BSL-1.0 | Native and WASM test runner (fetched into `.cache/deps/`, tests only) |
| pluginval | GPL-3.0 | Downloaded by the build into `.cache/deps/` as a separate executable; never in the repository, never linked |
| Dexed (oracle job only) | GPL-3.0 | Optional `tools/oracle` report; fetched and built into the git-ignored `tools/oracle/build/`, never linked or shipped |

## Reference material (no code copied)

hexter (GPL-2.0+) — measured numbers only. ajxs DX7 v1.8 ROM disassembly
(no licence; Yamaha firmware) — behaviour and short UI strings only.
