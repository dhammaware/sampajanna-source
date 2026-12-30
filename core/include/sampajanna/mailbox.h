// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Hộp thư lệnh từ giao diện sang Sampler (đặc tả 03 mục 3.5). Tối đa 64 lệnh; đầy thì bỏ lệnh cũ cùng loại;
// SetConfig hợp nhất; RefreshNow gộp; Shutdown luôn nhận.
#pragma once
#include "sampajanna/config.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <chrono>

namespace sj {

struct Command {
    enum Kind : unsigned char { SetConfig, SetVisible, CalibrationStart, CalibrationCancel, MarkAlertsSeen,
                                RefreshNow, CheckUpdateNow, Shutdown };
    Kind kind = RefreshNow;
    Config config;
    bool flag = false;
};

class MailBox {
public:
    static constexpr size_t kMax = 64;
    void post(const Command& c);
    // Lấy hết lệnh đang chờ, không chờ.
    std::deque<Command> drain();
    // Chờ tới hạn hoặc tới khi có lệnh. Trả true nếu có lệnh chờ.
    bool waitFor(std::chrono::milliseconds d);
    size_t size() const;
private:
    mutable std::mutex m_;
    std::condition_variable cv_;
    std::deque<Command> q_;
};

} // namespace sj
