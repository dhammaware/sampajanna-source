#!/bin/bash
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Go Sampajanna tren macOS (dac ta 05 muc 6.4). Chi xoa dung cac duong dan duoi day, khong ky tu dai dien,
# khong xoa thu muc cha (DhammaWare dung chung voi ung dung khac).
#
#   uninstall.sh                  mo qua "Uninstall Sampajanna.app": hoi, roi go (quyen quan tri qua hop xac thuc cua he dieu hanh)
#   uninstall.sh system [self]    phan can quyen quan tri: ung dung, to khai cu (ban truoc khong con dung), bien lai goi. "self" xoa cac bo go
#   uninstall.sh user keep|delete phan cua nguoi dung: LaunchAgent; "delete" xoa them du lieu va tep trang thai cu cua minh
set -u
APP="/Applications/Sampajanna.app"
UNINSTALLER="/Applications/Uninstall Sampajanna.app"
MEMBER="/Library/Application Support/DhammaWare/members/sampajanna.json"
AGENT_NAME="org.dhammaware.sampajanna.plist"
DATA_REL="Library/Application Support/DhammaWare/sampajanna"
STATUS_REL="Library/Application Support/DhammaWare/trang-thai/sampajanna.json"

do_system() {
  pkill -x Sampajanna 2>/dev/null || true
  sleep 1
  rm -rf "$APP"
  rm -f "$MEMBER"
  for id in org.dhammaware.sampajanna org.dhammaware.sampajanna.hub-member org.dhammaware.sampajanna.uninstaller; do
    pkgutil --forget "$id" >/dev/null 2>&1 || true
  done
  if [ "${1:-}" = "self" ]; then rm -rf "$UNINSTALLER"; fi
}

do_user() {
  rm -f "$HOME/Library/LaunchAgents/$AGENT_NAME"
  if [ "${1:-keep}" = "delete" ]; then
    rm -rf "$HOME/$DATA_REL"
    rm -f "$HOME/$STATUS_REL"
  fi
}

case "${1:-}" in
  system) do_system "${2:-}"; exit 0 ;;
  user)   do_user "${2:-keep}"; exit 0 ;;
esac

# --- Che do mo bang chuot ---
LANG_VI=0
case "$(defaults read -g AppleLanguages 2>/dev/null | tr -d ' \n()"')" in vi*) LANG_VI=1 ;; esac
if [ "$LANG_VI" = 1 ]; then
  T_TITLE="Gỡ Sampajañña"
  T_ASK="Gỡ Sampajañña khỏi máy này?"
  T_DATA="Xoá cả dữ liệu (lịch sử pin, cảnh báo, cấu hình)? Mặc định là giữ lại."
  T_GO="Gỡ"; T_CANCEL="Huỷ"; T_KEEP="Giữ dữ liệu"; T_DEL="Xoá dữ liệu"
  T_DONE="Đã gỡ Sampajañña."; T_FAIL="Chưa gỡ được. Có thể bạn đã huỷ hộp xác thực."
else
  T_TITLE="Uninstall Sampajañña"
  T_ASK="Remove Sampajañña from this computer?"
  T_DATA="Also delete data (battery history, alerts, settings)? The default is to keep it."
  T_GO="Uninstall"; T_CANCEL="Cancel"; T_KEEP="Keep data"; T_DEL="Delete data"
  T_DONE="Sampajañña has been removed."; T_FAIL="Could not uninstall. You may have cancelled the authentication prompt."
fi
ask() { osascript -e "tell application \"System Events\" to activate" -e "tell application \"System Events\" to display dialog \"$1\" with title \"$T_TITLE\" buttons {\"$2\", \"$3\"} default button \"$3\" cancel button \"$2\"" >/dev/null 2>&1; }
ask "$T_ASK" "$T_CANCEL" "$T_GO" || exit 0
MODE=keep
# Hai nut: nut mac dinh la Giu du lieu. Tra loi "Xoa du lieu" moi xoa.
if osascript -e "tell application \"System Events\" to activate" -e "tell application \"System Events\" to display dialog \"$T_DATA\" with title \"$T_TITLE\" buttons {\"$T_DEL\", \"$T_KEEP\"} default button \"$T_KEEP\"" 2>/dev/null | grep -q "button returned:$T_DEL"; then MODE=delete; fi
SELF="$0"
do_user "$MODE"
if osascript -e "do shell script \"'/bin/bash' '$SELF' system self\" with administrator privileges" >/dev/null 2>&1; then
  osascript -e "tell application \"System Events\" to display dialog \"$T_DONE\" with title \"$T_TITLE\" buttons {\"OK\"} default button \"OK\"" >/dev/null 2>&1
else
  osascript -e "tell application \"System Events\" to display dialog \"$T_FAIL\" with title \"$T_TITLE\" buttons {\"OK\"} default button \"OK\" with icon caution" >/dev/null 2>&1
fi
