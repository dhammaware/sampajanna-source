// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/proclist.h"
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

static AppLoad mk(const char* name, double cpu, uint64_t ram, double io) {
    AppLoad a; a.app = name; a.cpuPercent = cpu; a.ramBytes = ram; a.ioBytesPerSec = io;
    a.score = cpu + io / 1e7; return a;
}

int main() {
    // Xếp theo CPU giảm dần, rồi RAM giảm dần.
    {
        std::vector<AppLoad> v{mk("b", 10, 100, 0), mk("a", 10, 300, 0), mk("c", 50, 0, 0)};
        sortAppLoads(v, {{SortKey::Cpu, false}, {SortKey::Ram, false}});
        check(v[0].app == "c" && v[1].app == "a" && v[2].app == "b", "CPU giảm rồi RAM giảm");
    }
    // Tiêu chí đầu hoà thì tiêu chí sau quyết định.
    {
        std::vector<AppLoad> v{mk("x", 5, 1, 9), mk("y", 5, 1, 1)};
        sortAppLoads(v, {{SortKey::Cpu, true}, {SortKey::Io, true}});
        check(v[0].app == "y" && v[1].app == "x", "hoà CPU, ổ đĩa tăng dần");
    }
    // Theo tên A→Z và Z→A.
    {
        std::vector<AppLoad> v{mk("beta", 1, 1, 1), mk("alpha", 2, 2, 2)};
        sortAppLoads(v, {{SortKey::Name, true}});
        check(v[0].app == "alpha", "tên A→Z");
        sortAppLoads(v, {{SortKey::Name, false}});
        check(v[0].app == "beta", "tên Z→A");
    }
    // Hoà mọi tiêu chí: theo tên.
    {
        std::vector<AppLoad> v{mk("z", 1, 1, 1), mk("m", 1, 1, 1)};
        sortAppLoads(v, {{SortKey::Cpu, false}});
        check(v[0].app == "m", "hoà hết: theo tên");
    }
    // Kế hoạch kết thúc luôn cần xác nhận.
    {
        AppLoad a = mk("editor", 3, 1, 1); a.procCount = 4;
        const EndTaskPlan p = planEndTask(a);
        check(p.confirmRequired, "kết thúc luôn cần xác nhận");
        check(p.app == "editor" && p.procCount == 4, "kế hoạch giữ tên và số tiến trình");
    }
    if (failures == 0) std::printf("proclist: ok\n");
    return failures == 0 ? 0 : 1;
}
