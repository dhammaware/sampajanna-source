// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/quiet.h"
#include <ctime>

namespace sj {

bool inQuietHours(const LocalTm& now, const Config& c) {
    if (!c.quietEnabled) return false;
    const int m = now.minutesOfDay(), s = c.quietStartMin, e = c.quietEndMin;
    if (s == e) return false;
    if (s < e) return m >= s && m < e;
    return m >= s || m < e;
}

int64_t quietEndsAt(int64_t nowUnix, const Clock& clock, const Config& c) {
    const LocalTm n = clock.local(nowUnix);
    std::tm t{};
    t.tm_year = n.year - 1900; t.tm_mon = n.month - 1; t.tm_mday = n.day;
    t.tm_hour = c.quietEndMin / 60; t.tm_min = c.quietEndMin % 60; t.tm_sec = 0;
    t.tm_isdst = -1;
    // chưa tới giờ kết thúc hôm nay (đang yên tĩnh sau nửa đêm) thì lấy hôm nay; không thì sang ngày kế
    if (n.minutesOfDay() >= c.quietEndMin) t.tm_mday += 1;
    const std::time_t r = std::mktime(&t);
    return r == std::time_t(-1) ? 0 : int64_t(r);
}

} // namespace sj
