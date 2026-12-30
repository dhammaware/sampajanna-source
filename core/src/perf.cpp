// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/perf.h"

namespace sj {

namespace {
void add(MetricSummary& m, double v, int64_t t) {
    if (v < 0) return;
    if (m.n == 0) { m.min = m.max = v; m.maxAt = t; m.avg = 0; }
    if (v < m.min) m.min = v;
    if (v > m.max) { m.max = v; m.maxAt = t; }
    m.avg += v;
    ++m.n;
}
void finish(MetricSummary& m) {
    if (m.n > 0) m.avg /= m.n;
}
} // namespace

PerfSummary summarizePerf(const std::vector<PerfSample>& samples, int64_t fromT, int64_t toT) {
    PerfSummary s;
    for (const auto& p : samples) {
        if (p.t < fromT || p.t > toT) continue;
        add(s.cpu, p.cpuPct, p.t);
        add(s.ram, p.ramPct, p.t);
        add(s.disk, p.diskBytesPerSec, p.t);
        add(s.temp, p.tempC, p.t);
    }
    finish(s.cpu); finish(s.ram); finish(s.disk); finish(s.temp);
    return s;
}

} // namespace sj
