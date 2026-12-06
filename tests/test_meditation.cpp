// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
// Thử chế độ hành thiền: im lặng, ngưỡng nóng, đếm lùi, quá tải kéo dài.
#include "sampajanna/meditation.h"
#include <cstdio>
using namespace sj;
static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main() {
    MeditationConfig c;
    // Ngoài lúc hành thiền: 89 độ không báo tiếng, 90 độ báo tiếng; có thông báo nổi.
    Decision d = decideHot(c, 89.9, 0); CHECK(!d.beep && d.popup && !d.silent && d.countdown < 0);
    d = decideHot(c, 90.0, 0); CHECK(d.beep && d.popup);
    c.beepWhenHot = false; d = decideHot(c, 99, 0); CHECK(!d.beep && d.popup);
    c.beepWhenHot = true;

    // Đang hành thiền: im lặng hoàn toàn dù rất nóng.
    c.meditating = true;
    d = decideHot(c, 99.0, 0); CHECK(d.silent && !d.beep && !d.popup);
    // Dưới 95 độ chưa làm gì.
    d = decideHot(c, 94.9, 100); CHECK(d.silent && d.countdown < 0);
    // Giảm tải (mặc định): làm ngay, không đếm lùi.
    d = decideHot(c, 95.0, 0); CHECK(d.act == HotAction::Throttle && d.countdown == 0);
    // Chỉ hiện chữ: không làm gì cả.
    c.hotAction = HotAction::TextOnly; d = decideHot(c, 99, 500); CHECK(d.countdown < 0);
    // Ngủ và ngủ đông: đếm lùi 60 giây, nóng liên tục đủ rồi mới làm.
    c.hotAction = HotAction::Sleep;
    d = decideHot(c, 96, 0); CHECK(d.act == HotAction::Sleep && d.countdown == 60);
    d = decideHot(c, 96, 45); CHECK(d.countdown == 15);
    d = decideHot(c, 96, 60); CHECK(d.countdown == 0);
    d = decideHot(c, 96, 400); CHECK(d.countdown == 0);
    c.hotAction = HotAction::Hibernate; d = decideHot(c, 96, 10); CHECK(d.act == HotAction::Hibernate && d.countdown == 50);

    // Quá tải: dưới 5 phút không báo, đủ 5 phút báo MỘT lần, hạ xuống rồi quá lại thì báo lại.
    MeditationConfig m; OverloadTracker t;
    CHECK(!t.update(m, 95, 10, 0));
    CHECK(!t.update(m, 95, 10, 299));
    CHECK(t.update(m, 95, 10, 300));
    CHECK(!t.update(m, 95, 10, 600));      // đã báo trong đợt này
    CHECK(!t.update(m, 50, 10, 650));      // hạ xuống: đợt mới
    CHECK(!t.update(m, 10, 92, 700));      // CPU quá tải: đếm lại từ 700
    CHECK(!t.update(m, 10, 92, 999));
    CHECK(t.update(m, 10, 92, 1000));
    // Chớp hạ xuống giữa chừng thì phải đếm lại từ đầu.
    OverloadTracker t2;
    CHECK(!t2.update(m, 95, 0, 0)); CHECK(!t2.update(m, 50, 0, 200)); CHECK(!t2.update(m, 95, 0, 250)); CHECK(!t2.update(m, 95, 0, 500));
    CHECK(t2.update(m, 95, 0, 550));

    std::printf("%d/%d dat\n", total - fails, total);
    return fails ? 1 : 0;
}
