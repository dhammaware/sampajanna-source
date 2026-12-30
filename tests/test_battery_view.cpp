// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/battery_view.h"
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}
static const Source G = Source::BatteryGauge;

static Battery base() {
    Battery b; b.present = true;
    b.designWh = Reading<double>::measured(85.0, G);
    b.fullWh = Reading<double>::measured(78.4, G);       // 92%
    b.nowWh = Reading<double>::measured(38.4, G);
    b.onAc = Reading<bool>::measured(true, G);
    b.charging = Reading<bool>::measured(true, G);
    b.rateW = Reading<double>::measured(33.8, G);
    b.tempC = Reading<double>::measured(31, G);
    b.adapterW = Reading<double>::measured(65, G);
    return b;
}

int main() {
    Battery b = base();
    check(powerKind(b) == PowerKind::FastCharge, "củ 65 W đang sạc: sạc nhanh");
    check(batteryVerdict(b) == BatteryVerdict::Healthy, "pin 92%, 31 °C: khỏe");
    auto m = minutesLeft(b);
    check(m && *m == 71, "còn thiếu 40 Wh ở 33,8 W: khoảng 71 phút");

    b.adapterW = Reading<double>::measured(12, G); b.rateW = Reading<double>::measured(3.8, G);
    check(powerKind(b) == PowerKind::SlowCharge && batteryVerdict(b) == BatteryVerdict::SlowCharge, "củ 12 W: sạc chậm");

    b.adapterW = Reading<double>(); b.adapterW = Reading<double>::absent(Reason::NotReported);
    check(powerKind(b) == PowerKind::Charging, "không biết công suất củ: chỉ nói đang sạc");

    b = base(); b.charging = Reading<bool>::measured(false, G); b.rateW = Reading<double>::measured(-5.0, G); b.adapterW = Reading<double>::measured(5, G);
    check(powerKind(b) == PowerKind::WeakSource && batteryVerdict(b) == BatteryVerdict::WeakSource, "cắm 5 W mà pin xả: nguồn quá yếu");

    b = base(); b.tempC = Reading<double>::measured(44, G);
    check(batteryVerdict(b) == BatteryVerdict::Hot, "pin 44 °C: nóng");
    b.tempC = Reading<double>::measured(40, G);
    check(batteryVerdict(b) == BatteryVerdict::Healthy, "đúng 40 °C chưa tính nóng");

    b = base(); b.fullWh = Reading<double>::measured(66.3, G);   // 78%
    check(batteryVerdict(b) == BatteryVerdict::Aging, "78%: bắt đầu xuống cấp");

    b = base(); b.designWh = Reading<double>::absent(Reason::NotReported);
    check(batteryVerdict(b) == BatteryVerdict::NoData, "không biết sức chứa thiết kế: chưa đủ dữ liệu");

    Battery none;
    check(batteryVerdict(none) == BatteryVerdict::NoBattery && powerKind(none) == PowerKind::Unknown, "không có pin");

    b = base(); b.onAc = Reading<bool>::measured(false, G); b.charging = Reading<bool>::measured(false, G); b.rateW = Reading<double>::measured(-10.0, G);
    check(powerKind(b) == PowerKind::OnBattery, "rút điện: dùng pin");
    m = minutesLeft(b);
    check(m && *m == 230, "38,4 Wh ở 10 W: 230 phút");
    b.rateW = Reading<double>::measured(-0.2, G);
    check(!minutesLeft(b), "công suất quá nhỏ: không ước");
    b.rateW = Reading<double>::measured(-0.6, G);
    check(!minutesLeft(b), "ước quá 48 giờ: bỏ");

    b = base(); b.charging = Reading<bool>::measured(false, G); b.rateW = Reading<double>::measured(0.1, G);
    check(powerKind(b) == PowerKind::PluggedFull, "cắm điện không sạc không xả");

    std::vector<DayPoint> pts;
    DayPoint a; a.date = "2026-04-01"; a.designWh = 85; a.fullWh = 80.1; pts.push_back(a);   // 94,2%
    DayPoint z; z.date = "2026-12-01"; z.designWh = 85; z.fullWh = 78.4; pts.push_back(z);   // 92,2%
    auto d = healthDrop(pts);
    check(d && d->percent == 2 && d->months == 8, "giảm 2% trong 8 tháng");
    pts.back().date = "2026-04-20";
    check(!healthDrop(pts), "dưới 30 ngày: chưa đủ dữ liệu");
    check(!healthDrop({a}), "một điểm: chưa đủ dữ liệu");

    if (failures == 0) std::printf("battery_view: ok\n");
    return failures == 0 ? 0 : 1;
}
