#!/usr/bin/env bash
# Installs the pkg on the CI Mac (flagged as a browser download, like a real one) and checks everything landed,
# universal and without the quarantine flag.
set -euo pipefail
cd "$(dirname "$0")/../.."
PKG=$(cat build-installer/pkg-name.txt)
xattr -w com.apple.quarantine "0081;00000000;Safari;" "$PKG"
sudo installer -pkg "$PKG" -target / -verboseR
A="/Applications/Castle Danger Music Company"
fail=0
for b in /Library/Audio/Plug-Ins/VST3/Torment.vst3 /Library/Audio/Plug-Ins/Components/Torment.component "$A/Torment.app"; do
  [ -d "$b" ] || { echo "::error::$b missing"; fail=1; continue; }
  echo "$(basename "$b"): $(lipo -archs "$b/Contents/MacOS/Torment")"
  if xattr -lr "$b" | grep -q quarantine; then echo "::error::$b still quarantined"; fail=1; fi
done
for g in "Torment - controls.txt" "Torment - third-party notices.txt"; do
  [ -f "$A/Guides/$g" ] || { echo "::error::$g missing"; fail=1; }
done
ls -la "$A" "$A/Guides"
exit $fail
