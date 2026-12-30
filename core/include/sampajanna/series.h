// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Gom chuỗi đo thành các ô đều nhau để vẽ đồ thị mượt (Sư duyệt mẫu 07/12/2026).
#pragma once
#include <cstdint>
#include <vector>
#include "sampajanna/trace.h"

namespace sj {

// Chia khoảng [fromT, toT) thành n ô đều; mỗi ô lấy trung bình các điểm rơi vào đó.
// Ô không có điểm nào là NaN (để đồ thị hở chỗ đó, không nội suy).
// Điểm ngoài khoảng bị bỏ. n <= 0 hoặc toT <= fromT trả về rỗng.
std::vector<double> bucketAverages(const std::vector<TracePoint>& pts, int64_t fromT, int64_t toT, int n);

} // namespace sj
