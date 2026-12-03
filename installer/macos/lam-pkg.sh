#!/bin/bash
# SPDX-FileCopyrightText: 2026 Ujudhammo
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Dựng bộ cài .pkg từ Sampajanna.app đã macdeployqt.
#   installer/macos/lam-pkg.sh <Sampajanna.app> <phiên bản> <tệp .pkg ra>
set -euo pipefail
APP="$1"; VER="$2"; OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"; ROOT="$HERE/../.."
WORK="$(mktemp -d)"
mkdir -p "$WORK/root" "$WORK/pkgs" "$WORK/res"
cp -R "$APP" "$WORK/root/Sampajanna.app"

# Không cho trình cài dời ứng dụng sang chỗ khác khi máy có bản sao cùng mã.
pkgbuild --analyze --root "$WORK/root" "$WORK/comp.plist"
plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/comp.plist"
pkgbuild --root "$WORK/root" --component-plist "$WORK/comp.plist" --install-location /Applications \
  --identifier org.dhammaware.sampajanna --version "$VER" "$WORK/pkgs/sampajanna-app.pkg"

cp -R "$HERE/res/." "$WORK/res/"
for l in en.lproj vi.lproj; do cp "$ROOT/LICENSE" "$WORK/res/$l/license.txt"; done
sed "s/SJ_VERSION/$VER/" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK/pkgs" "$OUT"
rm -rf "$WORK"
echo "Đã dựng: $OUT"
