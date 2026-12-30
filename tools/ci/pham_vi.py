#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Devamanussānaṃ
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Sampajañña - phạm vi dựng: chỉ dựng hệ có thay đổi, dùng lại kết quả của cùng mã nguồn.

Quy tắc (Tổng Biên tập dặn 03/12/2026, nhắc lần hai; docs `luat/dung-ban-tu-dong.md`): tự động, không chọn hệ bằng
tay; không sửa gì thì không dựng; cùng mã nguồn đã dựng xong thì không dựng lại.

  pham_vi.py <build|installer> check <commit-gốc> <commit-mới>   (PR, đẩy main)
      Hệ nào có tệp liên quan đổi giữa hai commit thì dựng. Đổi workflow hay tệp này: dựng mọi hệ để kiểm CI.
  pham_vi.py <build|installer> all                               (chạy tay)
      Xét mọi hệ; hệ nào đã có lượt dựng xong với cùng mã nguồn thì bỏ qua.

Cả hai: hệ có lượt dựng xong cùng MÃ BĂM (artifact đánh dấu `sj-xong-<workflow>-<hệ>-<mã băm>` còn hạn, của chính
kho này, không từ fork) thì không dựng lại; CI ghi đường dẫn lượt ấy ở phần tóm tắt.
Biến môi trường: TAT_CA=true ép dựng (chỉ khi Tổng Biên tập bảo); GITHUB_TOKEN, GITHUB_REPOSITORY, GITHUB_REPOSITORY_ID.
In ra GITHUB_OUTPUT: `matrix` (JSON include), `co` (true nếu có hệ phải dựng), `<hệ>_key`, `dung_lai`.
"""
import fnmatch, hashlib, json, os, subprocess, sys, urllib.parse, urllib.request

SHARED = ["core", "third_party", "app", "res", "tools", "CMakeLists.txt", "LICENSE", "THIRD-PARTY-NOTICES.txt"]
IGNORE = ["*.md", "build*/*", "tools/ci/*.sh", "tools/ci/lint-*.txt", "tools/release/*"]  # lint không phải mã dựng: có workflow riêng (lint.yml)
KEY_VERSION = "sj-dung-lai-1"

# Mỗi workflow: hệ → (đường dẫn riêng, thông số ma trận). Thêm hệ hay chip: thêm một dòng.
WORKFLOWS = {
    "build": {
        "ci": [".github/workflows/build.yml", "tools/ci/pham_vi.py"],
        "extra": ["tests"],
        "units": {
            # Bản phát hành: Qt 5.15.2 để chạy được trên Windows 7 và macOS 10.13 (như DhammaKey).
            "windows": (["platform/windows"], {"os": "windows-2022", "qt": "5.15.2", "arch": "win64_msvc2019_64",
                                               "cmake": "-DSJ_QT5=ON"}),
            "macos": (["platform/macos"], {"os": "macos-15-intel", "qt": "5.15.2", "arch": "clang_64",
                                           "cmake": "-DSJ_QT5=ON -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13"}),
            # Linux: chỉ để kiểm lõi và mã Qt 6 vẫn dựng được.
            "linux": (["platform/linux"], {"os": "ubuntu-latest", "cmake": ""}),
        },
    },
    "installer": {
        "ci": [".github/workflows/installer.yml", "tools/ci/pham_vi.py"],
        "extra": [],
        "units": {
            "windows": (["platform/windows", "installer/windows"], {}),
            "macos": (["platform/macos", "installer/macos"], {}),
        },
    },
}


def git(*a):
    return subprocess.run(["git", *a], check=True, capture_output=True, text=True).stdout


def under(path, prefixes):
    return any(path == p or path.startswith(p + "/") for p in prefixes)


def relevant(path, wf, unit):
    own = WORKFLOWS[wf]["units"][unit][0]
    if not under(path, SHARED + WORKFLOWS[wf]["extra"] + own):
        return False
    return not any(fnmatch.fnmatch(path, i) for i in IGNORE)


def key(wf, unit):
    h = hashlib.sha256(f"{KEY_VERSION}\n{wf}\n{unit}\n".encode())
    for line in git("ls-tree", "-r", "HEAD").splitlines():
        meta, path = line.split("\t", 1)
        if relevant(path, wf, unit) or path in WORKFLOWS[wf]["ci"]:
            h.update(f"{meta.split()[2]} {path}\n".encode())
    return h.hexdigest()[:24]


def prebuilt(name):
    token, repo = os.environ.get("GITHUB_TOKEN"), os.environ.get("GITHUB_REPOSITORY")
    if not token or not repo:
        return ""
    api = os.environ.get("GITHUB_API_URL", "https://api.github.com")
    req = urllib.request.Request(f"{api}/repos/{repo}/actions/artifacts?per_page=100&name={urllib.parse.quote(name)}",
                                 headers={"Authorization": f"Bearer {token}", "Accept": "application/vnd.github+json"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            arts = json.load(r).get("artifacts", [])
    except Exception as e:
        print(f"Không tra được bản đã dựng ({e}); dựng mới", file=sys.stderr)
        return ""
    rid = str(os.environ.get("GITHUB_REPOSITORY_ID", ""))
    for a in sorted(arts, key=lambda a: a.get("created_at", ""), reverse=True):
        wr = a.get("workflow_run") or {}
        if not a.get("expired") and str(wr.get("repository_id")) == rid and str(wr.get("head_repository_id")) == rid:
            return str(wr.get("id", ""))
    return ""


def main(argv):
    if len(argv) < 2 or argv[0] not in WORKFLOWS or argv[1] not in ("check", "all") or (argv[1] == "check" and len(argv) != 4):
        sys.exit(__doc__)
    wf, mode = argv[0], argv[1]
    cfg = WORKFLOWS[wf]
    force = os.environ.get("TAT_CA") == "true"
    names = [f for f in git("diff", "--name-only", argv[2], argv[3]).splitlines() if f] if mode == "check" else []
    ci = [f for f in names if f in cfg["ci"]]
    if ci:
        print(f"Đổi tệp CI ({', '.join(ci)}): xét mọi hệ để kiểm CI", file=sys.stderr)
    matrix, reuse, out = [], [], {}
    for unit, (_, props) in cfg["units"].items():
        k = key(wf, unit)
        out[f"{unit}_key"] = k
        ch = [f for f in names if relevant(f, wf, unit)]
        if mode == "check" and not ch and not ci and not force:
            print(f"{unit}: BỎ QUA (không đổi)", file=sys.stderr)
            continue
        run = "" if force else prebuilt(f"sj-xong-{wf}-{unit}-{k}")
        if run:
            print(f"{unit}: DÙNG LẠI lượt chạy {run} (cùng mã nguồn, mã băm {k})", file=sys.stderr)
            reuse.append(f"{unit}:{run}")
            continue
        why = f"{len(ch)} tệp đổi" if ch else ("ép dựng" if force else ("đổi CI" if ci else "chưa dựng mã nguồn này"))
        print(f"{unit}: DỰNG ({why}; mã băm {k})", file=sys.stderr)
        matrix.append({"unit": unit, "key": k, **props})
    out["matrix"] = json.dumps({"include": matrix}, separators=(",", ":"))
    out["co"] = "true" if matrix else "false"
    out["dung_lai"] = " ".join(reuse)
    for unit in cfg["units"]:
        out[f"dung_{unit}"] = "true" if any(m["unit"] == unit for m in matrix) else "false"
    for k, v in out.items():
        print(f"{k}={v}")


if __name__ == "__main__":
    main(sys.argv[1:])
