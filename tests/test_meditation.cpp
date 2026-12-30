// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử chế độ hành thiền: im lặng, ngưỡng nóng, đếm lùi, quá tải kéo dài.
#include "sampajanna/meditation.h"
#include "sampajanna/power.h"
#include <cstdio>
using namespace sj;
static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main() {
    // Khung giờ: trong ngày và qua nửa đêm.
    MeditationConfig win;
    win.scheduleStartMin = 9 * 60; win.scheduleEndMin = 10 * 60 + 30;
    CHECK(inMeditationWindow(win, 9 * 60) && inMeditationWindow(win, 10 * 60 + 29));
    CHECK(!inMeditationWindow(win, 8 * 60 + 59) && !inMeditationWindow(win, 10 * 60 + 30));
    win.scheduleStartMin = 22 * 60; win.scheduleEndMin = 7 * 60;
    CHECK(inMeditationWindow(win, 23 * 60) && inMeditationWindow(win, 0) && inMeditationWindow(win, 6 * 60 + 59));
    CHECK(!inMeditationWindow(win, 7 * 60) && !inMeditationWindow(win, 12 * 60));
    win.scheduleStartMin = win.scheduleEndMin = 5 * 60;
    CHECK(!inMeditationWindow(win, 5 * 60));

    MeditationConfig c; c.actAtC = 95.0;   // các phép thử dưới đây viết cho ngưỡng 95; ngưỡng khác thử ở cuối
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

    // HotWatcher: bíp một lần mỗi đợt.
    using K = HotStep::Kind;
    MeditationConfig h; h.actAtC = 95.0; HotWatcher w;
    CHECK(w.update(h, true, 91, 0).beep);
    CHECK(!w.update(h, true, 92, 30).beep);
    CHECK(!w.update(h, true, 88, 60).beep);
    CHECK(!w.update(h, true, 91, 90).beep);      // dao động sát ngưỡng: vẫn cùng đợt
    CHECK(!w.update(h, true, 80, 120).beep);
    CHECK(w.update(h, true, 91, 150).beep);
    // Đếm lùi đủ 60 giây rồi mới làm, một lần mỗi đợt.
    h.meditating = true; h.hotAction = HotAction::Sleep;
    HotWatcher w2;
    HotStep s = w2.update(h, true, 96, 100); CHECK(s.kind == K::Counting && s.secondsLeft == 60 && !s.beep);
    for (int i = 1; i < 60; ++i) CHECK(w2.update(h, true, 96, 100 + i).kind == K::Counting);
    s = w2.update(h, true, 96, 160); CHECK(s.kind == K::Act && s.action == HotAction::Sleep);
    CHECK(w2.update(h, true, 97, 161).kind == K::Idle);
    // Huỷ: thôi cho tới khi nguội hẳn.
    HotWatcher w3;
    CHECK(w3.update(h, true, 96, 0).kind == K::Counting); w3.cancel();
    CHECK(w3.update(h, true, 96, 1).kind == K::Idle);
    CHECK(w3.update(h, true, 93, 2).kind == K::Idle);
    CHECK(w3.update(h, true, 96, 3).kind == K::Idle);
    CHECK(w3.update(h, true, 85, 4).kind == K::Idle);
    CHECK(w3.update(h, true, 96, 5).kind == K::Counting);
    // Nguội, mất số đo, tắt chế độ, hay máy vừa ngủ (hở giờ) giữa lúc đếm: bỏ.
    CHECK(w3.update(h, true, 94, 6).kind == K::Abort);
    CHECK(w3.update(h, true, 96, 7).kind == K::Counting);
    CHECK(w3.update(h, false, 0, 8).kind == K::Abort);
    CHECK(w3.update(h, true, 96, 9).kind == K::Counting);
    h.meditating = false; CHECK(w3.update(h, true, 96, 10).kind == K::Abort);
    h.meditating = true;
    CHECK(w3.update(h, true, 96, 11).kind == K::Counting);
    CHECK(w3.update(h, true, 96, 500).kind == K::Abort);
    s = w3.update(h, true, 96, 501); CHECK(s.kind == K::Counting && s.secondsLeft == 60);
    // Chỉ hiện chữ: không bao giờ đếm.
    h.hotAction = HotAction::TextOnly; HotWatcher w4;
    CHECK(w4.update(h, true, 99, 0).kind == K::Idle);

    // Giảm tải: hạ ở 95 độ, giữ tới khi nguội dưới 80; tắt hành thiền hay mất số đo thì trả.
    h.hotAction = HotAction::Throttle; HotWatcher w5;
    CHECK(w5.update(h, true, 94, 0).kind == K::Idle);
    CHECK(w5.update(h, true, 95, 1).kind == K::Throttle);
    CHECK(w5.update(h, true, 96, 2).kind == K::Idle);
    CHECK(w5.update(h, true, 80, 3).kind == K::Idle);
    CHECK(w5.update(h, true, 79, 4).kind == K::Release);
    CHECK(w5.update(h, true, 96, 5).kind == K::Throttle);
    CHECK(w5.update(h, false, 0, 6).kind == K::Release);
    CHECK(w5.update(h, true, 96, 7).kind == K::Throttle);
    h.meditating = false; CHECK(w5.update(h, true, 96, 8).kind == K::Release);
    // Đang đếm lùi mà đổi sang Giảm tải: đóng khung trước, lần sau mới hạ.
    h.meditating = true; h.hotAction = HotAction::Sleep; HotWatcher w6;
    CHECK(w6.update(h, true, 96, 0).kind == K::Counting);
    h.hotAction = HotAction::Throttle;
    CHECK(w6.update(h, true, 96, 1).kind == K::Abort);
    CHECK(w6.update(h, true, 96, 2).kind == K::Throttle);
    // Mức CPU: không nâng mức người dùng đã hạ; không ghi đè số người dùng tự đổi.
    power::CpuLimit o; o.ac = 100; o.dc = 50;
    CHECK(power::throttled(o).ac == 70 && power::throttled(o).dc == 50);
    CHECK(power::restored(o, power::throttled(o)).ac == 100 && power::restored(o, power::throttled(o)).dc == 50);
    power::CpuLimit user = power::throttled(o); user.ac = 85;
    CHECK(power::restored(o, user).ac == 85);

    // Ngưỡng nhiệt người dùng chọn (80, 85, 90, 95): mặc định 90; đổi ngưỡng thì mốc làm việc và mốc trả đổi theo.
    CHECK(MeditationConfig().actAtC == 90.0);
    {
        MeditationConfig g; g.meditating = true; g.hotAction = HotAction::Throttle; g.actAtC = 80;
        HotWatcher gw;
        CHECK(gw.update(g, true, 79, 0).kind == K::Idle);
        CHECK(gw.update(g, true, 80, 1).kind == K::Throttle);
        CHECK(gw.update(g, true, 66, 2).kind == K::Idle);      // chưa dưới 80 - 15 = 65
        CHECK(gw.update(g, true, 64, 3).kind == K::Release);
        g.actAtC = 90; HotWatcher gw2;
        CHECK(gw2.update(g, true, 89, 0).kind == K::Idle);
        CHECK(gw2.update(g, true, 90, 1).kind == K::Throttle);
    }

    std::printf("%d/%d dat\n", total - fails, total);
    return fails ? 1 : 0;
}
