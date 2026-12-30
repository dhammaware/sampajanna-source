// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tab Pin: biến số đo thật thành câu kết luận, trạng thái nguồn điện, thời gian còn lại và mức giảm sức chứa.
// Giao diện chỉ ghép chữ từ các mã này; số nào máy không báo thì không đoán (trả trống).
#pragma once
#include "sampajanna/history.h"
#include "sampajanna/types.h"
#include <optional>
#include <vector>

namespace sj {

enum class BatteryVerdict : unsigned char {
    NoBattery,    // máy không có pin
    NoData,       // chưa biết sức chứa (máy không báo)
    Healthy,
    Aging,        // sức chứa dưới kBatteryAgingPct
    Hot,          // nhiệt độ pin trên kBatteryHotC
    WeakSource,   // cắm điện mà pin vẫn xả
    SlowCharge    // đang sạc bằng củ dưới kAdapterFastW
};

// Thứ tự ưu tiên: nóng, nguồn yếu, xuống cấp, sạc chậm, thiếu số, khỏe.
BatteryVerdict batteryVerdict(const Battery& b);

enum class PowerKind : unsigned char {
    Unknown,      // máy không báo cắm hay không
    OnBattery,    // đang dùng pin
    FastCharge,   // đang sạc, củ từ kAdapterFastW trở lên
    SlowCharge,   // đang sạc, củ dưới kAdapterFastW
    Charging,     // đang sạc, máy không báo công suất củ
    PluggedFull,  // cắm điện, không sạc, không xả (pin đầy hoặc giữ mức)
    WeakSource    // cắm điện nhưng pin vẫn xả
};
PowerKind powerKind(const Battery& b);

// Số phút đến đầy (đang sạc) hoặc đến cạn (đang xả); trống khi chưa đủ số hoặc công suất quá nhỏ để ước.
std::optional<int> minutesLeft(const Battery& b);

struct HealthDrop {
    int percent = 0;   // số điểm phần trăm sức chứa đã giảm so với lần ghi đầu (không âm)
    int months = 0;    // khoảng thời gian, làm tròn tháng (từ 1)
};
// Cần lịch sử ít nhất kDropMinDays ngày; không đủ thì trống ("chưa đủ dữ liệu").
constexpr int kDropMinDays = 30;
std::optional<HealthDrop> healthDrop(const std::vector<DayPoint>& points);

} // namespace sj
