// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/mailbox.h"

namespace sj {

void MailBox::post(const Command& c) {
    {
        std::lock_guard<std::mutex> lk(m_);
        if (c.kind == Command::SetConfig || c.kind == Command::RefreshNow || c.kind == Command::SetVisible) {
            // hợp nhất: bản mới thay bản cũ cùng loại đang chờ
            for (auto it = q_.begin(); it != q_.end(); ++it)
                if (it->kind == c.kind) { q_.erase(it); break; }
        }
        if (q_.size() >= kMax && c.kind != Command::Shutdown) {
            bool dropped = false;
            for (auto it = q_.begin(); it != q_.end(); ++it)
                if (it->kind == c.kind) { q_.erase(it); dropped = true; break; }
            if (!dropped) {
                for (auto it = q_.begin(); it != q_.end(); ++it)
                    if (it->kind != Command::Shutdown) { q_.erase(it); dropped = true; break; }
            }
            if (!dropped) return;
        }
        q_.push_back(c);
    }
    cv_.notify_one();
}

std::deque<Command> MailBox::drain() {
    std::lock_guard<std::mutex> lk(m_);
    std::deque<Command> out;
    out.swap(q_);
    return out;
}

bool MailBox::waitFor(std::chrono::milliseconds d) {
    std::unique_lock<std::mutex> lk(m_);
    cv_.wait_for(lk, d, [this] { return !q_.empty(); });
    return !q_.empty();
}

size_t MailBox::size() const { std::lock_guard<std::mutex> lk(m_); return q_.size(); }

} // namespace sj
