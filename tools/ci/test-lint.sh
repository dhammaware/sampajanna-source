#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Thử chính lint: cây sạch phải qua; mỗi vi phạm cố ý phải làm lint đỏ đúng mã quy tắc.
set -u
LINT="$(cd "$(dirname "$0")" && pwd)/lint-dieu-cam.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/core" "$T/app" "$T/platform" "$T/tools/ci"
fail=0
chay() { bash "$LINT" "$T" 2>&1; }
ky_vong() { # $1 tên ca, $2 mã mong đợi ("" = sạch), $3 tệp, $4 nội dung
  rm -f "$T"/core/* "$T"/app/* "$T"/platform/*
  [ -n "$3" ] && printf '%s\n' "$4" > "$T/$3"
  out="$(chay)"; rc=$?
  if [ -z "$2" ]; then
    if [ $rc -ne 0 ]; then echo "SAI: ca '$1' phải sạch nhưng lint đỏ:"; echo "$out"; fail=1; else echo "đạt: $1"; fi
  else
    if [ $rc -eq 0 ] || ! echo "$out" | grep -q "\[$2\]"; then echo "SAI: ca '$1' phải đỏ [$2]:"; echo "$out"; fail=1; else echo "đạt: $1"; fi
  fi
}
ky_vong "cây rỗng sạch" "" "" ""
ky_vong "chú thích không tính" "" core/a.cpp '// std::filesystem chỉ nằm trong chú thích'
ky_vong "static_assert không phải assert" "" core/a.cpp 'static_assert(sizeof(int)==4, "x");'
ky_vong "C1 std::filesystem" C1 core/a.cpp 'auto p = std::filesystem::path("x");'
ky_vong "C1 charconv" C1 app/a.cpp '#include <charconv>'
ky_vong "C2 QNetworkAccessManager" C2 app/a.cpp 'QNetworkAccessManager m;'
ky_vong "C3 exit trong core" C3 core/a.cpp 'void f() { exit(1); }'
ky_vong "C3 exit ngoài core được phép" "" app/a.cpp 'void f() { exit(1); }'
ky_vong "C4 email lạ" C4 core/a.cpp 'const char* e = "nguoi@example.com";'
ky_vong "C4 email dhammaware được" "" core/a.cpp 'const char* e = "feedback@dhammaware.org";'
ky_vong "C4 đường dẫn cá nhân" C4 app/a.cpp 'const char* p = "/home/ten/x";'
ky_vong "C5 cờ thử ngoài khối" C5 core/a.cpp 'bool t = SJ_UPDATE_TEST;'
ky_vong "C5 cờ thử trong khối" "" core/a.cpp $'#ifdef SJ_TESTING\nbool t = SJ_UPDATE_TEST;\n#endif'
ky_vong "C8 writeAll trực tiếp" C8 app/a.cpp 'bool k = fsx::writeAll(p, d);'
ky_vong "C8 replace trực tiếp" C8 core/a.cpp 'fsx::replace(a, b);'
ky_vong "C8 writeAtomic được" "" core/a.cpp 'fsx::writeAtomic(p, d);'
ky_vong "C6 tiếng Việt trong core" C6 core/a.cpp 'const char* s = "Máy đang nóng";'
ky_vong "C6 tiếng Việt trong chú thích được" "" core/a.cpp '// Máy đang nóng'
ky_vong "C9 số sê-ri macOS" C9 platform/a.cpp 'CFSTR("IOPlatformSerialNumber");'
ky_vong "C9 số sê-ri Windows" C9 platform/a.cpp 'const char* q = "SELECT SerialNumber FROM Win32_BIOS";'
ky_vong "C9 tên máy" C9 app/a.cpp 'gethostname(buf, 64);'
ky_vong "C9 chú thích được" "" platform/a.cpp '// không đọc IOPlatformSerialNumber'
ky_vong "C7 QSettings" C7 app/a.cpp 'QSettings s;'
# ngoại lệ có hiệu lực
printf 'C7 app/a.cpp # thử\n' > "$T/tools/ci/lint-ngoai-le.txt"
ky_vong "C7 có ngoại lệ thì qua" "" app/a.cpp 'QSettings s;'
exit $fail
