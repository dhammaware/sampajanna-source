// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/writer.h"
#include "sampajanna/fsutil.h"

namespace sj {

Writer::Writer(const Clock& clock) : clock_(clock) { th_ = std::thread([this] { run(); }); }

Writer::~Writer() {
    drain(std::chrono::milliseconds(2000));
    { std::lock_guard<std::mutex> lk(m_); stop_ = true; }
    cv_.notify_all();
    if (th_.joinable()) th_.join();
}

void Writer::submit(Job j) {
    {
        std::lock_guard<std::mutex> lk(m_);
        if (j.kind == Job::WriteAtomic) {
            if (j.minIntervalSec > 0 && !j.urgent) {
                // giữ bản mới nhất; tới hạn thì ghi
                auto it = lastWriteMs_.find(j.path);
                const int64_t now = clock_.steadyMs();
                const int64_t due = it == lastWriteMs_.end() ? now : it->second + int64_t(j.minIntervalSec) * 1000;
                if (due > now) { held_[j.path] = Held{j, due}; cv_.notify_one(); return; }
            } else {
                held_.erase(j.path);    // bản mới đủ điều kiện ghi ngay thay bản đang giữ
            }
            // hợp nhất: hai WriteAtomic cùng đường dẫn đang chờ thì giữ bản sau
            for (auto it = q_.begin(); it != q_.end(); ++it)
                if (it->kind == Job::WriteAtomic && it->path == j.path) { q_.erase(it); break; }
        }
        q_.push_back(std::move(j));
    }
    cv_.notify_one();
}

bool Writer::drain(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lk(m_);
    flushHeld_ = true;
    cv_.notify_one();
    const bool ok = idle_.wait_for(lk, timeout, [this] { return q_.empty() && held_.empty() && !busy_; });
    flushHeld_ = false;
    return ok;
}

DataHealth Writer::health() const {
    std::lock_guard<std::mutex> lk(m_);
    DataHealth h;
    int worst = 0, total = 0;
    for (const auto& kv : health_) { if (kv.second.consecutiveFailures() > worst) worst = kv.second.consecutiveFailures(); total += kv.second.totalFailures(); }
    h.set(worst, total);
    return h;
}

DataHealth Writer::healthOf(const std::string& path) const {
    std::lock_guard<std::mutex> lk(m_);
    auto it = health_.find(path);
    return it == health_.end() ? DataHealth() : it->second;
}

int Writer::writes() const { std::lock_guard<std::mutex> lk(m_); return writes_; }

bool Writer::exec(const Job& j) {
    switch (j.kind) {
    case Job::WriteAtomic:
        return fsx::makeDirs(fsx::parent(j.path)) && fsx::writeAtomic(j.path, j.data);
    case Job::AppendLine:
        return fsx::makeDirs(fsx::parent(j.path)) && fsx::appendLine(j.path, j.data, false);
    case Job::AppendLineDurable:
        return fsx::makeDirs(fsx::parent(j.path)) && fsx::appendLine(j.path, j.data, true);
    case Job::Func:
        return j.fn ? j.fn() : false;
    case Job::Remove:
        fsx::removeFile(j.path);
        return true;
    }
    return false;
}

void Writer::run() {
    std::unique_lock<std::mutex> lk(m_);
    for (;;) {
        // việc giữ đã tới hạn (hoặc đang xả) chuyển vào hàng đợi
        const int64_t now = clock_.steadyMs();
        int64_t nextDue = -1;
        for (auto it = held_.begin(); it != held_.end();) {
            if (flushHeld_ || stop_ || it->second.dueMs <= now) { q_.push_back(it->second.job); it = held_.erase(it); }
            else { if (nextDue < 0 || it->second.dueMs < nextDue) nextDue = it->second.dueMs; ++it; }
        }
        if (!q_.empty()) {
            Job j = std::move(q_.front()); q_.pop_front();
            busy_ = true;
            lk.unlock();
            const bool ok = exec(j);
            lk.lock();
            busy_ = false;
            ++writes_;
            health_[j.path].onWrite(ok);
            if (j.kind == Job::WriteAtomic) lastWriteMs_[j.path] = clock_.steadyMs();
            if (q_.empty() && held_.empty()) idle_.notify_all();
            continue;
        }
        if (held_.empty()) idle_.notify_all();
        if (stop_) return;
        if (nextDue >= 0) cv_.wait_for(lk, std::chrono::milliseconds(nextDue > now ? nextDue - now : 1));
        else cv_.wait(lk);
    }
}

} // namespace sj
