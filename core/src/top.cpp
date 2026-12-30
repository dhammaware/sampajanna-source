// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/top.h"
#include <algorithm>

namespace sj {

// Mức nặng: CPU chiếm phần lớn, cộng GPU, RAM (mỗi GB = 2 điểm) và đọc/ghi ổ (mỗi 10 MB/s = 1 điểm).
static double scoreOf(const AppLoad& a) {
    return a.cpuPercent + 0.5 * a.gpuPercent + 2.0 * (double(a.ramBytes) / 1e9) + a.ioBytesPerSec / 1e7;
}

void TopTracker::add(int64_t t, const std::vector<ProcSample>& procs, bool hot) {
    Frame f{t, {}, hot};
    for (const auto& p : procs) {
        if (p.app.empty()) continue;
        auto& a = f.apps[p.app];
        a.app = p.app;
        a.procCount++;
        a.cpuPercent += p.cpuPercent;
        a.gpuPercent += p.gpuPercent;
        a.ramBytes += p.ramBytes;
        a.ioBytesPerSec += p.ioBytesPerSec;
        a.pids.push_back(p.pid);
    }
    frames_.push_back(std::move(f));
    cacheValid_ = false;
    while (!frames_.empty() && frames_.front().t < t - window_) frames_.pop_front();
}

std::vector<AppLoad> TopTracker::computeAll() const {
    std::map<std::string, AppLoad> sum;
    std::map<std::string, int> hotHeavy;
    const double nf = frames_.empty() ? 1.0 : double(frames_.size());
    for (const auto& f : frames_) {
        for (const auto& [name, a] : f.apps) {
            auto& s = sum[name];
            s.app = name;
            s.procCount = std::max(s.procCount, a.procCount);
            s.cpuPercent += a.cpuPercent / nf;
            s.gpuPercent += a.gpuPercent / nf;
            s.ioBytesPerSec += a.ioBytesPerSec / nf;
            s.ramBytes = std::max(s.ramBytes, a.ramBytes);   // RAM: lấy mức cao nhất trong cửa sổ
            s.pids = a.pids;                                 // khung sau ghi đè: pid mới nhất
            if (f.hot && a.cpuPercent >= 20) hotHeavy[name]++;
        }
    }
    std::vector<AppLoad> out;
    for (auto& [name, a] : sum) {
        a.score = scoreOf(a);
        // "làm nóng máy": giữ CPU >= 20% trong ít nhất một nửa số lần đo lúc máy nóng
        a.heatsMachine = hotHeavy[name] * 2 >= int(frames_.size()) && hotHeavy[name] > 0;
        out.push_back(a);
    }
    std::sort(out.begin(), out.end(), [](const AppLoad& x, const AppLoad& y) { return x.score > y.score; });
    return out;
}

std::vector<AppLoad> TopTracker::top(size_t n) const {
    if (!cacheValid_) { cache_ = computeAll(); cacheValid_ = true; }
    const size_t k = std::min(n, cache_.size());
    return std::vector<AppLoad>(cache_.begin(), cache_.begin() + static_cast<std::ptrdiff_t>(k));
}

} // namespace sj
