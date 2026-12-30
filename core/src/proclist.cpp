// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/proclist.h"
#include <algorithm>

namespace sj {

static double valueOf(const AppLoad& a, SortKey k) {
    switch (k) {
        case SortKey::Score: return a.score;
        case SortKey::Cpu:   return a.cpuPercent;
        case SortKey::Gpu:   return a.gpuPercent;
        case SortKey::Ram:   return double(a.ramBytes);
        case SortKey::Io:    return a.ioBytesPerSec;
        case SortKey::Name:  return 0; // xử lý riêng
    }
    return 0;
}

void sortAppLoads(std::vector<AppLoad>& apps, const std::vector<SortSpec>& keys) {
    std::stable_sort(apps.begin(), apps.end(), [&](const AppLoad& x, const AppLoad& y) {
        for (const auto& s : keys) {
            if (s.key == SortKey::Name) {
                if (x.app != y.app) return s.ascending ? x.app < y.app : x.app > y.app;
                continue;
            }
            const double vx = valueOf(x, s.key), vy = valueOf(y, s.key);
            if (vx != vy) return s.ascending ? vx < vy : vx > vy;
        }
        return x.app < y.app; // hoà hết các tiêu chí: theo tên
    });
}

EndTaskPlan planEndTask(const AppLoad& app) {
    EndTaskPlan p;
    p.app = app.app;
    p.procCount = app.procCount;
    p.confirmRequired = true;
    return p;
}

} // namespace sj
