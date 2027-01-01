#!/bin/bash
# Packages the Linux build as VSX-7-<version>-Linux-x64.tar.gz (D-PL17).
# Usage: tools/package/linux.sh <artefacts-dir> <version> <out-dir>
#   <artefacts-dir> is plugins/VSX-7/VSX-7_artefacts/Release in the build tree, after
#   tools/package/notices.py --install.
set -euo pipefail
art="${1:?usage: linux.sh <artefacts-dir> <version> <out-dir>}"
version="${2:?version}"
out="${3:?out dir}"
name="VSX-7-$version-Linux-x64"
for p in "$art/Standalone/VSX-7" "$art/Standalone/NOTICES.txt" "$art/VST3/VSX-7.vst3/Contents/Resources/NOTICES.txt" "$art/LV2/VSX-7.lv2/NOTICES.txt"; do
  [[ -e "$p" ]] || { echo "linux.sh: missing $p (build, then run tools/package/notices.py --install)" >&2; exit 1; }
done
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/$name" "$out"
cp "$art/Standalone/VSX-7" "$art/Standalone/NOTICES.txt" "$work/$name/"
cp -R "$art/VST3/VSX-7.vst3" "$art/LV2/VSX-7.lv2" "$work/$name/"
cat > "$work/$name/INSTALL.txt" <<EOF
VSX-7 $version for Linux x64

Built and tested on Ubuntu 24.04. Other distributions need glibc 2.39 and
libstdc++ from GCC 13 or newer. A desktop installation has everything else.

Standalone app: run ./VSX-7
VST3 plugin:    copy VSX-7.vst3 into ~/.vst3 (for you) or /usr/lib/vst3 (for everyone)
    mkdir -p ~/.vst3 && cp -R VSX-7.vst3 ~/.vst3/
LV2 plugin:     copy VSX-7.lv2 into ~/.lv2 (for you) or /usr/lib/lv2 (for everyone)
    mkdir -p ~/.lv2 && cp -R VSX-7.lv2 ~/.lv2/

NOTICES.txt holds the licences of VSX-7 and of the third-party code built into it.
https://github.com/wiz4rd-de/VSX-7
EOF
owner=()
tar --version 2>/dev/null | grep -q GNU && owner=(--owner=0 --group=0)
tar -C "$work" ${owner[@]+"${owner[@]}"} -czf "$out/$name.tar.gz" "$name"
echo "linux.sh: wrote $out/$name.tar.gz"
