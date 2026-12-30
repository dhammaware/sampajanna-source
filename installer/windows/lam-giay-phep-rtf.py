# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Dựng license.rtf cho bộ cài từ LICENSE và THIRD-PARTY-NOTICES.txt.

    python lam-giay-phep-rtf.py <thư mục gốc kho> <tệp ra>
"""
import sys, pathlib

root, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
text = (root / "LICENSE").read_text(encoding="utf-8")
notices = root / "THIRD-PARTY-NOTICES.txt"
if notices.exists():
    text += "\n\n" + "-" * 76 + "\n\n" + notices.read_text(encoding="utf-8")

def esc(s: str) -> str:
    o = []
    for ch in s:
        c = ord(ch)
        if ch in "\\{}": o.append("\\" + ch)
        elif ch == "\n": o.append("\\par\n")
        elif c < 128: o.append(ch)
        else: o.append("\\u%d?" % (c if c < 32768 else c - 65536))
    return "".join(o)

rtf = "{\\rtf1\\ansi\\ansicpg1252\\deff0{\\fonttbl{\\f0\\fswiss Segoe UI;}}\\f0\\fs16\n" + esc(text) + "}\n"
out.write_text(rtf, encoding="ascii")
