// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/endtask.h"
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

int main() {
    {
        AppLoad a;
        a.pids = {0, 1, 42, 42, 77, 9000};
        const auto p = killablePids(a, 9000);
        check(p.size() == 2 && p[0] == 42 && p[1] == 77, "bỏ pid 0, 1, pid của app và trùng lặp");
    }
    {
        AppLoad a;
        check(killablePids(a, 5).empty(), "không có pid: rỗng");
    }
    {
        // pid không tồn tại: không được coi là đã kết thúc.
        const EndResult r = endProcesses({2000000000u});
        check(r.requested == 1 && r.ended == 0 && r.failed == 1, "pid không tồn tại bị báo lỗi");
    }
    if (failures == 0) std::printf("endtask: ok\n");
    return failures == 0 ? 0 : 1;
}
