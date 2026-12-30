// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Dấu hiệu một màu cho ứng dụng phổ biến (Sư yêu cầu 07/12/2026: symbol sắc nét, khoảng 30 hãng).
// Đây là ô chữ cái đầu trong khung bo góc, không phải logo của hãng: không sao chép logo thương hiệu.
#pragma once
#include <string>

namespace sj {

struct BrandMark {
    std::string brand;   // tên hiển thị, rỗng nếu không nhận ra
    char letter = 0;     // chữ cái trong ô, 0 nếu không có dấu hiệu
};

// Nhận diện theo tên tiến trình hoặc tên ứng dụng (không phân biệt hoa thường, bỏ đuôi .exe).
BrandMark brandOf(const std::string& appName);

} // namespace sj
