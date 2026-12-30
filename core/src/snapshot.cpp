// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/snapshot.h"

namespace sj {
namespace {

template <class T> void fill(Reading<T>& r) {
    if (!r.has() && r.missing == Reason::NotRead) r.missing = Reason::NotReported;
}

template <class T> void check(std::vector<std::string>& out, const char* name, const Reading<T>& r) {
    if (!r.valid()) out.push_back(std::string("invalid Reading: ") + name);
    if (r.quality == Quality::Estimated && !r.has()) out.push_back(std::string("estimated without value: ") + name);
}

} // namespace

void finalizeSnapshot(Snapshot& s, int failedParts) {
    Battery& b = s.battery;
    fill(b.percent); fill(b.charging); fill(b.onAc); fill(b.designWh); fill(b.fullWh);
    fill(b.nowWh); fill(b.rateW); fill(b.adapterW); fill(b.tempC); fill(b.cycles);
    Thermal& t = s.thermal;
    fill(t.cpuC); fill(t.zoneC); fill(t.perfPercent); fill(t.osLevel);
    Load& l = s.load;
    fill(l.cpuPercent); fill(l.ramUsed); fill(l.ramTotal); fill(l.diskFree); fill(l.diskTotal);
    s.status = failedParts <= 0 ? ReadStatus::Ok : (failedParts >= 3 ? ReadStatus::Failed : ReadStatus::Partial);
}

std::vector<std::string> checkSnapshot(const Snapshot& s) {
    std::vector<std::string> e;
    if (s.unixTime <= 0) e.push_back("unixTime not set");
    const Battery& b = s.battery;
    check(e, "battery.percent", b.percent); check(e, "battery.charging", b.charging);
    check(e, "battery.onAc", b.onAc); check(e, "battery.designWh", b.designWh);
    check(e, "battery.fullWh", b.fullWh); check(e, "battery.nowWh", b.nowWh);
    check(e, "battery.rateW", b.rateW); check(e, "battery.adapterW", b.adapterW); check(e, "battery.tempC", b.tempC);
    check(e, "battery.cycles", b.cycles);
    const Thermal& t = s.thermal;
    check(e, "thermal.cpuC", t.cpuC); check(e, "thermal.zoneC", t.zoneC);
    check(e, "thermal.perfPercent", t.perfPercent); check(e, "thermal.osLevel", t.osLevel);
    const Load& l = s.load;
    check(e, "load.cpuPercent", l.cpuPercent); check(e, "load.ramUsed", l.ramUsed);
    check(e, "load.ramTotal", l.ramTotal); check(e, "load.diskFree", l.diskFree);
    check(e, "load.diskTotal", l.diskTotal);
    if (b.percent.has() && (*b.percent < 0 || *b.percent > 100)) e.push_back("battery.percent outside 0..100");
    if (l.ramUsed.has() && l.ramTotal.has() && *l.ramUsed > *l.ramTotal) e.push_back("ramUsed greater than ramTotal");
    return e;
}

} // namespace sj
