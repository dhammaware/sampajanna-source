// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đồng hồ thử được (đặc tả 02 mục 3). Bản này chỉ có hai hàm cần cho S5; giờ địa phương và giờ khởi động
// hệ điều hành thêm ở bước cần tới (S8). Thử dùng FakeClock trong tests.
#pragma once
#include <cstdint>

namespace sj {

class Clock {
public:
    virtual ~Clock() = default;
    virtual int64_t nowUnix() const = 0;    // giây Unix UTC
    virtual int64_t steadyMs() const = 0;   // đơn điệu, để đo khoảng thời gian
};

class SystemClock final : public Clock {
public:
    int64_t nowUnix() const override;
    int64_t steadyMs() const override;
};

} // namespace sj
