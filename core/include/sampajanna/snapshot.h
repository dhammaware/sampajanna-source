// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Hoàn tất và kiểm hợp đồng của Snapshot (đặc tả 01 §2, 02 §1).
#pragma once
#include "sampajanna/types.h"
#include <string>
#include <vector>

namespace sj {

// Gọi cuối mỗi lần đọc: số trong phạm vi mà vẫn "chưa đọc" thành "máy không báo"; đặt status.
// `failedParts`: số phần (pin, nhiệt, tải) đọc lỗi hẳn.
void finalizeSnapshot(Snapshot& s, int failedParts = 0);

// Trình kiểm hợp đồng: trả danh sách lỗi (rỗng nếu đạt). Chạy trên mọi Reader thật ở CI (R-4).
std::vector<std::string> checkSnapshot(const Snapshot& s);

} // namespace sj
