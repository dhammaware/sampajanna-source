// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/perf.h"
#include <cmath>
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

int main() {
    std::vector<PerfSample> s{
        {100, 10, 40, 1e6, 50},
        {160, 30, 42, -1, -1},   // không có đĩa, không có nhiệt
        {220, 20, 60, 3e6, 70},
        {400, 99, 99, 9e6, 99},  // ngoài khoảng
    };
    const PerfSummary r = summarizePerf(s, 100, 300);

    check(r.cpu.n == 3 && std::fabs(r.cpu.avg - 20) < 1e-9, "CPU trung bình 20 trên ba mẫu");
    check(r.cpu.min == 10 && r.cpu.max == 30 && r.cpu.maxAt == 160, "CPU cao nhất 30 lúc 160");
    check(r.ram.n == 3 && r.ram.max == 60 && r.ram.maxAt == 220, "RAM cao nhất 60 lúc 220");
    check(r.disk.n == 2 && std::fabs(r.disk.avg - 2e6) < 1e-6, "đĩa bỏ mẫu thiếu");
    check(r.temp.n == 2 && r.temp.max == 70, "nhiệt bỏ mẫu không báo");

    const PerfSummary empty = summarizePerf({}, 0, 10);
    check(empty.cpu.n == 0 && empty.temp.n == 0, "không có mẫu: n = 0");

    if (failures == 0) std::printf("perf: ok\n");
    return failures == 0 ? 0 : 1;
}
