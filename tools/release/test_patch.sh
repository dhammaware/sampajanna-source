#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Thử công cụ gói vá: dựng, ký, kiểm, đăng; từ chối chữ ký sai, bản lùi, ghi đè.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
PY="python3 -I"; S="$PY $HERE/sj_patch.py"; PUB="$PY $HERE/publish_patch.py"
mkdir -p "$T/f/sub" "$T/site/update"; echo "xin chào" > "$T/f/a.txt"; echo "hai" > "$T/f/sub/b.bin"
echo '{"dhammakey":{"version":"0.4.1.22"},"patch":{"win-x64":{"v":1}}}' > "$T/site/update/latest.json"
$S keygen "$T/k.sec" "$T/k.pub" >/dev/null; $S keygen "$T/o.sec" "$T/o.pub" >/dev/null
P=sampajanna-win-x64
$S build --platform $P --from 0.1.0 --to 0.1.1 --files "$T/f" --out "$T/out" >/dev/null
M="$T/out/Sampajanna-0.1.1-$P-patch.json"
$S sign "$M" "$T/k.sec" >/dev/null
$S verify "$M" "$T/k.pub" | grep -q OK
$S check-obj "$M" "$T/out/obj" | grep -q OK
if $S verify "$M" "$T/o.pub" >/dev/null 2>&1; then echo "LỖI: khoá lạ vẫn đạt"; exit 1; fi
if $PUB "$T/out" "$T/site" --pubkey "$T/o.pub" >/dev/null 2>&1; then echo "LỖI: đăng được với khoá sai"; exit 1; fi
$PUB "$T/out" "$T/site" --pubkey "$T/k.pub" >/dev/null
python3 -I - "$T/site/update/latest.json" <<'PY'
import json, sys
j = json.load(open(sys.argv[1]))
assert j["dhammakey"] == {"version": "0.4.1.22"} and j["patch"] == {"win-x64": {"v": 1}}, "đụng khoá khác"
e = j["sampajanna-patch"]["sampajanna-win-x64"]
assert e["from"] == "0.1.0" and e["to"] == "0.1.1" and e["manifest"].startswith("https://dhammaware.org/download/sampajanna/0.1.1/")
PY
test -f "$T/site/download/sampajanna/0.1.1/Sampajanna-0.1.1-$P-patch.json.sig"
# đăng lại cùng phiên bản: từ chối (không lùi, không ghi đè)
if $PUB "$T/out" "$T/site" --pubkey "$T/k.pub" >/dev/null 2>&1; then echo "LỖI: đăng lại cùng phiên bản"; exit 1; fi
# bản kê bị sửa sau khi ký: từ chối
sed -i 's/0.1.0/0.0.9/' "$M"
if $S verify "$M" "$T/k.pub" >/dev/null 2>&1; then echo "LỖI: bản kê sửa vẫn đạt"; exit 1; fi
echo "OK test_patch.sh"
