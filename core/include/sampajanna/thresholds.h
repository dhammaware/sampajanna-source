// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Một chỗ duy nhất cho mọi ngưỡng (đặc tả 01 mục 4.3). Số "Clear" là độ trễ (hysteresis) tự đặt, chưa đo.
#pragma once

namespace sj::thr {

// Nhiệt CPU và giảm xung (health.cpp)
constexpr double kCpuWatchC = 85, kCpuCriticalC = 95, kCpuClearC = 82, kCpuCriticalClearC = 92;
constexpr double kThrottlePerf = 85, kThrottleClearPerf = 90, kBusyCpu = 50, kBusyClearCpu = 40;
// Pin, ổ đĩa, RAM
constexpr double kBatteryWornPct = 70, kBatteryWornClearPct = 72;
constexpr double kDiskWatchFrac = 0.05, kDiskInfoFrac = 0.10, kDiskClearFrac = 0.12;
constexpr double kRamWatchFrac = 0.92, kRamClearFrac = 0.88;
// Tab Pin (TK2 đặt TẠM 08/12/2026, chờ Sư chốt): dưới 80% sức chứa là "bắt đầu xuống cấp"; pin trên 40 °C là "đang nóng";
// củ sạc dưới 30 W là "sạc chậm" (máy xách tay thường cần 45 W trở lên để sạc nhanh).
constexpr double kBatteryAgingPct = 80, kBatteryHotC = 40, kAdapterFastW = 30, kRateNoiseW = 0.5;
constexpr int kLongPluggedDays = 3;
// "Máy nóng" của TopTracker: dùng riêng (tốc độ dưới 90%), khác ngưỡng cảnh báo ở trên
constexpr double kHotForTopPerf = 90;

// Màu chỉ số trên giao diện (Sư duyệt 05/12/2026 ở mẫu; tải và độ chai pin còn tạm, chốt khi thử số thật)
constexpr double kLoadAmberPct = 60, kLoadRedPct = 85;
constexpr double kTempAmberC = 55, kTempRedC = 70;

} // namespace sj::thr
