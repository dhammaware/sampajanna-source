// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Linux chưa có bản phát hành: chưa viết đường truyền, mọi yêu cầu báo không đo được.
#include "speedtest.h"

namespace sj {
namespace {

class NoSpeedTransport : public SpeedTransport {
public:
    void get(int id, const QUrl&, qint64) override { events_.push_back({id, NetEvent::Fail, 0, speedNowMs(), QString()}); }
    void post(int id, const QUrl&, const QByteArray&) override { events_.push_back({id, NetEvent::Fail, 0, speedNowMs(), QString()}); }
    void abortAll() override { events_.clear(); }
    std::vector<NetEvent> take() override {
        std::vector<NetEvent> out;
        out.swap(events_);
        return out;
    }

private:
    std::vector<NetEvent> events_;
};

} // namespace

std::unique_ptr<SpeedTransport> makeSpeedTransport() { return std::unique_ptr<SpeedTransport>(new NoSpeedTransport()); }

} // namespace sj
