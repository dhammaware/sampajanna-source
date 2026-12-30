// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Khoá CÔNG KHAI Ed25519 để kiểm chữ ký gói vá Sampajañña (Sư tạo 09/12/2026; khoá bí mật chỉ ở máy Sư, không nằm trong kho).
// Base64: aPepFfa4jFy09lu9dKL1zn2uGDUbmr+tm+1oyQp3dlA=
// Toàn số 0 nghĩa là chưa có khoá và mọi chữ ký bị từ chối.
#pragma once
#include <cstdint>
namespace sj {
inline constexpr uint8_t kPatchPublicKey[32] = {0x68, 0xf7, 0xa9, 0x15, 0xf6, 0xb8, 0x8c, 0x5c, 0xb4, 0xf6, 0x5b, 0xbd, 0x74, 0xa2, 0xf5, 0xce, 0x7d, 0xae, 0x18, 0x35, 0x1b, 0x9a, 0xbf, 0xad, 0x9b, 0xed, 0x68, 0xc9, 0x0a, 0x77, 0x76, 0x50};
inline bool patchKeyIsSet() { for (uint8_t b : kPatchPublicKey) if (b) return true; return false; }
}
