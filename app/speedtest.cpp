// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
#include "speedtest.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QUrlQuery>
#include <algorithm>
#include <chrono>

namespace sj {

qint64 speedNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

QByteArray UploadPlan::next(qint64 now) {
    constexpr int kMin = 1 << 13, kMax = 1 << 20;
    if (start_ < 0) start_ = now;
    if (now - start_ >= ms_ || total_ >= cap_) return QByteArray();
    int size = msg_.isEmpty() ? kMin : msg_.size();
    if (!msg_.isEmpty() && size < kMax && total_ >= 16 * qint64(size)) size *= 2;
    if (size != msg_.size()) {   // byte ngẫu nhiên: không nén được, không mang thông tin gì của máy
        msg_.resize(size);
        QRandomGenerator::global()->fillRange(reinterpret_cast<quint32*>(msg_.data()), size / 4);
    }
    const int n = int(std::min<qint64>(size, cap_ - total_));
    total_ += n;
    return n == size ? msg_ : msg_.left(n);
}

// ---------- Đồng ý và giới hạn số lần ----------
static qint64 wallSecs() {
    return qint64(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

const SpeedStore::Data& SpeedStore::load() const {
    if (loaded_) return data_;
    loaded_ = true;
    QFile f(path_);
    if (!f.open(QIODevice::ReadOnly)) return data_;
    for (const QByteArray& line : f.read(8192).split('\n')) {
        if (line.startsWith("consent=")) data_.consent = line.mid(8).trimmed().toInt();
        else if (line.startsWith("until=")) data_.until = line.mid(6).trimmed().toLongLong();
        else if (line.startsWith("run=")) data_.runs.push_back(line.mid(4).trimmed().toLongLong());
    }
    return data_;
}
void SpeedStore::save(const Data& d) {
    data_ = d; loaded_ = true;
    if (path_.isEmpty()) return;
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QSaveFile f(path_);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write("consent=" + QByteArray::number(d.consent) + "\nuntil=" + QByteArray::number(d.until) + "\n");
    for (qint64 t : d.runs) f.write("run=" + QByteArray::number(t) + "\n");
    f.commit();
}
bool SpeedStore::consented() const { return load().consent == kConsentVersion; }
void SpeedStore::setConsent(bool on) { Data d = load(); d.consent = on ? kConsentVersion : 0; save(d); }
qint64 SpeedStore::waitUntil() const { return load().until; }
void SpeedStore::setWaitUntil(qint64 secs) { Data d = load(); d.until = secs; save(d); }
int SpeedStore::used(qint64 now) const {
    const auto& r = load().runs;
    return int(std::count_if(r.begin(), r.end(), [now](qint64 t) { return now - t < 86400; }));
}
bool SpeedStore::mayRun(qint64 now) const { return used(now) < kPerDay; }
qint64 SpeedStore::nextAllowed(qint64 now) const {
    std::vector<qint64> r;
    for (qint64 t : load().runs) if (now - t < 86400) r.push_back(t);
    if (int(r.size()) < kPerDay) return 0;
    std::sort(r.begin(), r.end());
    return r[r.size() - kPerDay] + 86400;
}
void SpeedStore::recordRun(qint64 now) {
    Data d = load();
    d.runs.erase(std::remove_if(d.runs.begin(), d.runs.end(), [now](qint64 t) { return now - t >= 86400; }), d.runs.end());
    d.runs.push_back(now);
    save(d);
}

// ---------- Máy đo ----------
static bool loopbackHost(const QString& h) { return h == "127.0.0.1" || h == "localhost" || h == "::1"; }

bool SpeedTest::allowedLocate(const QUrl& u) {
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty()) return false;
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

SpeedTest::SpeedTest(const SpeedConfig& c, QObject* parent) : QObject(parent), cfg_(c), store_(c.stateFile) {
    tick_.setInterval(50);   // chỉ chạy khi đang đo
    connect(&tick_, &QTimer::timeout, this, &SpeedTest::onTick);
}

SpeedTest::~SpeedTest() { if (net_) net_->abortAll(); }

int SpeedTest::waitSecs() const {
    const qint64 left = store_.waitUntil() - wallSecs();
    // Đồng hồ máy bị chỉnh lùi thì không bắt chờ quá mức trần.
    return left <= 0 ? 0 : int(std::min<qint64>(left, 900));
}

void SpeedTest::start() {
    if (running() || !speedSupported() || !allowedLocate(cfg_.locate) || !store_.consented() || waitSecs() > 0) return;
    samples_.clear(); servers_.clear(); place_.clear(); server_ = 0;
    down_ = up_ = ping_ = -1; downBytes_ = upSent_ = 0; sampleUp_ = false;
    const qint64 nowSecs = wallSecs();
    if (!store_.mayRun(nowSecs)) { state_ = Limited; emit changed(); return; }
    if (!loopbackHost(cfg_.locate.host()) && !online()) { state_ = Offline; emit changed(); return; }
    net_ = makeSpeedTransport(cfg_.clientName + "/" + cfg_.clientVersion);
    state_ = Locating;
    lastData_ = speedNowMs();
    QUrl u = cfg_.locate;
    QUrlQuery q(u);
    q.addQueryItem("client_name", cfg_.clientName);
    q.addQueryItem("client_version", cfg_.clientVersion);
    u.setQuery(q);
    net_->httpGet(++id_, u);
    tick_.start();
    emit changed();
}

void SpeedTest::cancel() { if (running()) stop(Cancelled); }

void SpeedTest::stop(State s) {
    tick_.stop();
    if (net_) net_->abortAll();
    net_.reset();              // đóng kết nối, trả bộ nhớ
    state_ = s;
    if (s == Done) busyStreak_ = 0;
    if (s == Busy) ++busyStreak_;
    qint64 wait = cfg_.cooldownSecs;
    if (s == Busy) wait = std::min<qint64>(wait << std::min(busyStreak_ - 1, 5), 900);
    if (s != Offline && wait > 0) store_.setWaitUntil(wallSecs() + wait);
    emit changed();
}

void SpeedTest::fail() { stop(loopbackHost(cfg_.locate.host()) || online() ? Failed : Offline); }

void SpeedTest::onLocate(const NetEvent& e) {
    // 204: Locate báo quá số lần hoặc hết máy chủ rảnh; 429, 503: đang bận.
    if (e.status == 204 || e.status == 429 || e.status == 503) { stop(Busy); return; }
    if (e.status != 200) { fail(); return; }
    const bool local = loopbackHost(cfg_.locate.host());
    for (const QJsonValue& v : QJsonDocument::fromJson(e.body).object().value("results").toArray()) {
        const QJsonObject o = v.toObject(), urls = o.value("urls").toObject(), loc = o.value("location").toObject();
        // Chỉ nhận wss; ws chỉ khi đang thử với máy chủ giả trên máy này.
        auto pick = [&](const char* leaf) {
            const QUrl s(urls.value(QString("wss:///ndt/v7/") + leaf).toString());
            if (s.scheme() == "wss" && !s.host().isEmpty()) return s;
            const QUrl p(urls.value(QString("ws:///ndt/v7/") + leaf).toString());
            return local && p.scheme() == "ws" && loopbackHost(p.host()) ? p : QUrl();
        };
        Server s;
        s.down = pick("download"); s.up = pick("upload");
        if (s.down.isEmpty() || s.up.isEmpty()) continue;
        s.place = loc.value("city").toString().left(40);
        const QString country = loc.value("country").toString().left(8);
        if (!country.isEmpty()) s.place += (s.place.isEmpty() ? "" : ", ") + country;
        servers_.push_back(s);
    }
    if (servers_.empty()) { stop(Busy); return; }
    open(Download);
}

void SpeedTest::open(State s) {
    state_ = s;
    net_->abortAll();
    opened_ = false; serverUp_ = false;
    const qint64 now = speedNowMs();
    phaseStart_ = lastData_ = sampleAt_ = now;
    sampleBytes_ = 0;
    samples_.clear();
    sampleUp_ = s == Upload;
    const Server& sv = servers_[server_];
    place_ = sv.place;
    net_->wsOpen(++id_, s == Download ? sv.down : sv.up);
    emit changed();
}

// Hết một chiều. clean: kết thúc bình thường; không thì chỉ nhận kết quả nếu đã đo đủ lâu.
void SpeedTest::phaseOver(bool clean) {
    if (!opened_) {   // không nối được: thử máy chủ kế
        if (++server_ < servers_.size()) open(state_);
        else if (loopbackHost(cfg_.locate.host()) || online()) stop(Busy);   // không máy chủ nào nhận
        else stop(Offline);
        return;
    }
    const qint64 took = lastData_ - phaseStart_;
    if (!clean && took < 3000) { fail(); return; }
    if (state_ == Download) {
        if (downBytes_ <= 0 || took <= 0) { fail(); return; }
        down_ = double(downBytes_) * 8.0 / double(took) / 1000.0;
        open(Upload);
        return;
    }
    if (up_ < 0 || upSent_ <= 0) { fail(); return; }
    stop(Done);
}

static double num(const QJsonObject& o, const char* k) { return o.value(k).toDouble(-1); }

void SpeedTest::onEvent(const NetEvent& e) {
    if (e.id != id_) return;
    if (state_ == Locating) {
        if (e.type == NetEvent::Response) onLocate(e);
        else if (e.type == NetEvent::Fail) fail();
        return;
    }
    switch (e.type) {
    case NetEvent::Open:
        opened_ = true;
        // Tính một lần đo khi đã nối được máy chủ đo; bị báo bận hay không nối được thì không tính.
        if (state_ == Download) store_.recordRun(wallSecs());
        phaseStart_ = lastData_ = sampleAt_ = e.t;
        if (state_ == Upload) net_->wsUpload(id_, std::make_shared<UploadPlan>(cfg_.upCap, cfg_.upMs));
        break;
    case NetEvent::Binary:
    case NetEvent::Text: {
        lastData_ = std::max(lastData_, e.t);
        if (state_ == Download) downBytes_ += e.bytes;
        if (e.type == NetEvent::Text) {
            const QJsonObject o = QJsonDocument::fromJson(e.body).object(), tcp = o.value("TCPInfo").toObject(), app = o.value("AppInfo").toObject();
            if (state_ == Download) {
                if (num(tcp, "MinRTT") > 0) ping_ = num(tcp, "MinRTT") / 1000.0;   // micro giây
            } else {
                // Tốc độ tải lên lấy theo số máy chủ đã nhận (byte × 8 / micro giây = Mbps).
                double bytes = num(tcp, "BytesReceived"), us = num(tcp, "ElapsedTime");
                if (bytes <= 0 || us <= 0) { bytes = num(app, "NumBytes"); us = num(app, "ElapsedTime"); }
                if (bytes > 0 && us > 0) { up_ = bytes * 8.0 / us; serverUp_ = true; }
            }
        }
        if (state_ == Download && downBytes_ >= cfg_.downCap) phaseOver(true);   // tới trần dữ liệu
        break;
    }
    case NetEvent::Sent:
        lastData_ = std::max(lastData_, e.t);
        upSent_ += e.bytes;
        break;
    case NetEvent::Closed: phaseOver(true); break;
    case NetEvent::Fail: phaseOver(false); break;
    case NetEvent::Response: break;
    }
}

void SpeedTest::onTick() {
    for (const NetEvent& e : net_->take()) {
        onEvent(e);
        if (!running()) return;
    }
    const qint64 now = speedNowMs();
    if (now - lastData_ > cfg_.stallMs) {
        if (state_ == Locating) fail(); else phaseOver(false);
        return;
    }
    if (state_ == Locating || !opened_) { emit changed(); return; }
    const bool up = state_ == Upload;
    if (now - phaseStart_ >= (up ? cfg_.upMs + 3000 : cfg_.downMs)) { phaseOver(true); return; }
    const qint64 total = up ? upSent_ : downBytes_;
    if (now - sampleAt_ >= 250) {
        samples_.push_back(double(total - sampleBytes_) * 8.0 / double(now - sampleAt_) / 1000.0);
        sampleAt_ = now; sampleBytes_ = total;
    }
    if (total > 0 && now - phaseStart_ >= 250) {
        const double live = double(total) * 8.0 / double(now - phaseStart_) / 1000.0;
        if (up) { if (!serverUp_) up_ = live; } else down_ = live;
    }
    emit changed();
}

double SpeedTest::progress() const {
    if (state_ == Done) return 1;
    if (state_ == Locating) return 0.02;
    const bool up = sampleUp_;
    const double byTime = running() && opened_ ? double(speedNowMs() - phaseStart_) / 10000.0 : 0;
    const double byBytes = up ? double(upSent_) / double(cfg_.upCap) : double(downBytes_) / double(cfg_.downCap);
    const double f = std::min(1.0, std::max(byTime, byBytes));
    return server_ >= servers_.size() ? 0 : (up ? 0.525 : 0.05) + 0.475 * f;
}

} // namespace sj
