// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Hiệu suất (Sư yêu cầu 07/12/2026): tóm tắt CPU, RAM, ổ đĩa, nhiệt trong một khoảng thời gian.
// Thuần logic: bỏ mẫu thiếu, không đoán giá trị thiếu. Vẽ đồ thị nằm ở lớp app.
#pragma once
#include <cstdint>
#include <vector>

namespace sj {

struct PerfSample {
    int64_t t = 0;              // Unix giây
    double cpuPct = -1;         // % CPU; âm: không đo được
    double ramPct = -1;         // % RAM đang dùng
    double diskBytesPerSec = -1;
    double tempC = -1;          // độ C; âm: máy không báo
    double diskPct = -1;        // % ổ hệ thống đã dùng
    double selfCpuPct = -1;     // % CPU của chính Sampajañña (một lõi = 100)
    double selfRamMb = -1;      // RAM thường trú của chính Sampajañña, MB
};

struct MetricSummary {
    int n = 0;                  // số mẫu hợp lệ
    double min = 0, avg = 0, max = 0;
    int64_t maxAt = 0;          // thời điểm đạt mức cao nhất
};

struct PerfSummary {
    MetricSummary cpu, ram, disk, temp;
};

// Tóm tắt các mẫu có t trong [fromT, toT]. Mẫu thiếu (âm) của từng chỉ số bị bỏ riêng.
PerfSummary summarizePerf(const std::vector<PerfSample>& samples, int64_t fromT, int64_t toT);

} // namespace sj
