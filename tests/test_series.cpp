// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/series.h"
#include <cmath>
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main() {
    using sj::TracePoint;
    // Khoảng rỗng hoặc n không hợp lệ
    CHECK(sj::bucketAverages({}, 0, 100, 0).empty());
    CHECK(sj::bucketAverages({}, 100, 100, 4).empty());

    // Không có điểm: mọi ô là NaN
    auto empty = sj::bucketAverages({}, 0, 100, 4);
    CHECK(empty.size() == 4);
    for (double v : empty) CHECK(std::isnan(v));

    // Hai điểm cùng ô: trung bình; điểm ngoài khoảng bị bỏ
    std::vector<TracePoint> pts = {{0, 10}, {10, 30}, {90, 50}, {-5, 999}, {100, 999}};
    auto b = sj::bucketAverages(pts, 0, 100, 4);   // ô: [0,25) [25,50) [50,75) [75,100)
    CHECK(b.size() == 4);
    CHECK(std::fabs(b[0] - 20.0) < 1e-9);          // 10 và 30
    CHECK(std::isnan(b[1]));                       // không có điểm
    CHECK(std::isnan(b[2]));
    CHECK(std::fabs(b[3] - 50.0) < 1e-9);          // 90 nằm ô cuối

    // Điểm đúng biên cuối không rơi ra ngoài mảng
    auto e = sj::bucketAverages({{99, 7}}, 0, 100, 10);
    CHECK(std::fabs(e[9] - 7.0) < 1e-9);

    if (failures == 0) std::printf("series: ok\n");
    return failures == 0 ? 0 : 1;
}
