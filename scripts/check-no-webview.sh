#!/usr/bin/env bash
# Fails when a desktop binary links or loads a web engine (WebKitGTK, GTK; D-PL8).
#   scripts/check-no-webview.sh <binary>...
set -euo pipefail
status=0
for binary in "$@"; do
    if grep -aqiE 'libwebkit2gtk|libjavascriptcoregtk|libgtk-3' "$binary"; then
        echo "web view reference in $binary" >&2
        status=1
    fi
done
exit $status
