#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
"""Công cụ gói vá Sampajañña (mô hình theo DhammaKey, tên riêng để không nhầm).

  keygen  <tệp-khoá-bí-mật> <tệp-khoá-công-khai>
      Sinh khoá Ed25519. CHỈ chạy trên máy Sư; khoá bí mật không vào CI, không vào kho, không cho AI.
  build   --platform sampajanna-win-x64 --from 0.1.0 --to 0.1.1 --files <thư mục chỉ chứa tệp đổi> --out <thư mục ra>
          [--notes ...] [--notes-en ...]
      Ghi <ra>/Sampajanna-<to>-<nền tảng>-patch.json (CHƯA ký) và các tệp theo mã băm vào <ra>/obj/<2 đầu>/<sha256>.
  sign    <bản-kê.json> <tệp-khoá-bí-mật>      Ghi <bản-kê>.sig (Ed25519, base64).
  verify  <bản-kê.json> <khoá-công-khai> [<sig>]   In OK hoặc báo lỗi, thoát mã 1 nếu sai.
  check-obj <bản-kê.json> <thư-mục-obj>        Kiểm mọi tệp trong bản kê có đủ trong obj/ và khớp sha256.
Nền tảng: sampajanna-win-x64, sampajanna-win-arm64, sampajanna-mac-x64, sampajanna-mac-arm64, sampajanna-linux-x64, sampajanna-linux-arm64.
"""
import argparse, base64, datetime, hashlib, json, os, re, shutil, sys

try:
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey as _CPriv, Ed25519PublicKey as _CPub
    from cryptography.hazmat.primitives import serialization
    from cryptography.exceptions import InvalidSignature
    HAVE_CRYPTO = True
except ImportError:
    HAVE_CRYPTO = False
    class InvalidSignature(Exception):
        pass

# Dự phòng khi máy không cài được "cryptography" (ví dụ Python 3.9 của macOS không có sẵn gói dựng sẵn):
# Ed25519 thuần Python theo RFC 8032, chỉ dùng hashlib/os của thư viện chuẩn. Chậm (vài chục ms mỗi lần ký), đủ cho việc ký vài tệp.
_P = 2**255 - 19
_L = 2**252 + 27742317777372353535851937790883648493
_D = -121665 * pow(121666, _P - 2, _P) % _P
_I = pow(2, (_P - 1) // 4, _P)
def _inv(x): return pow(x, _P - 2, _P)
def _add(A, B):
    x1, y1, z1, t1 = A; x2, y2, z2, t2 = B
    a = (y1 - x1) * (y2 - x2) % _P; b = (y1 + x1) * (y2 + x2) % _P
    c = 2 * t1 * t2 * _D % _P; d = 2 * z1 * z2 % _P
    e, f, g, h = b - a, d - c, d + c, b + a
    return (e * f % _P, g * h % _P, f * g % _P, e * h % _P)
def _mul(k, A):
    R = (0, 1, 1, 0)
    while k:
        if k & 1: R = _add(R, A)
        A = _add(A, A); k >>= 1
    return R
def _enc(A):
    x, y, z, _ = A; zi = _inv(z); x, y = x * zi % _P, y * zi % _P
    return (y | ((x & 1) << 255)).to_bytes(32, "little")
def _dec(b):
    y = int.from_bytes(b, "little"); sign = y >> 255; y &= (1 << 255) - 1
    x2 = (y * y - 1) * _inv(_D * y * y + 1) % _P
    x = pow(x2, (_P + 3) // 8, _P)
    if (x * x - x2) % _P: x = x * _I % _P
    if (x * x - x2) % _P: raise ValueError("điểm không hợp lệ")
    if (x & 1) != sign: x = _P - x
    return (x, y, 1, x * y % _P)
_By = 4 * _inv(5) % _P
_Bx = _dec((_By).to_bytes(32, "little"))[0]
_B = (_Bx, _By, 1, _Bx * _By % _P)
def _h(m): return int.from_bytes(hashlib.sha512(m).digest(), "little")
def _expand(seed):
    h = hashlib.sha512(seed).digest(); a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8; a |= 1 << 254
    return a, h[32:]
class _PurePub:
    def __init__(self, raw): self.raw = raw
    @classmethod
    def from_public_bytes(cls, raw): return cls(bytes(raw))
    def verify(self, sig, msg):
        try:
            if len(sig) != 64: raise ValueError
            A = _dec(self.raw); R = _dec(sig[:32]); S = int.from_bytes(sig[32:], "little")
            if S >= _L: raise ValueError
            k = _h(sig[:32] + self.raw + msg) % _L
            lhs = _mul(S, _B); rhs = _add(R, _mul(k, A))
            if _enc(lhs) != _enc(rhs): raise ValueError
        except ValueError:
            raise InvalidSignature()
class _PurePriv:
    def __init__(self, seed): self.seed = bytes(seed)
    @classmethod
    def generate(cls): return cls(os.urandom(32))
    @classmethod
    def from_private_bytes(cls, raw): return cls(raw)
    def public_key(self):
        a, _ = _expand(self.seed); return _PurePub(_enc(_mul(a, _B)))
    def sign(self, msg):
        a, prefix = _expand(self.seed); A = _enc(_mul(a, _B))
        r = _h(prefix + msg) % _L; R = _enc(_mul(r, _B))
        S = (r + _h(R + A + msg) % _L * a) % _L
        return R + S.to_bytes(32, "little")

def _raw_priv(k):
    return k.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption()) if HAVE_CRYPTO else k.seed
def _raw_pub(k):
    return k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw) if HAVE_CRYPTO else k.public_key().raw
Ed25519PrivateKey = _CPriv if HAVE_CRYPTO else _PurePriv
Ed25519PublicKey = _CPub if HAVE_CRYPTO else _PurePub

def sha256_file(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()

def scan(root):
    out = []
    for d, _, names in os.walk(root):
        for n in sorted(names):
            full = os.path.join(d, n)
            rel = os.path.relpath(full, root).replace(os.sep, "/")
            out.append({"path": rel, "sha256": sha256_file(full), "size": os.path.getsize(full), "_full": full})
    return sorted(out, key=lambda x: x["path"])

def cmd_keygen(a):
    for p in (a.secret, a.public):
        if os.path.exists(p):
            sys.exit(f"{p} đã có; không ghi đè khoá")
    k = Ed25519PrivateKey.generate()
    raw = _raw_priv(k)
    pub = _raw_pub(k)
    fd = os.open(a.secret, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w") as f:
        f.write(base64.b64encode(raw).decode() + "\n")
    open(a.public, "w").write(base64.b64encode(pub).decode() + "\n")
    print("Khoá công khai (dán vào core/include/sampajanna/patchkey.h):", base64.b64encode(pub).decode())
    print("Khoá bí mật ghi ở", a.secret, "- sao lưu có mật khẩu ở hai nơi, không đưa cho ai.")

def load_secret(p):
    return Ed25519PrivateKey.from_private_bytes(base64.b64decode(open(p).read().strip()))

def load_public(p):
    return Ed25519PublicKey.from_public_bytes(base64.b64decode(open(p).read().strip()))

PLATFORMS = ("sampajanna-win-x64", "sampajanna-win-arm64", "sampajanna-mac-x64", "sampajanna-mac-arm64",
             "sampajanna-linux-x64", "sampajanna-linux-arm64")

def manifest_name(platform, to):
    return f"Sampajanna-{to}-{platform}-patch.json"

def cmd_build(a):
    if a.platform not in PLATFORMS:
        sys.exit("nền tảng không hợp lệ: " + a.platform)
    for v in (a.from_, a.to):
        if not re.fullmatch(r"[0-9]+(\.[0-9]+){1,3}", v):
            sys.exit("phiên bản sai dạng: " + v)
    files = scan(a.files)
    if not files:
        sys.exit("thư mục --files rỗng: gói vá phải có ít nhất một tệp")
    os.makedirs(os.path.join(a.out, "obj"), exist_ok=True)
    for e in files:
        d = os.path.join(a.out, "obj", e["sha256"][:2]); os.makedirs(d, exist_ok=True)
        dst = os.path.join(d, e["sha256"])
        if not os.path.exists(dst):
            shutil.copyfile(e["_full"], dst)
        e.pop("_full")
        if e["size"] > 25 * 1024 * 1024 - 1:
            sys.exit(f"{e['path']} lớn hơn 25 MiB (giới hạn Cloudflare Pages)")
    m = {"app": "sampajanna", "platform": a.platform, "from": a.from_, "to": a.to,
         "issued": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
         "notes": a.notes, "notes_en": a.notes_en, "files": files}
    path = os.path.join(a.out, manifest_name(a.platform, a.to))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(m, f, ensure_ascii=False, indent=1, sort_keys=True); f.write("\n")
    print("Đã ghi", path, "(CHƯA ký)")

def cmd_sign(a):
    data = open(a.manifest, "rb").read()
    sig = load_secret(a.secret).sign(data)
    open(a.manifest + ".sig", "w").write(base64.b64encode(sig).decode() + "\n")
    print("Đã ký:", a.manifest + ".sig")

def cmd_verify(a):
    data = open(a.manifest, "rb").read()
    sig = base64.b64decode(open(a.sig or a.manifest + ".sig").read().strip())
    try:
        load_public(a.public).verify(sig, data)
    except InvalidSignature:
        print("SAI chữ ký"); sys.exit(1)
    print("OK")

def cmd_check_obj(a):
    m = json.load(open(a.manifest, encoding="utf-8")); bad = 0
    for e in m["files"]:
        p = os.path.join(a.obj, e["sha256"][:2], e["sha256"])
        if not os.path.exists(p) or sha256_file(p) != e["sha256"] or os.path.getsize(p) != e["size"]:
            print("THIẾU/SAI:", e["path"]); bad += 1
    print("OK" if not bad else f"{bad} tệp lỗi"); sys.exit(1 if bad else 0)

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="cmd", required=True)
    k = s.add_parser("keygen"); k.add_argument("secret"); k.add_argument("public"); k.set_defaults(f=cmd_keygen)
    b = s.add_parser("build")
    for n in ("platform", "to", "out", "files"): b.add_argument("--" + n, required=True)
    b.add_argument("--from", dest="from_", required=True)
    b.add_argument("--notes", default=""); b.add_argument("--notes-en", default=""); b.set_defaults(f=cmd_build)
    g = s.add_parser("sign"); g.add_argument("manifest"); g.add_argument("secret"); g.set_defaults(f=cmd_sign)
    v = s.add_parser("verify"); v.add_argument("manifest"); v.add_argument("public"); v.add_argument("sig", nargs="?"); v.set_defaults(f=cmd_verify)
    c = s.add_parser("check-obj"); c.add_argument("manifest"); c.add_argument("obj"); c.set_defaults(f=cmd_check_obj)
    a = p.parse_args(); a.f(a)

if __name__ == "__main__":
    main()
