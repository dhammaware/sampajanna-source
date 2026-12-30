// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/adapt.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static sj::Battery bat(bool present, bool onAc, double pct, bool haveAc = true, bool havePct = true) {
    sj::Battery b;
    b.present = present;
    if (haveAc) b.onAc.v = onAc;
    if (havePct) b.percent.v = pct;
    return b;
}

int main() {
    // Máy bàn (không pin) và đang cắm sạc: giữ nguyên.
    CHECK(sj::adaptedIntervalMs(60000, false, bat(false, false, 0)) == 60000);
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, true, 50)) == 60000);
    // Chưa biết nguồn điện: giữ nguyên.
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, false, 50, false)) == 60000);
    // Nền, xả pin: gấp đôi; pin thấp: gấp bốn.
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, false, 50)) == 120000);
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, false, 19)) == 240000);
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, false, 20)) == 120000);
    // Pin thấp nhưng chưa biết phần trăm: coi như chưa thấp.
    CHECK(sj::adaptedIntervalMs(60000, false, bat(true, false, 0, true, false)) == 120000);
    // Đang xem: giữ nguyên, chỉ pin thấp mới gấp đôi.
    CHECK(sj::adaptedIntervalMs(5000, true, bat(true, false, 60)) == 5000);
    CHECK(sj::adaptedIntervalMs(5000, true, bat(true, false, 10)) == 10000);
    // Có trần 10 phút.
    CHECK(sj::adaptedIntervalMs(300000, false, bat(true, false, 10)) == sj::kMaxAdaptedIntervalMs);
    // Nhịp cơ sở đã quá trần thì không bị cắt ngắn.
    CHECK(sj::adaptedIntervalMs(900000, false, bat(true, false, 10)) >= 900000);
    // Không bao giờ rút ngắn.
    CHECK(sj::adaptedIntervalMs(1000, true, bat(true, true, 5)) == 1000);
    CHECK(sj::adaptedIntervalMs(0, false, bat(true, false, 5)) == 0);

    // Tự đo.
    sj::SelfUsage a, b;
    a.cpuSec = 10; b.cpuSec = 10.3;
    CHECK(sj::selfCpuPercent(a, b, 60) > 0.49 && sj::selfCpuPercent(a, b, 60) < 0.51);
    CHECK(sj::selfCpuPercent(b, a, 60) == 0);   // đồng hồ lùi
    CHECK(sj::selfCpuPercent(a, b, 0) == 0);
    CHECK(!sj::selfOverBudget(0.9, 50ull << 20, false));
    CHECK(sj::selfOverBudget(1.1, 50ull << 20, false));
    CHECK(!sj::selfOverBudget(1.1, 50ull << 20, true));
    CHECK(sj::selfOverBudget(2.1, 50ull << 20, true));
    CHECK(sj::selfOverBudget(0.1, 300ull << 20, false));
    // Đọc thật: tiến trình đang chạy phải có RSS dương.
    sj::SelfUsage u;
    CHECK(sj::readSelfUsage(u));
    CHECK(u.rssBytes > 0);
    CHECK(u.cpuSec >= 0);

    if (failures == 0) std::printf("adapt: ok\n");
    return failures == 0 ? 0 : 1;
}
