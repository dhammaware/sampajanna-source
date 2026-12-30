// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/trace.h"
#include <cmath>
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

int main() {
    {
        std::vector<TracePoint> pts{{100, 50}, {160, 52}, {220, 40}, {280, 41}};
        auto s = instantChanges(pts, 5.0);
        check(s.size() == 4, "giữ đủ bốn điểm");
        check(s[0].delta == 0 && !s[0].spike, "điểm đầu không có biến thiên");
        check(std::fabs(s[1].delta - 2) < 1e-9 && !s[1].spike, "tăng 2 không đánh dấu");
        check(std::fabs(s[2].delta + 12) < 1e-9 && s[2].spike, "giảm 12 đánh dấu");
        check(std::fabs(s[3].delta - 1) < 1e-9 && !s[3].spike, "tăng 1 không đánh dấu");
    }
    {
        // Điểm lùi thời gian bị bỏ.
        std::vector<TracePoint> pts{{100, 1}, {90, 9}, {120, 3}};
        auto s = instantChanges(pts, 1.0);
        check(s.size() == 2 && s[1].t == 120 && std::fabs(s[1].delta - 2) < 1e-9, "bỏ điểm lùi thời gian");
    }
    {
        check(instantChanges({}, 1.0).empty(), "rỗng trả về rỗng");
    }
    if (failures == 0) std::printf("trace: ok\n");
    return failures == 0 ? 0 : 1;
}
