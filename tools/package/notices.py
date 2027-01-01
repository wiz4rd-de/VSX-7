#!/usr/bin/env python3
"""Writes NOTICES.txt for a VSX-7 binary distribution (D-PL17).

The file holds VSX-7's own licence and the licence text of every third-party
component compiled into the plugin and standalone builds: the components in
docs/LICENSES.md, plus the code that JUCE vendors in the modules VSX-7 links.
That JUCE list comes from JUCE's own SPDX inventory (JUCE.spdx.json in the JUCE
checkout that the build tree uses)
and the module dependency closure, so it follows JUCE updates by itself; the
script fails when it cannot find a licence file, rather than ship an
incomplete notice.

    python3 tools/package/notices.py <build-dir> --out NOTICES.txt
    python3 tools/package/notices.py <build-dir> --install <build-dir>/plugins/VSX-7/VSX-7_artefacts/Release

--install writes NOTICES.txt into each built bundle (app, VST3, AU, LV2) or next to
the standalone executable, before signing, so the notice travels with every
binary however it is distributed.
"""

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Set by locate_dependencies().
JUCE = Path()
CORE = Path()

# Vendored JUCE packages inside linked modules that are not compiled into VSX-7.
NOT_COMPILED = {
    "ASIO SDK": "JUCE_ASIO is off",
    "Oboe": "Android only",
    "AAX SDK": "VSX-7 builds no AAX",
    "lilv": "plugin hosting is off",
    "serd": "plugin hosting is off",
    "sord": "plugin hosting is off",
    "sratom": "plugin hosting is off",
    "pslextensions": "plugin hosting is off",
}

LICENCE_NAMES = ["LICENSE", "LICENSE.txt", "LICENSE.md", "COPYING", "COPYING.txt"]

RULE = "-" * 79


def fail(msg: str) -> None:
    print(f"notices: {msg}", file=sys.stderr)
    sys.exit(1)


def read(path: Path) -> str:
    if not path.is_file():
        fail(f"missing licence file {path.relative_to(ROOT) if path.is_relative_to(ROOT) else path}")
    return path.read_text(encoding="utf-8", errors="replace").strip()


def vsx7_version() -> str:
    m = re.search(r"project\(VSX7 VERSION ([0-9.]+)", (ROOT / "CMakeLists.txt").read_text())
    return m.group(1) if m else "unknown"


def juce_version() -> str:
    m = re.search(r"project\(JUCE VERSION ([0-9.]+)", (JUCE / "CMakeLists.txt").read_text())
    return m.group(1) if m else "unknown"


def locate_dependencies(build: Path) -> None:
    """The checkouts that the build tree was configured with."""
    global JUCE, CORE
    cache = build / "CMakeCache.txt"
    if not cache.is_file():
        fail(f"{build} is not a configured build directory")
    entries = dict(re.findall(r"^([A-Za-z0-9_.-]+):[A-Z]+=(.*)$", cache.read_text(errors="replace"), re.M))
    JUCE = Path(entries.get("JUCE_SOURCE_DIR", ""))
    CORE = Path(entries.get("TEMPLATE_CORE_SOURCE_DIR") or entries.get("FETCHCONTENT_SOURCE_DIR_AUDIOPLUGINSCORE", ""))
    for name, path in (("JUCE", JUCE), ("AudioPluginsCore", CORE)):
        if not (path / "CMakeLists.txt").is_file():
            fail(f"{cache} does not say where {name} is")


def linked_modules() -> set:
    text = (CORE / "cmake" / "AddTemplatePlugin.cmake").read_text()
    start = {m for m in re.findall(r"juce::(juce_[a-z0-9_]+)", text) if not m.startswith("juce_recommended")}
    start.add("juce_audio_plugin_client")  # the format wrappers
    seen, todo = set(), sorted(start)
    while todo:
        mod = todo.pop()
        if mod in seen:
            continue
        header = JUCE / "modules" / mod / f"{mod}.h"
        if not header.is_file():
            fail(f"JUCE module header not found: {header}")
        seen.add(mod)
        m = re.search(r"^\s*dependencies:(.*)$", header.read_text(errors="replace"), re.M)
        if m:
            todo += [d for d in re.split(r"[\s,]+", m.group(1).strip()) if d]
    return seen


def licence_file(directory: Path) -> Path:
    for name in LICENCE_NAMES:
        if (directory / name).is_file():
            return directory / name
    for f in sorted(directory.iterdir()):
        if f.is_file() and re.search(r"licen[cs]e", f.name, re.I):
            return f
    if (directory / "README").is_file():  # the IJG terms live in jpglib/README
        return directory / "README"
    fail(f"no licence file in {directory}")


def juce_vendored(modules: set) -> list:
    spdx = json.loads((JUCE / "JUCE.spdx.json").read_text())
    out = []
    for p in spdx["packages"]:
        m = re.match(r"Vendored at (modules/(juce_[a-z0-9_]+)\S*) in the JUCE source tree", p.get("sourceInfo", ""))
        if not m or m.group(2) not in modules or p["name"] in NOT_COMPILED:
            continue
        if "LicenseRef-JUCE-Commercial" in p.get("licenseConcluded", ""):
            continue  # JUCE's own code (e.g. @juce-framework/webview): the JUCE section covers it
        directory = JUCE / m.group(1)
        if not directory.is_dir():
            # a single vendored file (e.g. a header): its licence is in the file itself
            fail(f"{p['name']}: {m.group(1)} is not a directory; add it to the script")
        out.append((p["name"], p.get("versionInfo", ""), p.get("licenseConcluded", ""), licence_file(directory)))
    return out


def section(title: str, licence: str, body: str) -> str:
    return f"{RULE}\n{title}\nLicence: {licence}\n{RULE}\n\n{body}\n\n"


def build() -> str:
    msfa = ROOT / "core" / "fm" / "third_party" / "msfa"
    fonts = ROOT / "plugins" / "VSX-7" / "resources"
    parts = [
        f"VSX-7 {vsx7_version()}: licence notices\n\n"
        "VSX-7's own code is released under the MIT License (first section).\n"
        "The other sections are the third-party components compiled into this\n"
        "build, each under its own licence, which the MIT License does not cover.\n"
        "docs/LICENSES.md in the source repository lists them by use.\n\n",
        section("VSX-7", "MIT", read(ROOT / "LICENSE")),
        section(
            f"JUCE {juce_version()}",
            "JUCE 9 End User Licence Agreement (Starter)",
            "VSX-7 uses the JUCE framework under the JUCE 9 End User Licence Agreement,\n"
            "https://juce.com/legal/juce-9-licence/. JUCE is not covered by the MIT\n"
            "License above. Code that JUCE vendors follows under its own licences.",
        ),
    ]
    for name, version, lic, path in juce_vendored(linked_modules()):
        parts.append(section(f"{name} {version} (vendored by JUCE)", lic, read(path)))
    parts += [
        section("MSFA (Music Synthesizer for Android, via Dexed)", "Apache-2.0",
                read(msfa / "NOTICE") + "\n\n" + read(msfa / "LICENSE-2.0.txt")),
        section("r8brain-free-src", "MIT", read(ROOT / "third_party" / "r8brain" / "LICENSE")),
        section("AudioPluginsCore", "MIT", read(CORE / "LICENSE")),
        section("Barlow Condensed", "SIL OFL 1.1", read(fonts / "OFL-BarlowCondensed.txt")),
        section("Oswald", "SIL OFL 1.1", read(fonts / "OFL-Oswald.txt")),
    ]
    return "".join(parts).rstrip() + "\n"


def install(text: str, artefacts: Path) -> None:
    targets = []
    for bundle in ("Standalone/VSX-7.app", "VST3/VSX-7.vst3", "AU/VSX-7.component"):
        if (artefacts / bundle).is_dir():
            targets.append(artefacts / bundle / "Contents" / "Resources")
    if (artefacts / "LV2" / "VSX-7.lv2").is_dir():
        targets.append(artefacts / "LV2" / "VSX-7.lv2")
    if not (artefacts / "Standalone" / "VSX-7.app").exists() and (artefacts / "Standalone").is_dir():
        targets.append(artefacts / "Standalone")  # Windows/Linux: next to the executable
    if not targets:
        fail(f"no VSX-7 bundles under {artefacts}")
    for t in targets:
        t.mkdir(parents=True, exist_ok=True)
        (t / "NOTICES.txt").write_text(text, encoding="utf-8")
        print(f"notices: wrote {t / 'NOTICES.txt'}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("build", type=Path, help="configured build directory of the plugins")
    ap.add_argument("--out", type=Path, help="write NOTICES.txt to this path")
    ap.add_argument("--install", type=Path, help="VSX-7_artefacts/<config> directory to install NOTICES.txt into")
    args = ap.parse_args()
    if not args.out and not args.install:
        ap.error("give --out and/or --install")
    locate_dependencies(args.build)
    text = build()
    if args.out:
        args.out.write_text(text, encoding="utf-8")
        print(f"notices: wrote {args.out}")
    if args.install:
        install(text, args.install)
    return 0


if __name__ == "__main__":
    sys.exit(main())
