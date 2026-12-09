// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Khoá CÔNG KHAI Ed25519 để kiểm chữ ký gói vá Sampajañña. Khoá bí mật chỉ ở máy người phát hành.
// CHƯA ĐẶT: toàn số 0 nghĩa là chưa có khoá, mọi chữ ký bị từ chối. Sư sinh khoá bằng
// `python3 tools/release/sj_patch.py keygen` trên máy Sư rồi dán khoá công khai vào đây ở PR riêng.
#pragma once
#include <cstdint>
namespace sj {
inline constexpr uint8_t kPatchPublicKey[32] = {0};
inline bool patchKeyIsSet() { for (uint8_t b : kPatchPublicKey) if (b) return true; return false; }
}
