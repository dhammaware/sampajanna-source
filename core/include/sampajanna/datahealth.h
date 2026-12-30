// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đếm lần ghi tệp dữ liệu thất bại liên tiếp (đặc tả 03 mục 6.3): từ 3 lần trở lên thì giao diện báo
// "Không lưu được ...". Ứng dụng không dừng khi ghi lỗi.
#pragma once
#include "sampajanna/logger.h"

namespace sj {

class DataHealth {
public:
    static constexpr int kDegradedAfter = 3;
    void onWrite(bool ok) { if (ok) consecutive_ = 0; else { ++consecutive_; ++totalFailures_; } }
    void set(int consecutive, int total) { consecutive_ = consecutive; totalFailures_ = total; }
    int consecutiveFailures() const { return consecutive_; }
    int totalFailures() const { return totalFailures_; }
    bool degraded() const { return consecutive_ >= kDegradedAfter; }
private:
    int consecutive_ = 0, totalFailures_ = 0;
};

} // namespace sj
