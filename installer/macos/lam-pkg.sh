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

# Bo go: "Uninstall Sampajanna.app" (lenh bash dong goi thanh ung dung, dac ta 05 muc 6.4). Cung cai vao /Applications;
# tu xoa chinh no khi go xong. Ky ad-hoc nhu ung dung chinh.
UN="$WORK/uninst/Uninstall Sampajanna.app"
mkdir -p "$UN/Contents/MacOS" "$UN/Contents/Resources"
cp "$HERE/uninstall.sh" "$UN/Contents/MacOS/uninstall"
chmod +x "$UN/Contents/MacOS/uninstall"
cp "$ROOT/res/logo/sampajanna.icns" "$UN/Contents/Resources/sampajanna.icns"
cat > "$UN/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Uninstall Sampajanna</string>
<key>CFBundleDisplayName</key><string>Uninstall Sampajanna</string>
<key>CFBundleIdentifier</key><string>org.dhammaware.sampajanna.uninstaller</string>
<key>CFBundleExecutable</key><string>uninstall</string>
<key>CFBundleIconFile</key><string>sampajanna.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$VER</string>
<key>CFBundleVersion</key><string>$VER</string>
<key>LSMinimumSystemVersion</key><string>10.13</string>
<key>LSUIElement</key><true/>
</dict></plist>
PLIST
codesign --force --deep --sign - "$UN"
mkdir -p "$WORK/uninst-root"
cp -R "$UN" "$WORK/uninst-root/"
pkgbuild --analyze --root "$WORK/uninst-root" "$WORK/comp-un.plist"
plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/comp-un.plist"
pkgbuild --root "$WORK/uninst-root" --component-plist "$WORK/comp-un.plist" --install-location /Applications \
  --identifier org.dhammaware.sampajanna.uninstaller --version "$VER" "$WORK/pkgs/sampajanna-uninstaller.pkg"

cp -R "$HERE/res/." "$WORK/res/"
# Ghi số phiên bản vào trang chào và trang kết thúc của bộ cài.
for f in "$WORK"/res/*.lproj/welcome.html "$WORK"/res/*.lproj/conclusion.html; do sed -i.bak "s/SJ_VERSION/$VER/g" "$f"; rm -f "$f.bak"; done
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
