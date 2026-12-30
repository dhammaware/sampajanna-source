// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Nhịp lấy mẫu thích ứng theo nguồn điện (đặc tả hiệu quả tài nguyên 1.0 mục 4) và tự đo tài nguyên của chính
// ứng dụng (mục 9). Hàm thuần, không chạm Qt, dễ thử.
#pragma once
#include <cstdint>
#include "sampajanna/types.h"

namespace sj {

constexpr int kLowBatteryPercent = 20;      // cùng ngưỡng với việc hoãn kiểm bản mới
constexpr int kMaxAdaptedIntervalMs = 10 * 60 * 1000;

// Nhịp thực dùng (ms) từ nhịp cơ sở (ms). Chỉ kéo dài nhịp, không bao giờ rút ngắn.
//  - Đang xem (cửa sổ mở): giữ nguyên; chỉ pin dưới 20% đang xả thì gấp đôi.
//  - Chạy nền: đang xả pin gấp đôi; pin dưới 20% đang xả gấp bốn.
// Không có pin, đang cắm sạc, hoặc chưa đọc được trạng thái thì giữ nguyên.
int adaptedIntervalMs(int baseMs, bool visible, const Battery& b);

// ---- Tự đo (Self-Monitoring)
struct SelfUsage {
    double cpuSec = 0;          // tổng thời gian CPU của tiến trình (người dùng + hệ thống)
    uint64_t rssBytes = 0;      // bộ nhớ thường trú (Working Set trên Windows, phys_footprint trên macOS như Activity Monitor, RSS trên Linux)
};
bool readSelfUsage(SelfUsage& out);   // false nếu hệ điều hành không cho đọc

// % CPU (một lõi = 100) giữa hai lần đọc cách nhau dtSec giây; 0 nếu dữ liệu vô lý.
double selfCpuPercent(const SelfUsage& prev, const SelfUsage& cur, double dtSec);

// Có vượt ngân sách (CLAUDE.md "Ngân sách tài nguyên") không: nền > 1% CPU, đang mở > 2%, RSS > 200 MB.
bool selfOverBudget(double cpuPercent, uint64_t rssBytes, bool visible);

} // namespace sj
