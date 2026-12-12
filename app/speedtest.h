// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đo tốc độ mạng (tab Bảo trì, Sư cho phép 12/12/2026): giao thức ndt7 của Measurement Lab (M-Lab), máy chủ công cộng.
// M-Lab CÔNG BỐ địa chỉ IP công cộng và kết quả đo, giữ vô thời hạn: chỉ đo sau khi người dùng đồng ý, không gửi gì
// trước đó. Chỉ chạy khi bấm, một phép đo mỗi lúc, không tự lặp; tối đa 5 lần trong 24 giờ; trần 300 MB một lần.
#pragma once
#include "speednet.h"
#include <QObject>
#include <QTimer>
#include <vector>

namespace sj {

struct SpeedConfig {
    QUrl locate;                  // Locate API v2 của M-Lab (thử thì trỏ về máy chủ giả trên máy)
    QString clientName = "sampajanna", clientVersion, stateFile;
    qint64 downCap = 200000000, upCap = 100000000;
    int downMs = 13000;           // máy chủ tự dừng sau khoảng 10 giây; quá mức này thì máy đo cắt
    int upMs = 10000;
    int stallMs = 10000;
    int cooldownSecs = 30;        // nghỉ giữa hai lần đo; máy chủ báo bận liên tiếp thì gấp đôi, tối đa 15 phút
};

// Đồng ý và số lần đo trong 24 giờ, lưu trên máy này (không gửi đi).
class SpeedStore {
public:
    static constexpr int kConsentVersion = 1;    // đổi lời xin đồng ý thì tăng số này
    static constexpr int kPerDay = 5;            // Sư chốt 12/12/2026 (M-Lab cho người bấm tay tối đa 40)
    static constexpr int kRemindAt = 3;          // từ lần này thì nhắc nhẹ, không chặn
    explicit SpeedStore(const QString& path) : path_(path) {}
    bool consented() const;
    void setConsent(bool on);
    bool mayRun(qint64 nowSecs) const;
    void recordRun(qint64 nowSecs);
    int used(qint64 nowSecs) const;           // số lần đo trong 24 giờ qua
    qint64 nextAllowed(qint64 nowSecs) const; // 0: đo được ngay; khác 0: giây (giờ hệ thống) đo lại được
    qint64 waitUntil() const;                 // giây (giờ hệ thống); trước mốc này không đo
    void setWaitUntil(qint64 secs);
private:
    struct Data { int consent = 0; qint64 until = 0; std::vector<qint64> runs; };
    const Data& load() const;                 // đọc tệp một lần, sau đó dùng bản trong bộ nhớ
    void save(const Data& d);
    QString path_;
    mutable Data data_;
    mutable bool loaded_ = false;
};

class SpeedTest : public QObject {
    Q_OBJECT
public:
    enum State { Idle, Locating, Download, Upload, Done, Cancelled, Offline, Failed, Busy, Limited };
    explicit SpeedTest(const SpeedConfig& c, QObject* parent = nullptr);
    ~SpeedTest() override;

    // Chỉ https, hoặc http tới chính máy này (để thử).
    static bool allowedLocate(const QUrl& u);
    static bool online();

    void start();                 // người gọi phải có đồng ý trước (thẻ đo lo việc này); ở đây cũng kiểm lại
    void cancel();
    SpeedStore& store() { return store_; }
    int waitSecs() const;                              // còn phải chờ bao nhiêu giây mới đo được nữa
    State state() const { return state_; }
    bool running() const { return state_ == Locating || state_ == Download || state_ == Upload; }
    bool timerActive() const { return tick_.isActive(); }
    double downMbps() const { return down_; }          // âm: chưa đo được
    double upMbps() const { return up_; }
    double pingMs() const { return ping_; }
    qint64 transferred() const { return downBytes_ + upSent_; }
    double progress() const;                           // 0..1
    const std::vector<double>& samples() const { return samples_; }
    bool sampleIsUpload() const { return sampleUp_; }
    QString place() const { return place_; }           // thành phố, nước của máy chủ đo

signals:
    void changed();

private:
    struct Server { QUrl down, up; QString place; };
    void onTick();
    void onEvent(const NetEvent& e);
    void onLocate(const NetEvent& e);
    void open(State s);
    void phaseOver(bool clean);
    void stop(State s);
    void fail();

    SpeedConfig cfg_;
    SpeedStore store_;
    std::unique_ptr<SpeedTransport> net_;
    QTimer tick_;
    State state_ = Idle;
    std::vector<Server> servers_;
    size_t server_ = 0;
    int busyStreak_ = 0;
    int id_ = 0;
    bool opened_ = false, sampleUp_ = false, serverUp_ = false;
    std::vector<double> samples_;
    qint64 downBytes_ = 0, upSent_ = 0, phaseStart_ = 0, lastData_ = 0, sampleAt_ = 0, sampleBytes_ = 0;
    double down_ = -1, up_ = -1, ping_ = -1;
    QString place_;
};

} // namespace sj
