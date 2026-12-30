// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đo độ ồn môi trường bằng micro (mẫu Sư duyệt 08/12/2026). Chỉ mở micro khi người dùng bấm đo, khoảng 10 giây
// rồi tắt; không ghi âm, không lưu âm thanh: âm thanh chỉ đi qua LevelMeter để tính mức to nhỏ trong bộ nhớ.
// Con số là ƯỚC LƯỢNG: micro mỗi máy một khác, ứng dụng chưa hiệu chuẩn.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace sj {

enum class NoiseLevel : uint8_t { Quiet, Normal, Loud, VeryLoud };

// Ngưỡng Sư chốt 08/12/2026: dưới 40 yên tĩnh, 40-55 bình thường, 55-70 hơi ồn, từ 70 trở lên rất ồn.
NoiseLevel noiseLevelOf(double db);

// Đổi mức dBFS (0 là đầy thang) sang dB ước lượng. Độ lệch cố định, chưa hiệu chuẩn theo từng máy.
double estimateDb(double dbfs);
constexpr double kNoiseOffsetDb = 120.0;
constexpr int kNoiseMeasureSec = 10;

struct NoiseResult {
    int64_t unixTime = 0;
    double avgDb = 0;       // trung bình năng lượng (không phải trung bình cộng dB) trong lần đo
    double peakDb = 0;      // khối 100 ms lớn nhất
    int seconds = 0;
    bool silent = false;    // mọi mẫu bằng đúng 0: thường là micro bị chặn hoặc tắt tiếng
};

// Nhận mẫu PCM 16 bit đơn kênh, chia khối 100 ms, tính RMS từng khối. Không giữ mẫu sau khi tính.
class LevelMeter {
public:
    explicit LevelMeter(int sampleRate);
    void feed(const int16_t* s, size_t n);
    bool result(NoiseResult& out) const;   // false nếu chưa đủ một khối
    int blocks() const { return blocks_; }
    // Gọi mỗi khi đủ một khối 100 ms, kèm mức dB ước lượng của khối (chạy trong luồng đang feed).
    void setOnBlock(std::function<void(double)> f) { onBlock_ = std::move(f); }
private:
    std::function<void(double)> onBlock_;
    int rate_, blockLen_;
    size_t inBlock_ = 0;
    double sumSq_ = 0;
    bool anyNonZero_ = false;
    int blocks_ = 0;
    double totalEnergy_ = 0;   // trung bình bình phương các khối
    double peakRms_ = 0;
};

// Nghe trực tiếp: các khối 100 ms mới nhất, chỉ giữ MẤY GIÂY CUỐI trong bộ nhớ (không ghi âm, không ghi đĩa).
// Luồng thu đẩy vào, luồng giao diện đọc ảnh chụp; an toàn giữa hai luồng.
constexpr int kLiveKeepBlocks = 300;   // 30 giây
struct LiveSnapshot {
    std::vector<float> recent;   // dB các khối gần nhất, cũ trước mới sau
    double now = 0, avg = 0, peak = 0;   // avg: trung bình năng lượng cả phiên nghe
    int count = 0;               // số khối đã nghe trong phiên
};
class LiveLevels {
public:
    void push(double db);
    LiveSnapshot snapshot() const;
    void reset();
private:
    mutable std::mutex m_;
    std::deque<float> recent_;
    double energy_ = 0, peak_ = 0, now_ = 0;
    int count_ = 0;
};

enum class MicAccess : uint8_t { Unknown, Granted, Denied, NoDevice };

// Một micro của máy. Cài đặt theo hệ điều hành (platform/<hệ>/noise_*.cpp).
class NoiseMeter {
public:
    virtual ~NoiseMeter() = default;
    // Quyền hiện tại, KHÔNG mở micro. Unknown: hệ điều hành chưa hỏi hoặc không có cách biết trước.
    virtual MicAccess access() = 0;
    // macOS: hiện hộp hỏi quyền của hệ điều hành. Hệ khác: gọi done(access()) ngay.
    virtual void requestAccess(std::function<void(MicAccess)> done) = 0;
    // Chặn tới khi đủ 'seconds' giây hoặc cancel. Âm thanh chỉ đi vào meter. Trả quyền/tình trạng sau lần mở.
    virtual MicAccess capture(int seconds, const std::atomic<bool>& cancel, LevelMeter& meter) = 0;
    virtual int sampleRate() const = 0;
};
std::unique_ptr<NoiseMeter> makeNoiseMeter();

// Các lần đo, giữ trên máy (noise.csv, mỗi dòng: unix,avg,peak,giây). Xoá được. Tối đa 30 ngày và 2000 dòng.
class NoiseStore {
public:
    explicit NoiseStore(std::string path) : path_(std::move(path)) {}
    std::vector<NoiseResult> load() const;
    bool add(const NoiseResult& r);
    bool clear();
private:
    std::string path_;
};

} // namespace sj
