#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
"""Đưa gói vá Sampajañña ĐÃ KÝ lên kho website (chưa commit; chờ người duyệt xem trước).

Cách dùng:  python3 tools/release/publish_patch.py <thư-mục-đã-ký> <kho-website> --pubkey tools/release/khoa-cong-khai.txt
Thư mục chứa Sampajanna-<to>-<nền tảng>-patch.json, tệp .sig cạnh nó và obj/ (do sj_patch.py build, rồi sign).

Công cụ CHỈ đụng khoá "sampajanna-patch" của update/latest.json (tệp dùng chung với DhammaKey và các ứng dụng khác);
mọi khoá khác phải giữ nguyên, nếu không thì dừng. TỪ CHỐI đăng khi: chữ ký sai, thiếu hay sai mã băm trong obj/,
tên tệp không khớp nội dung, hoặc phiên bản đích không mới hơn bản đã đăng cho cùng nền tảng. Không bao giờ ghi đè tệp
đã đăng: tệp đã có phải trùng từng byte.
Đường dẫn: download/sampajanna/<to>/<tên bản kê>(.sig) và download/sampajanna/obj/<2 đầu>/<sha256>.
"""
import argparse, base64, json, os, re, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sj_patch as P

BASE = "https://dhammaware.org/download/sampajanna/"
KEY = "sampajanna-patch"

def vtuple(v):
    return tuple(int(x) for x in v.split("."))

def same_or_absent(dst, src):
    if not os.path.exists(dst):
        return False
    if open(dst, "rb").read() != open(src, "rb").read():
        sys.exit(f"{dst} đã có và KHÁC bản định đăng; không ghi đè. Đổi số phiên bản.")
    return True

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("src"); ap.add_argument("site"); ap.add_argument("--pubkey", required=True)
    a = ap.parse_args()
    pub = P.load_public(a.pubkey)
    pat = re.compile(r"^Sampajanna-([0-9.]+)-(sampajanna-[a-z0-9-]+)-patch\.json$")
    files = sorted(f for f in os.listdir(a.src) if pat.match(f))
    if not files:
        sys.exit("Không thấy Sampajanna-<phiên bản>-<nền tảng>-patch.json nào.")
    lp = os.path.join(a.site, "update", "latest.json")
    latest = json.load(open(lp, encoding="utf-8")) if os.path.exists(lp) else {}
    if not isinstance(latest, dict):
        sys.exit("update/latest.json không phải đối tượng JSON.")
    cur = latest.get(KEY, {})
    if not isinstance(cur, dict):
        sys.exit(f'khoá "{KEY}" trong latest.json không phải đối tượng.')
    jobs = []
    for f in files:
        to, plat = pat.match(f).groups()
        mp, sp = os.path.join(a.src, f), os.path.join(a.src, f + ".sig")
        if not os.path.exists(sp):
            sys.exit(f"{f}: chưa có chữ ký. Ký bằng sj_patch.py sign trên máy Sư.")
        data = open(mp, "rb").read()
        try:
            pub.verify(base64.b64decode(open(sp).read().strip()), data)
        except P.InvalidSignature:
            sys.exit(f"{f}: chữ ký SAI so với khoá công khai đã đưa. Không đăng.")
        m = json.loads(data.decode("utf-8"))
        if m.get("app") != "sampajanna" or m.get("platform") != plat or m.get("to") != to:
            sys.exit(f"{f}: nội dung bản kê không khớp tên tệp.")
        if vtuple(m["to"]) <= vtuple(m["from"]):
            sys.exit(f"{f}: phiên bản đích không mới hơn bản gốc.")
        for e in m["files"]:
            op = os.path.join(a.src, "obj", e["sha256"][:2], e["sha256"])
            if not os.path.exists(op) or P.sha256_file(op) != e["sha256"] or os.path.getsize(op) != e["size"]:
                sys.exit(f"{f}: thiếu hoặc sai tệp {e['path']} trong obj/.")
        old = cur.get(plat)
        if old and vtuple(m["to"]) <= vtuple(old["to"]):
            sys.exit(f"{f}: phiên bản đích {m['to']} không mới hơn bản đã đăng ({old['to']}) cho {plat}.")
        jobs.append((f, m, mp, sp))
    others = {k: v for k, v in latest.items() if k != KEY}
    for f, m, mp, sp in jobs:
        d = os.path.join(a.site, "download", "sampajanna", m["to"]); os.makedirs(d, exist_ok=True)
        for src, name in ((mp, f), (sp, f + ".sig")):
            dst = os.path.join(d, name)
            if not same_or_absent(dst, src):
                shutil.copyfile(src, dst)
        for e in m["files"]:
            op = os.path.join(a.src, "obj", e["sha256"][:2], e["sha256"])
            dd = os.path.join(a.site, "download", "sampajanna", "obj", e["sha256"][:2]); os.makedirs(dd, exist_ok=True)
            dst = os.path.join(dd, e["sha256"])
            if not same_or_absent(dst, op):
                shutil.copyfile(op, dst)
        cur[m["platform"]] = {"from": m["from"], "to": m["to"], "manifest": BASE + m["to"] + "/" + f,
                              "signature": BASE + m["to"] + "/" + f + ".sig"}
    latest[KEY] = cur
    if {k: v for k, v in latest.items() if k != KEY} != others:
        sys.exit("lỗi nội bộ: khoá khác của latest.json bị đổi; không ghi.")
    json.loads(json.dumps(latest))
    os.makedirs(os.path.dirname(lp), exist_ok=True)
    with open(lp, "w", encoding="utf-8", newline="\n") as fh:
        json.dump(latest, fh, ensure_ascii=False, indent=2); fh.write("\n")
    for f, m, _, _ in jobs:
        print("Đã đưa", f, "(chưa commit, chờ duyệt xem trước)")

if __name__ == "__main__":
    main()
