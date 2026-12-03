// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Lịch sử pin: mỗi ngày một dòng trong tệp CSV ở thư mục người dùng. Không gửi đi đâu.
// Tự cắt dòng cũ hơn 2 năm; người dùng xoá được cả tệp.
#pragma once
#include "sampajanna/types.h"
#include <string>
#include <vector>

namespace sj {

struct DayPoint { std::string date; double fullWh = 0, designWh = 0; int cycles = -1; };

class History {
public:
    explicit History(std::string path) : path_(std::move(path)) {}
    std::vector<DayPoint> load() const;
    // Thêm điểm cho ngày 'date' (YYYY-MM-DD) nếu chưa có; cắt điểm cũ hơn 'keepDays'.
    bool addDay(const std::string& date, const Battery& b, int keepDays = 730);
    void clear();
    static std::string defaultPath();
private:
    std::string path_;
};

} // namespace sj
