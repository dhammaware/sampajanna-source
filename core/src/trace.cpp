// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/trace.h"
#include <cmath>

namespace sj {

std::vector<TraceStep> instantChanges(const std::vector<TracePoint>& pts, double spikeThreshold) {
    std::vector<TraceStep> out;
    out.reserve(pts.size());
    for (const auto& p : pts) {
        if (!out.empty() && p.t <= out.back().t) continue; // bỏ điểm lùi thời gian
        TraceStep s;
        s.t = p.t;
        s.value = p.value;
        if (!out.empty()) {
            s.delta = p.value - out.back().value;
            s.spike = std::fabs(s.delta) >= spikeThreshold;
        }
        out.push_back(s);
    }
    return out;
}

} // namespace sj
