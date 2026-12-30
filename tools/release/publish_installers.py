#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
"""Đưa bộ cài Sampajañña lên kho website (chưa commit; chờ người duyệt xem trước).

Cách dùng:  python3 tools/release/publish_installers.py <thư-mục-bộ-cài> <kho-website> [--date YYYY-MM-DD] [--beta|--stable]
Đọc Sampajanna-<phiên bản>-windows-x64[-<hậu tố>].msi và Sampajanna-<phiên bản>-macos-intel[-<hậu tố>].pkg
(hậu tố, nếu có, là mã commit CI; bị bỏ khi chép). Rồi trong kho website, CÙNG LÚC:
  1. chép vào download/sampajanna/<phiên bản>/<tên tệp> (tệp đã có thì phải trùng từng byte, không ghi đè; tối đa 25 MiB);
  2. ghi các khoá sampajanna-win-x64, sampajanna-mac-x64 vào update/latest.json (đúng khoá ứng dụng đọc, xem app/service.cpp),
     GIỮ mọi khoá khác; từ chối nếu phiên bản không mới hơn bản đã đăng;
  3. ghi khối sampajannaBuilds trong config.js (trang Tải về đọc), cùng số liệu với latest.json.
Mã băm tính lại từ chính tệp. Không ký, không đụng khoá "sampajanna-patch".
"""
import argparse, datetime, hashlib, json, os, re, shutil, sys

PAT = re.compile(r"^Sampajanna-(\d+\.\d+\.\d+)-(windows-x64|macos-intel)(?:-[0-9a-f]{7,40})?\.(msi|pkg)$")
KEYS = {"windows-x64": ("sampajanna-win-x64", "msi"), "macos-intel": ("sampajanna-mac-x64", "pkg")}
BASE = "https://dhammaware.org/download/sampajanna/"
MAX = 25 * 1024 * 1024
MARK = ("  // sampajanna-builds:begin (do tools/release/publish_installers.py của kho sampajanna-source ghi, đừng sửa tay)\n",
        "  // sampajanna-builds:end\n")


def vt(v):
    return tuple(int(x) for x in v.split("."))


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("src"); ap.add_argument("site")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    ap.add_argument("--stable", action="store_true", help="đánh dấu hết Beta (mặc định là Beta)")
    ap.add_argument("--notes", default="Bản Beta đầu tiên.")
    ap.add_argument("--notes-en", default="First Beta release.")
    a = ap.parse_args()
    found = {}
    for n in sorted(os.listdir(a.src)):
        m = PAT.match(n)
        if not m:
            continue
        ver, plat, ext = m.groups()
        if KEYS[plat][1] != ext:
            sys.exit(f"Sai đuôi tệp: {n}")
        p = os.path.join(a.src, n)
        if os.path.getsize(p) > MAX:
            sys.exit(f"{n} lớn hơn 25 MiB, Cloudflare Pages không nhận.")
        found[KEYS[plat][0]] = (ver, f"Sampajanna-{ver}-{plat}.{ext}", p)
    if not found:
        sys.exit("Không thấy bộ cài Sampajanna-<phiên bản>-<nền tảng> nào.")
    if len({v[0] for v in found.values()}) != 1:
        sys.exit("Các bộ cài khác phiên bản nhau.")
    lp = os.path.join(a.site, "update", "latest.json")
    latest = json.load(open(lp, encoding="utf-8"))
    builds = {}
    for key, (ver, name, p) in found.items():
        cur = latest.get(key)
        if isinstance(cur, dict) and "version" in cur and vt(ver) <= vt(cur["version"]):
            sys.exit(f"{key}: {ver} không mới hơn bản đã đăng {cur['version']}.")
        dst_dir = os.path.join(a.site, "download", "sampajanna", ver)
        os.makedirs(dst_dir, exist_ok=True)
        dst = os.path.join(dst_dir, name)
        if os.path.exists(dst):
            if open(dst, "rb").read() != open(p, "rb").read():
                sys.exit(f"{dst} đã có và KHÁC bản định đăng; không ghi đè. Đổi số phiên bản.")
        else:
            shutil.copyfile(p, dst)
        digest = sha(dst)
        latest[key] = {"version": ver, "url": BASE + f"{ver}/{name}", "sha256": digest,
                       "notes": a.notes, "notes_en": a.notes_en}
        n = os.path.getsize(dst) / 1e6
        builds[key] = {"version": ver, "released": a.date, "file": name,
                       "size": f"{n:.1f} MB".replace(".", ","), "sha256": digest, "beta": not a.stable}
    with open(lp, "w", encoding="utf-8") as f:
        json.dump(latest, f, ensure_ascii=False, indent=2); f.write("\n")
    cp = os.path.join(a.site, "config.js")
    c = open(cp, encoding="utf-8").read()
    body = json.dumps(builds, ensure_ascii=False, indent=2).replace("\n", "\n  ")
    block = MARK[0] + "  sampajannaBuilds: " + body + ",\n" + MARK[1]
    if MARK[0] in c:
        c = re.sub(re.escape(MARK[0]) + r".*?" + re.escape(MARK[1]), lambda m: block, c, flags=re.S)
    else:
        i = c.index("  dhammakeyBuilds:")
        c = c[:i] + block + "\n" + c[i:]
    open(cp, "w", encoding="utf-8").write(c)
    for k, b in builds.items():
        print(k, b["version"], b["size"], b["sha256"])


if __name__ == "__main__":
    main()
