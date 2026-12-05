#!/bin/bash
# SPDX-FileCopyrightText: 2026 Ujudhammo
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Dựng bộ cài .pkg từ Sampajanna.app đã macdeployqt.
#   installer/macos/lam-pkg.sh <Sampajanna.app> <phiên bản> <tệp .pkg ra>
set -euo pipefail
APP="$1"; VER="$2"; OUT="$3"
PROBE="${4:-}"   # sj_probe đã dựng: sinh tờ khai Hub. Không có thì bộ cài không có tờ khai.
HERE="$(cd "$(dirname "$0")" && pwd)"; ROOT="$HERE/../.."
WORK="$(mktemp -d)"
mkdir -p "$WORK/root" "$WORK/pkgs" "$WORK/res"
cp -R "$APP" "$WORK/root/Sampajanna.app"

# Không cho trình cài dời ứng dụng sang chỗ khác khi máy có bản sao cùng mã.
pkgbuild --analyze --root "$WORK/root" "$WORK/comp.plist"
plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/comp.plist"
pkgbuild --root "$WORK/root" --component-plist "$WORK/comp.plist" --install-location /Applications \
  --identifier org.dhammaware.sampajanna --version "$VER" "$WORK/pkgs/sampajanna-app.pkg"

# Tờ khai Hub: một thành phần ẩn, luôn chọn, đặt tờ khai vào thư mục chung của hệ (đặc tả 05 mục 6.2).
HUBDIR="/Library/Application Support/DhammaWare/members"
if [ -n "$PROBE" ]; then
  mkdir -p "$WORK/member"
  "$PROBE" --to-khai "$VER" "/Applications/Sampajanna.app/Contents/MacOS/Sampajanna" > "$WORK/member/sampajanna.json"
  pkgbuild --root "$WORK/member" --install-location "$HUBDIR" \
    --identifier org.dhammaware.sampajanna.hub-member --version "$VER" "$WORK/pkgs/sampajanna-hub.pkg"
  HUB=1
else
  HUB=0
fi

cp -R "$HERE/res/." "$WORK/res/"
for l in en.lproj vi.lproj; do cp "$ROOT/LICENSE" "$WORK/res/$l/license.txt"; done
sed "s/SJ_VERSION/$VER/" "$HERE/distribution.xml" > "$WORK/distribution.xml"
if [ "$HUB" = 0 ]; then
  # Không có tờ khai: bỏ dòng và thành phần của Hub khỏi bản phân phối.
  sed -i.bak -e '/hub-member/d' -e '/choice="hub"/d' "$WORK/distribution.xml"
  sed -i.bak -e '/<choice id="hub"/,/<\/choice>/d' "$WORK/distribution.xml"
fi
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK/pkgs" "$OUT"
rm -rf "$WORK"
echo "Đã dựng: $OUT"
