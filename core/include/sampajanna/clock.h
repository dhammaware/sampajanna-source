// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đồng hồ thử được (đặc tả 02 mục 3). Bản này chỉ có hai hàm cần cho S5; giờ địa phương và giờ khởi động
// hệ điều hành thêm ở bước cần tới (S8). Thử dùng FakeClock trong tests.
#pragma once
#include <cstdint>
#include <string>

namespace sj {

// Giờ địa phương theo đồng hồ treo tường (đã tính múi giờ và giờ mùa hè).
struct LocalTm {
    int year = 1970, month = 1, day = 1, hour = 0, minute = 0, second = 0;
    int minutesOfDay() const { return hour * 60 + minute; }
    std::string dateIso() const;            // YYYY-MM-DD
};

class Clock {
public:
    virtual ~Clock() = default;
    virtual int64_t nowUnix() const = 0;    // giây Unix UTC
    virtual int64_t steadyMs() const = 0;   // đơn điệu, để đo khoảng thời gian
    // Giờ địa phương của một thời điểm Unix. Mặc định theo múi giờ của máy; bản giả có thể ghi đè.
    virtual LocalTm local(int64_t unixSeconds) const;
    // Lúc hệ điều hành khởi động (giây Unix UTC); 0 nếu không biết.
    virtual int64_t bootTime() const { return 0; }
};

class SystemClock final : public Clock {
public:
    int64_t nowUnix() const override;
    int64_t steadyMs() const override;
    int64_t bootTime() const override;
};

} // namespace sj
