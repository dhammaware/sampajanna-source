// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Gói vá nhỏ của Sampajañña: bản kê (JSON) + chữ ký Ed25519 + mã băm SHA-256 từng tệp.
// Phần này chỉ KIỂM (bản kê, chữ ký, mã băm, đường dẫn, phiên bản); không tải, không ghi đĩa, không cài.
// Khoá bí mật ở máy người phát hành; ứng dụng chỉ giữ khoá công khai (patchkey.h).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sj {

struct PatchFile { std::string path; std::string sha256; uint64_t size = 0; };
struct PatchManifest {
    std::string app;          // luôn "sampajanna"
    std::string platform;     // sampajanna-win-x64, sampajanna-mac-arm64, ...
    std::string from, to;     // phiên bản đang chạy phải khớp from; to là phiên bản sau khi vá
    std::string notes, notesEn;
    std::vector<PatchFile> files;   // chỉ các tệp thay đổi
};

std::string sha256Hex(const void* data, size_t len);
bool base64Decode(const std::string& in, std::vector<uint8_t>& out);
// true nếu chữ ký (base64, 64 byte) đúng với manifestBytes dưới khoá công khai 32 byte.
bool verifyPatchSignature(const std::string& manifestBytes, const std::string& sigBase64, const uint8_t key[32]);
// Đường dẫn tương đối an toàn: không rỗng, không bắt đầu bằng / hay \\, không có "..", ổ đĩa hay ký tự điều khiển.
bool safePatchPath(const std::string& p);
// Phân tích bản kê; sai dạng thì trả false kèm mã lý do ASCII (err); chữ cho người dùng nằm ở app/i18n.
bool parsePatchManifest(const std::string& bytes, PatchManifest& out, std::string& err);
// Bản kê có dùng được cho máy này không: đúng app, đúng nền tảng, from khớp phiên bản đang chạy, to mới hơn from.
bool patchApplicable(const PatchManifest& m, const std::string& platform, const std::string& currentVersion, std::string& err);

} // namespace sj
