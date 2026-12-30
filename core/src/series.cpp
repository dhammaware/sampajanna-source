// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/series.h"
#include <cmath>
#include <limits>

namespace sj {

std::vector<double> bucketAverages(const std::vector<TracePoint>& pts, int64_t fromT, int64_t toT, int n) {
    if (n <= 0 || toT <= fromT) return {};
    const double nan = std::numeric_limits<double>::quiet_NaN();
    std::vector<double> sum(size_t(n), 0.0);
    std::vector<int> cnt(size_t(n), 0);
    const double span = double(toT - fromT);
    for (const TracePoint& p : pts) {
        if (p.t < fromT || p.t >= toT) continue;
        int i = int(double(p.t - fromT) / span * n);
        if (i < 0) i = 0;
        if (i >= n) i = n - 1;
        sum[size_t(i)] += p.value;
        cnt[size_t(i)] += 1;
    }
    std::vector<double> out(size_t(n), nan);
    for (size_t i = 0; i < out.size(); ++i)
        if (cnt[i] > 0) out[i] = sum[i] / cnt[i];
    return out;
}

} // namespace sj
