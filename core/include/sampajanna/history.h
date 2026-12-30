// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Lịch sử sức chứa pin: pin.csv bản 2 (đặc tả 02 mục 6.3). Thêm một ngày bằng appendLine; chỉ nén
// (ghi lại nguyên tử cả tệp) khi tệp là bản 1, dòng cuối bị cắt, hoặc có dòng cũ hơn keepDays + 30 ngày.
#pragma once
#include "sampajanna/datahealth.h"
#include "sampajanna/limits.h"
#include "sampajanna/types.h"
#include <string>
#include <vector>

namespace sj {

struct DayPoint {
    std::string date;               // YYYY-MM-DD, giờ địa phương của máy
    double fullWh = 0, designWh = 0;
    int cycles = -1;                // -1: máy không báo
    int estimated = -1;             // 1: Wh do ứng dụng quy đổi; 0: đo; -1: không rõ (dòng của bản 1)
};

struct HistoryData {
    std::vector<DayPoint> points;   // sắp theo ngày, trùng ngày giữ dòng sau cùng
    int fileVersion = 0;            // 0: không có tệp
    bool newerThanApp = false;      // tệp do bản mới hơn ghi: chỉ đọc
    bool tailDamaged = false;       // dòng cuối thiếu '\n' (bị cắt dở)
    int skippedLines = 0;           // dòng hỏng đã bỏ
};

class History {
public:
    explicit History(std::string path) : path_(std::move(path)) {}
    void attach(DataHealth* health, Logger* log) { health_ = health; log_ = log; }
    HistoryData loadData() const;
    std::vector<DayPoint> load() const { return loadData().points; }
    // Thêm điểm cho ngày 'date' nếu chưa có. Trả true nếu đã thêm và ghi được.
    bool addDay(const std::string& date, const Battery& b, int keepDays = kPinKeepDays);
    // Như addDay nhưng từ điểm đã dựng sẵn (Engine).
    bool addPoint(const DayPoint& p, int keepDays = kPinKeepDays);
    // Ghi lại nguyên tử cả tệp (bản 2), cắt điểm cũ hơn keepDays tính tới ngày 'today'.
    bool compact(const std::string& today, int keepDays = kPinKeepDays);
    void clear();
    static std::string defaultPath();
private:
    bool finish(bool ok, const char* what);
    std::string path_;
    DataHealth* health_ = nullptr;
    Logger* log_ = nullptr;
};

// Số ngày kể từ 1970-01-01 của chuỗi YYYY-MM-DD (không phụ thuộc múi giờ).
long daysFromDate(const std::string& ymd);

} // namespace sj
