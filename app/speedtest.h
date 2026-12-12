// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đo tốc độ mạng (tab Bảo trì, Sư chốt 12/12/2026): máy đo tự viết; địa chỉ máy chủ đặt lúc dựng, mặc định rỗng (tắt).
// Chỉ chạy khi người dùng bấm; không tự lặp, không chạy nền. Trần dữ liệu cứng 300 MB một lần (200 xuống, 100 lên).
// Dữ liệu gửi đi là byte ngẫu nhiên; không gửi tệp hay thông tin nào của máy.
// Phần đường truyền tách riêng: Windows dùng WinHTTP (bản Qt 5.15 không kèm OpenSSL), hệ khác dùng Qt Network.
#pragma once
#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <map>
#include <memory>
#include <vector>

namespace sj {

// Mili giây từ một mốc chung, để thời điểm không phụ thuộc nhịp đọc của máy đo.
qint64 speedNowMs();

struct NetEvent {
    enum Type { Data, Done, Fail };
    int id;
    Type type;
    qint64 bytes;    // Data: số byte mới nhận (GET) hoặc mới gửi (POST)
    qint64 t;        // speedNowMs()
    QString colo;    // Done: mã điểm phục vụ của máy chủ (header X-Speed-Colo), nếu có
};

class SpeedTransport {
public:
    virtual ~SpeedTransport() = default;
    virtual void get(int id, const QUrl& url, qint64 maxBytes) = 0;   // nhận quá maxBytes thì ngắt, báo Fail
    virtual void post(int id, const QUrl& url, const QByteArray& body) = 0;
    virtual void abortAll() = 0;                                       // bỏ mọi yêu cầu và sự kiện đang chờ
    virtual std::vector<NetEvent> take() = 0;
};
std::unique_ptr<SpeedTransport> makeSpeedTransport();

struct SpeedConfig {
    QUrl base;
    qint64 downCap = 200000000, upCap = 100000000;
    qint64 downChunk = 10000000;                      // máy chủ từ chối yêu cầu lớn hơn
    qint64 upChunkMin = 64000, upChunkMax = 4000000;  // máy chủ từ chối yêu cầu lớn hơn
    int phaseMs = 10000, warmMs = 1500, stallMs = 8000, streams = 4, pings = 5;
};

class SpeedTest : public QObject {
    Q_OBJECT
public:
    enum State { Idle, Latency, Download, Upload, Done, Cancelled, Offline, Failed };
    explicit SpeedTest(const SpeedConfig& c, QObject* parent = nullptr);
    ~SpeedTest() override;

    // Chỉ https, hoặc http tới chính máy này (để thử). Rỗng là chưa có máy chủ.
    static bool allowedBase(const QUrl& u);
    static bool online();

    void start();
    void cancel();
    State state() const { return state_; }
    bool running() const { return state_ == Latency || state_ == Download || state_ == Upload; }
    bool timerActive() const { return tick_.isActive(); }
    double downMbps() const { return down_; }          // âm: chưa đo được
    double upMbps() const { return up_; }
    double pingMs() const { return ping_; }
    qint64 transferred() const { return downBytes_ + upSent_; }
    double progress() const;                           // 0..1
    const std::vector<double>& samples() const { return samples_; }   // Mbps theo từng khoảng 250 ms của chiều đang đo
    bool sampleIsUpload() const { return sampleUp_; }
    QString colo() const { return colo_; }

signals:
    void changed();

private:
    struct Req { qint64 size; qint64 t0; qint64 got; };
    void onTick();
    void onEvent(const NetEvent& e);
    void ping();
    void beginPhase(State s);
    void launch();
    void endPhase(qint64 now);
    void stop(State s);
    void fail();
    double liveMbps(qint64 now) const;

    SpeedConfig cfg_;
    std::unique_ptr<SpeedTransport> net_;
    QTimer tick_;
    State state_ = Idle;
    std::map<int, Req> active_;
    int nextId_ = 1;
    std::vector<double> pings_, samples_;
    bool sampleUp_ = false;
    QByteArray upData_;
    qint64 upChunk_ = 0, reserved_ = 0, downBytes_ = 0, upSent_ = 0;
    qint64 phaseStart_ = 0, lastData_ = 0, sampleAt_ = 0, sampleBytes_ = 0;
    qint64 phaseBytes_ = 0;                            // xuống: byte đã nhận; lên: byte máy chủ đã xác nhận
    qint64 warmBytes_ = -1, warmAt_ = 0, lastCredit_ = 0;
    double down_ = -1, up_ = -1, ping_ = -1;
    QString colo_;
};

} // namespace sj
