// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử Reading<T> và hợp đồng Reader (S3): R-1, R-3, R-4, R-5.
#include "sampajanna/reader.h"
#include "sampajanna/snapshot.h"
#include <chrono>
#include <cstdio>
#include <thread>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// R-1: valid() đúng cho mọi tổ hợp hợp lệ, sai cho tổ hợp sai
static void testR1() {
    CHECK(Reading<double>::measured(1.0, Source::CpuSensor).valid());
    CHECK(Reading<double>::estimated(1.0, Source::Derived).valid());
    CHECK(Reading<double>::measured(1.0, Source::OsCounters, kLimRelative).valid());
    const Reason all[] = {Reason::NotReported, Reason::OsDenied, Reason::NeedsAdmin, Reason::NeedsVendor,
                          Reason::NotSupportedHere, Reason::ReadFailed, Reason::NotRead};
    for (Reason r : all) CHECK(Reading<int>::absent(r).valid());
    CHECK(!Reading<int>::absent(Reason::None).valid());          // trống mà không có lý do
    Reading<int> bad = Reading<int>::measured(3, Source::OsCounters);
    bad.missing = Reason::NotReported;                           // có số mà còn lý do thiếu
    CHECK(!bad.valid());
    Reading<int> bare; bare = 5;                                 // số gán trần: nguồn None
    CHECK(bare.has() && !bare.valid());
    Reading<int> gone = Reading<int>::absent(Reason::NotReported);
    gone.limits = kLimRelative;                                  // không số mà có giới hạn
    CHECK(!gone.valid());
    Reading<int> est = Reading<int>::absent(Reason::NotRead);
    est.quality = Quality::Estimated;                            // ước tính mà không số
    CHECK(!est.valid());
    CHECK(Reading<int>().valueOr(7) == 7 && Reading<int>::measured(2, Source::SysInfo).valueOr(7) == 2);
    CHECK(!Reading<int>() && bool(Reading<int>::measured(0, Source::SysInfo)));
}

// R-3: sáu loại số đo của tài liệu 03 ánh xạ đúng sang bốn trục
static void testR3() {
    auto dd = Reading<double>::measured(1, Source::BatteryGauge);                 // ĐĐ
    CHECK(dd.has() && dd.quality == Quality::Measured && dd.limits == 0);
    auto mp = Reading<double>::measured(1, Source::AcpiZone, kLimSensorUncertain); // MP
    CHECK(mp.has() && mp.limits != 0);
    auto est = Reading<double>::estimated(1, Source::Derived);                     // ước tính
    CHECK(est.has() && est.quality == Quality::Estimated);
    CHECK(Reading<double>::absent(Reason::NotReported).missing == Reason::NotReported);        // KTC
    CHECK(Reading<double>::absent(Reason::NotSupportedHere).missing == Reason::NotSupportedHere); // KH
    CHECK(Reading<double>::absent(Reason::NeedsAdmin).missing == Reason::NeedsAdmin);          // QT
    CHECK(Reading<double>::absent(Reason::NeedsVendor).missing == Reason::NeedsVendor);        // NSX
}

// R-5: Snapshot::status theo số phần đọc lỗi; phần chưa đọc thành "máy không báo"
static void testR5() {
    Snapshot s; s.unixTime = 1;
    finalizeSnapshot(s, 0);
    CHECK(s.status == ReadStatus::Ok);
    CHECK(s.battery.percent.missing == Reason::NotReported && s.load.cpuPercent.missing == Reason::NotReported);
    CHECK(checkSnapshot(s).empty());
    finalizeSnapshot(s, 1); CHECK(s.status == ReadStatus::Partial);
    finalizeSnapshot(s, 3); CHECK(s.status == ReadStatus::Failed);
    Snapshot t; t.unixTime = 1; t.battery.percent = 50.0;        // gán trần: sai hợp đồng
    CHECK(!checkSnapshot(t).empty());
    Snapshot u; u.unixTime = 1; u.battery.percent = Reading<double>::measured(120, Source::BatteryGauge);
    CHECK(!checkSnapshot(u).empty());                            // ngoài 0..100
    Snapshot w; w.unixTime = 0; CHECK(!checkSnapshot(w).empty()); // thiếu thời gian
}

// R-4: mọi Reader thật trả Snapshot hợp lệ theo hợp đồng (trên CI phần lớn là "máy không báo", nhưng phải hợp lệ)
static void testR4() {
    auto r = makeReader();
    CHECK(r != nullptr);
    if (!r) return;
    for (int i = 0; i < 3; ++i) {
        const Snapshot s = r->read();
        const auto errs = checkSnapshot(s);
        for (const auto& e : errs) std::printf("hop dong: %s\n", e.c_str());
        CHECK(errs.empty());
        CHECK(s.scope == Scope::All && s.status != ReadStatus::Failed);
        CHECK(s.load.ramTotal.has() && s.load.ramTotal.source == Source::OsCounters);   // RAM luôn đọc được
        if (i < 2) std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
}

int main() {
    testR1(); testR3(); testR5(); testR4();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
