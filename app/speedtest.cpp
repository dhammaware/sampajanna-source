// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
#include "speedtest.h"
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <algorithm>
#include <chrono>

namespace sj {

qint64 speedNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static bool loopbackHost(const QString& h) { return h == "127.0.0.1" || h == "localhost" || h == "::1"; }

bool SpeedTest::allowedBase(const QUrl& u) {
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment()) return false;
    return u.scheme() == "https" || (u.scheme() == "http" && loopbackHost(u.host()));
}

// Chỉ hỏi hệ điều hành về các card đang nối trong máy; không gửi gói nào ra ngoài.
bool SpeedTest::online() {
    const auto ifs = QNetworkInterface::allInterfaces();
    if (ifs.isEmpty()) return true;   // không hỏi được thì cứ thử, lỗi sẽ tự hiện
    for (const auto& i : ifs) {
        const auto f = i.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack)) continue;
        for (const auto& a : i.addressEntries())
            if (!a.ip().isLoopback() && !a.ip().toString().startsWith("fe80", Qt::CaseInsensitive) && !a.ip().toString().startsWith("169.254.")) return true;
    }
    return false;
}

static QUrl endpoint(const QUrl& base, const char* leaf) {
    QUrl u(base);
    QString p = u.path();
    while (p.endsWith('/')) p.chop(1);
    u.setPath(p + "/" + leaf);
    return u;
}

SpeedTest::SpeedTest(const SpeedConfig& c, QObject* parent) : QObject(parent), cfg_(c) {
    tick_.setInterval(50);   // chỉ chạy khi đang đo
    connect(&tick_, &QTimer::timeout, this, &SpeedTest::onTick);
}

SpeedTest::~SpeedTest() { if (net_) net_->abortAll(); }

void SpeedTest::start() {
    if (running() || !allowedBase(cfg_.base)) return;
    pings_.clear(); samples_.clear(); active_.clear(); colo_.clear();
    down_ = up_ = ping_ = -1; downBytes_ = upSent_ = 0; sampleUp_ = false;
    if (!loopbackHost(cfg_.base.host()) && !online()) { state_ = Offline; emit changed(); return; }
    net_ = makeSpeedTransport();
    state_ = Latency;
    lastData_ = speedNowMs();
    ping();
    tick_.start();
    emit changed();
}

void SpeedTest::cancel() { if (running()) stop(Cancelled); }

void SpeedTest::stop(State s) {
    tick_.stop();
    if (net_) net_->abortAll();
    net_.reset();              // đóng kết nối, trả bộ nhớ
    active_.clear();
    upData_.clear();
    state_ = s;
    emit changed();
}

void SpeedTest::fail() { stop(loopbackHost(cfg_.base.host()) || online() ? Failed : Offline); }

void SpeedTest::ping() {
    QUrl u = endpoint(cfg_.base, "down");
    u.setQuery("bytes=0");
    const int id = nextId_++;
    active_[id] = {0, speedNowMs(), 0};
    net_->get(id, u, 0);
}

void SpeedTest::beginPhase(State s) {
    state_ = s;
    net_->abortAll();
    active_.clear();
    const qint64 now = speedNowMs();
    phaseStart_ = lastData_ = sampleAt_ = now;
    reserved_ = phaseBytes_ = sampleBytes_ = 0;
    warmBytes_ = -1; warmAt_ = 0; lastCredit_ = 0;
    samples_.clear();
    sampleUp_ = s == Upload;
    if (s == Upload) {
        // Byte ngẫu nhiên: không nén được và không mang thông tin gì của máy.
        upData_.resize(int((cfg_.upChunkMax + 3) / 4 * 4));
        QRandomGenerator::global()->fillRange(reinterpret_cast<quint32*>(upData_.data()), upData_.size() / 4);
        upChunk_ = cfg_.upChunkMin;
    }
    for (int i = 0; i < cfg_.streams; ++i) launch();
}

// Mỗi yêu cầu chỉ được đặt trong phần còn lại của trần, nên tổng không bao giờ vượt.
void SpeedTest::launch() {
    const bool up = state_ == Upload;
    const qint64 left = (up ? cfg_.upCap : cfg_.downCap) - reserved_;
    const qint64 n = std::min(up ? upChunk_ : cfg_.downChunk, left);
    if (n <= 0) return;
    reserved_ += n;
    const int id = nextId_++;
    active_[id] = {n, speedNowMs(), 0};
    if (up) {
        net_->post(id, endpoint(cfg_.base, "up"), upData_.left(int(n)));
    } else {
        QUrl u = endpoint(cfg_.base, "down");
        u.setQuery("bytes=" + QString::number(n));
        net_->get(id, u, n);
    }
}

void SpeedTest::onEvent(const NetEvent& e) {
    auto it = active_.find(e.id);
    if (it == active_.end()) return;
    if (e.type == NetEvent::Fail) { fail(); return; }
    if (e.type == NetEvent::Data) {
        lastData_ = std::max(lastData_, e.t);
        if (state_ == Download) { downBytes_ += e.bytes; phaseBytes_ += e.bytes; lastCredit_ = e.t; }
        else if (state_ == Upload) { const qint64 n = std::min(e.bytes, it->second.size - it->second.got); it->second.got += n; upSent_ += n; }
        return;
    }
    // Xong một yêu cầu
    const Req r = it->second;
    active_.erase(it);
    lastData_ = std::max(lastData_, e.t);
    if (!e.colo.isEmpty()) colo_ = e.colo;
    if (state_ == Latency) {
        pings_.push_back(double(e.t - r.t0));
        if (int(pings_.size()) < cfg_.pings) { ping(); return; }
        std::vector<double> v(pings_.begin() + (pings_.size() > 1 ? 1 : 0), pings_.end());   // bỏ lần đầu (mở kết nối)
        std::sort(v.begin(), v.end());
        ping_ = v[v.size() / 2];
        beginPhase(Download);
        return;
    }
    if (state_ == Upload) {
        upSent_ += r.size - r.got;
        phaseBytes_ += r.size;
        lastCredit_ = e.t;
        if (warmBytes_ < 0 && e.t - phaseStart_ >= cfg_.warmMs) { warmBytes_ = phaseBytes_; warmAt_ = e.t; }
        const qint64 took = e.t - r.t0;
        if (took < 1000) upChunk_ = std::min(upChunk_ * 2, cfg_.upChunkMax);
        else if (took > 4000) upChunk_ = std::max(upChunk_ / 2, cfg_.upChunkMin);
    }
    launch();
}

double SpeedTest::liveMbps(qint64 now) const {
    const qint64 from = warmBytes_ >= 0 && now - warmAt_ >= 500 ? warmAt_ : phaseStart_;
    const qint64 base = from == warmAt_ && warmBytes_ >= 0 ? warmBytes_ : 0;
    return now > from && phaseBytes_ > base ? double(phaseBytes_ - base) * 8.0 / double(now - from) / 1000.0 : -1;
}

void SpeedTest::onTick() {
    for (const NetEvent& e : net_->take()) {
        onEvent(e);
        if (!running()) return;
    }
    const qint64 now = speedNowMs();
    if (now - lastData_ > cfg_.stallMs) { fail(); return; }
    if (state_ == Latency) { emit changed(); return; }
    if (state_ == Download && warmBytes_ < 0 && now - phaseStart_ >= cfg_.warmMs) { warmBytes_ = phaseBytes_; warmAt_ = now; }
    if (now - sampleAt_ >= 250) {
        const qint64 total = state_ == Upload ? upSent_ : phaseBytes_;
        samples_.push_back(double(total - sampleBytes_) * 8.0 / double(now - sampleAt_) / 1000.0);
        sampleAt_ = now; sampleBytes_ = total;
    }
    double& cur = state_ == Upload ? up_ : down_;
    const double live = liveMbps(state_ == Upload ? lastCredit_ : now);
    if (live >= 0) cur = live;
    if (now - phaseStart_ >= cfg_.phaseMs || active_.empty()) { endPhase(now); return; }
    emit changed();
}

void SpeedTest::endPhase(qint64 now) {
    // Hết trần dữ liệu trước giờ thì tính tới lúc nhận byte cuối, không tính thời gian chờ.
    const qint64 end = active_.empty() || state_ == Upload ? lastCredit_ : now;
    const double r = liveMbps(end);
    if (r < 0) { fail(); return; }
    if (state_ == Download) { down_ = r; beginPhase(Upload); emit changed(); return; }
    up_ = r;
    stop(Done);
}

double SpeedTest::progress() const {
    if (state_ == Done) return 1;
    if (state_ == Latency) return 0.05 * double(pings_.size()) / double(std::max(1, cfg_.pings));
    const bool up = state_ == Upload || sampleUp_;
    const double byTime = running() ? double(speedNowMs() - phaseStart_) / cfg_.phaseMs : 0;
    const double byBytes = up ? double(reserved_) / double(cfg_.upCap) : double(reserved_) / double(cfg_.downCap);
    const double f = std::min(1.0, std::max(byTime, running() ? byBytes * 0.95 : byBytes));
    return ping_ < 0 ? 0 : (up ? 0.525 : 0.05) + 0.475 * f;
}

} // namespace sj
