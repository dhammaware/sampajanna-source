// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử gói vá: SHA-256, base64, chữ ký Ed25519, bản kê, đường dẫn an toàn, phiên bản.
// Khoá và chữ ký dưới đây là khoá THỬ (không phải khoá phát hành), sinh bằng tools/release/sj_patch.py.
#include "sampajanna/patch.h"
#include "sampajanna/patchkey.h"
#include <cstdio>
#include <string>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const uint8_t kTestKey[32] = {121, 181, 86, 46, 143, 230, 84, 249, 64, 120, 177, 18, 232, 169, 139, 167, 144, 31, 133, 58, 230, 149, 190, 215, 224, 227, 145, 11, 173, 4, 150, 100};
static const std::string kManifest = "{\"app\":\"sampajanna\",\"files\":[{\"path\":\"Sampajanna.exe\",\"sha256\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"size\":1234},{\"path\":\"sub/b.dll\",\"sha256\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\",\"size\":5}],\"from\":\"0.1.0\",\"notes\":\"Va loi\",\"platform\":\"sampajanna-win-x64\",\"to\":\"0.1.1\"}\n";
static const std::string kSig = "PWW9UuC+vS7hR3maWrX+84+X+pOzeYLyd/rm5RI/7bYCDnHPK1gWkEdoRWnc4vkatMVvboPBj4tZ2Zsj9t/vDw==";

static std::string withVersion(const std::string& from, const std::string& to) {
    return "{\"app\":\"sampajanna\",\"platform\":\"sampajanna-win-x64\",\"from\":\"" + from + "\",\"to\":\"" + to
        + "\",\"files\":[{\"path\":\"a.exe\",\"sha256\":\"" + std::string(64, 'c') + "\",\"size\":1}]}";
}

int main() {
    // SHA-256 (vectơ chuẩn)
    CHECK(sha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    { std::string big(1000, 'a'); CHECK(sha256Hex(big.data(), big.size()).size() == 64); }

    // base64
    std::vector<uint8_t> out;
    CHECK(base64Decode("SGk=", out) && out.size() == 2 && out[0] == 'H' && out[1] == 'i');
    CHECK(!base64Decode("S*k=", out));

    // chữ ký
    CHECK(verifyPatchSignature(kManifest, kSig, kTestKey));
    std::string tampered = kManifest; tampered[tampered.find("0.1.1")] = '9';
    CHECK(!verifyPatchSignature(tampered, kSig, kTestKey));
    uint8_t other[32]; for (int i = 0; i < 32; ++i) other[i] = kTestKey[i]; other[0] ^= 1;
    CHECK(!verifyPatchSignature(kManifest, kSig, other));
    CHECK(!verifyPatchSignature(kManifest, "AAAA", kTestKey));
    CHECK(!verifyPatchSignature(kManifest, "", kTestKey));
    CHECK(patchKeyIsSet());           // khoá phát hành đã đặt
    CHECK(!verifyPatchSignature(kManifest, kSig, kPatchPublicKey));   // chữ ký của khoá thử không đạt với khoá phát hành

    // bản kê
    PatchManifest m; std::string err;
    CHECK(parsePatchManifest(kManifest, m, err));
    CHECK(m.app == "sampajanna" && m.platform == "sampajanna-win-x64" && m.from == "0.1.0" && m.to == "0.1.1");
    CHECK(m.files.size() == 2 && m.files[0].path == "Sampajanna.exe" && m.files[0].size == 1234 && m.files[1].path == "sub/b.dll");
    CHECK(!parsePatchManifest("khong phai json", m, err));
    CHECK(!parsePatchManifest(withVersion("0.1", "x"), m, err));
    CHECK(!parsePatchManifest("{\"app\":\"sampajanna\"}", m, err));
    {   // tệp trùng đường dẫn, sha256 hoa, đường dẫn lên trên
        std::string base = withVersion("0.1.0", "0.1.1");
        std::string up = base; up.replace(up.find("a.exe"), 5, "../a.exe");
        CHECK(!parsePatchManifest(up, m, err));
        std::string hex = base; hex.replace(hex.find(std::string(64, 'c')), 1, "C");
        CHECK(!parsePatchManifest(hex, m, err));
    }

    // đường dẫn an toàn
    CHECK(safePatchPath("Sampajanna.exe") && safePatchPath("a/b/c.dll"));
    CHECK(!safePatchPath("") && !safePatchPath("/etc/passwd") && !safePatchPath("\\\\x") && !safePatchPath("C:/x")
          && !safePatchPath("a/../b") && !safePatchPath("..") && !safePatchPath("a//b") && !safePatchPath("a\\b")
          && !safePatchPath("a/./b") && !safePatchPath("a:stream") && !safePatchPath(std::string("a\0b", 3)));

    // áp dụng được hay không
    CHECK(patchApplicable(m, "sampajanna-win-x64", "0.1.0", err));
    CHECK(!patchApplicable(m, "sampajanna-mac-arm64", "0.1.0", err));      // sai nền tảng
    CHECK(!patchApplicable(m, "sampajanna-win-x64", "0.1.1", err));        // đã là bản đích
    CHECK(!patchApplicable(m, "sampajanna-win-x64", "0.0.9", err));        // không đúng bản gốc
    PatchManifest other_app = m; other_app.app = "dhammakey";
    CHECK(!patchApplicable(other_app, "sampajanna-win-x64", "0.1.0", err));
    PatchManifest back = m; back.to = "0.0.9";
    CHECK(!patchApplicable(back, "sampajanna-win-x64", "0.1.0", err));

    std::printf("%d/%d đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
