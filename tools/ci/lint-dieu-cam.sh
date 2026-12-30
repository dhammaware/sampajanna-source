#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Lint "điều cấm" của Sampajañña (docs: de-xuat/sampajanna/dac-ta-ky-thuat/06-kiem-thu.md mục 3.6).
# Dùng: tools/ci/lint-dieu-cam.sh [thư mục gốc]   (mặc định: gốc kho)
# Thoát 0 nếu sạch, 1 nếu có vi phạm. Chú thích // không bị tính. Ngoại lệ có lý do: tools/ci/lint-ngoai-le.txt.
set -u
ROOT="${1:-$(cd "$(dirname "$0")/../.." && pwd)}"
cd "$ROOT" || exit 2
NGOAI_LE="tools/ci/lint-ngoai-le.txt"
loi=0

# Liệt kê tệp mã trong các thư mục kiểm.
tep() { for d in "$@"; do [ -d "$d" ] && find "$d" -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' -o -name '*.mm' -o -name '*.m' \) ; done | sort; }

# In "tệp:dòng:nội dung" của các dòng khớp mẫu, sau khi bỏ chú thích //.
khop() { # $1 = mẫu ERE; các tham số còn lại = tệp
  local mau="$1"; shift
  local f
  for f in "$@"; do
    PAT="$mau" F="$f" awk '{ s=$0; pat=ENVIRON["PAT"]; f=ENVIRON["F"]; i=index(s,"//"); if (i>0) s=substr(s,1,i-1); if (s ~ pat) printf "%s:%d:%s\n", f, NR, $0 }' "$f"
  done
}

bao() { # $1 = mã quy tắc, $2 = lý do, $3 = các dòng vi phạm
  echo "LỖI [$1]: $2"; printf '%s\n' "$3" | sed 's/^/    /'; loi=1
}

# Ngoại lệ: dòng "<mã-quy-tắc> <đường-dẫn> # lý do" trong tools/ci/lint-ngoai-le.txt
co_ngoai_le() { [ -f "$NGOAI_LE" ] && grep -Eq "^$1[[:space:]]+$2([[:space:]]|\$)" "$NGOAI_LE"; }
loc_ngoai_le() { # $1 = mã quy tắc; đọc từ stdin dòng "tệp:dòng:..."
  local l f
  while IFS= read -r l; do f="${l%%:*}"; co_ngoai_le "$1" "$f" || printf '%s\n' "$l"; done
}
# Chạy một quy tắc: mã, lý do, mẫu ERE, các tệp
quy_tac() {
  local ma="$1" lydo="$2" mau="$3"; shift 3
  [ $# -eq 0 ] && return 0
  local kq; kq="$(khop "$mau" "$@" | loc_ngoai_le "$ma")"
  [ -n "$kq" ] && bao "$ma" "$lydo" "$kq"
  return 0
}

TEP_MA=( $(tep core platform app) )
TEP_CORE=( $(tep core) )
TEP_TAT_CA=( $(tep core platform app tests tools installer) )

quy_tac C1 "dùng thứ không có trên macOS 10.13 (std::filesystem, <charconv>, any_cast, get<>, shared_mutex, variant, .value())" \
  'std::filesystem|<charconv>|std::any_cast|std::get<|std::shared_mutex|std::variant|\.value\(\)' "${TEP_MA[@]}"
quy_tac C2 "QNetworkAccessManager, QSsl hoặc openssl bị cấm (quyết định không OpenSSL)" \
  'QNetworkAccessManager|QSsl|[Oo]pen[Ss][Ss][Ll]' "${TEP_MA[@]}"
quy_tac C3 "exit(, abort(, assert( trong core/ (lõi trả mã lỗi, không tự thoát)" \
  '(^|[^A-Za-z0-9_:])(exit|abort|assert)[[:space:]]*\(' "${TEP_CORE[@]}"
quy_tac C8 "fsx::writeAll hay fsx::replace gọi trực tiếp (dùng fsx::writeAtomic: ghi tạm, đẩy xuống đĩa, thay một lần)" \
  'fsx::(writeAll|replace)[[:space:]]*\(' "${TEP_MA[@]}"
quy_tac C6 "ký tự ngoài ASCII trong core/ ngoài chú thích (lõi chỉ trả mã; chữ nằm ở app/i18n)" \
  '[^ -~[:space:]]' "${TEP_CORE[@]}"
quy_tac C9 "đọc số sê-ri hay mã định danh máy (số sê-ri không bao giờ vào StaticInfo hay bất kỳ tệp nào)" \
  'IOPlatformSerialNumber|IOPlatformUUID|hw\.serialnumber|kern\.uuid|kern\.hostname|Win32_BIOS|Win32_BaseBoard|MachineGuid|SerialNumber|gethostname|GetComputerName' "${TEP_MA[@]}"
quy_tac C7 "QSettings ngoài mô-đun di cư (nếu có lý do thì ghi vào lint-ngoai-le.txt)" \
  'QSettings' "${TEP_MA[@]}"

# C4. Thông tin cá nhân (kho công khai)
if [ ${#TEP_TAT_CA[@]} -gt 0 ]; then
  kq="$(khop '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z][A-Za-z]+' "${TEP_TAT_CA[@]}" | grep -Ev '@dhammaware\.org' | loc_ngoai_le C4)"
  [ -n "$kq" ] && bao C4 "địa chỉ email ngoài @dhammaware.org" "$kq"
  kq="$(khop '(/home/[a-z]|/Users/[A-Za-z]|[A-Za-z]:\\\\Users\\\\|[A-Za-z]:/Users/)' "${TEP_TAT_CA[@]}" | loc_ngoai_le C4)"
  [ -n "$kq" ] && bao C4 "đường dẫn tuyệt đối của một người dùng" "$kq"
fi

# C5. Cờ thử SJ_UPDATE_TEST chỉ trong khối thử
kq=""
for f in "${TEP_MA[@]}"; do
  if grep -q 'SJ_UPDATE_TEST' "$f" && ! grep -Eq '#[[:space:]]*if(def)?[[:space:]]+(defined\()?SJ_TESTING' "$f" && ! co_ngoai_le C5 "$f"; then kq="$kq$f"$'\n'; fi
done
[ -n "$kq" ] && bao C5 "SJ_UPDATE_TEST xuất hiện trong tệp không có khối #ifdef SJ_TESTING" "${kq%$'\n'}"

[ "$loi" -eq 0 ] && echo "Lint điều cấm: sạch."
exit "$loi"
