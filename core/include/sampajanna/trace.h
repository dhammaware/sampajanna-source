// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đường biến thiên kiểu điện tim (Sư yêu cầu 07/12/2026): mỗi điểm mang độ thay đổi tức thì so
// với điểm trước, và được đánh dấu khi thay đổi vượt ngưỡng. Thuần logic, không vẽ.
#pragma once
#include <cstdint>
#include <vector>

namespace sj {

struct TracePoint {
    int64_t t = 0;        // Unix giây
    double value = 0;     // giá trị đo (ví dụ % pin, W)
};

struct TraceStep {
    int64_t t = 0;
    double value = 0;
    double delta = 0;     // thay đổi so với điểm trước (0 ở điểm đầu)
    bool spike = false;   // |delta| >= ngưỡng
};

// Tính độ thay đổi tức thì. Điểm không theo thứ tự thời gian bị bỏ qua.
std::vector<TraceStep> instantChanges(const std::vector<TracePoint>& pts, double spikeThreshold);

} // namespace sj
