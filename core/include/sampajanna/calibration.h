// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Hiệu chuẩn pin: nhận ra lúc cần và theo dõi bốn bước bằng số đọc thật.
//   1. Sạc đầy 100%, cắm thêm 2 giờ.
//   2. Rút sạc, dùng đến khi máy tự ngủ đông ở 5%.
//   3. Nghỉ ít nhất 3 giờ.
//   4. Sạc liền một lần lên 100%, không rút giữa chừng.
// Đề nghị khi số % lệch (máy tắt lúc còn báo pin, hoặc % nhảy bất thường); tối đa 90 ngày một lần.
#pragma once
#include "sampajanna/types.h"
#include <string>

namespace sj {

enum class CalStep { Idle, ChargeFull, Discharge, Rest, Recharge, Done, Aborted };

struct CalState {
    CalStep step = CalStep::Idle;
    int64_t stepStart = 0;        // giờ bắt đầu bước (unix)
    int64_t fullSince = -1;       // bước 1: lúc đạt 100% khi cắm sạc (-1: chưa đạt)
    double fullWhBefore = 0;      // sức chứa đầy trước khi hiệu chuẩn
    double fullWhAfter = 0;
    int64_t lastDone = 0;         // lần hiệu chuẩn xong gần nhất
    std::string abortReason;
};

class Calibration {
public:
    static constexpr int kHoldFullSec = 2 * 3600;
    static constexpr int kRestSec = 3 * 3600;
    static constexpr double kHibernatePercent = 5.0;
    static constexpr int kMinIntervalDays = 90;

    explicit Calibration(CalState st = {}) : st_(st) {}
    const CalState& state() const { return st_; }

    // Có nên đề nghị không: số % lệch và đã quá 90 ngày từ lần trước.
    bool shouldSuggest(int64_t now, bool gaugeDriftDetected) const;
    void start(int64_t now, const Battery& b);
    void cancel(const std::string& why);
    void update(int64_t now, const Battery& b); // gọi mỗi lần đọc số liệu
private:
    void go(CalStep s, int64_t now) { st_.step = s; st_.stepStart = now; }
    CalState st_;
};

// Phát hiện số % lệch: máy mất điện (tắt đột ngột) khi lần đọc cuối còn báo >= 8%,
// hoặc % tụt > 15 điểm giữa hai lần đọc cách nhau dưới 2 phút.
bool gaugeDrift(double lastPercentBeforeShutdown, bool unexpectedShutdown,
                double prevPercent, double curPercent, int secondsBetween);

} // namespace sj
