// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Kho cảnh báo: canh-bao.csv, CSV chỉ nối, mỗi dòng là một sự kiện; trạng thái dựng bằng cách phát lại
// (đặc tả 02 mục 3 và 6.4). Bằng chứng là mã, không phải câu, không có tên ứng dụng hay đường dẫn.
#pragma once
#include "sampajanna/datahealth.h"
#include "sampajanna/limits.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sj {

enum class Severity : uint8_t { Info, Watch, Critical };   // cấp của MỘT cảnh báo

enum class AlertKind : uint8_t {
    CpuHot,             // "nhiet-cao"
    Throttling,         // "giam-xung"
    OsThermal,          // "nhiet-he-dieu-hanh"
    BatteryWorn,        // "pin-chai"
    DiskFull,           // "o-day"
    RamFull,            // "ram-day"
    LongPlugged,        // "cam-sac-lau"
    CalibrationAdvice   // "nen-hieu-chuan"
};

const char* alertKindCode(AlertKind k);
bool alertKindFromCode(const std::string& code, AlertKind& out);
const char* severityCode(Severity s);                          // "thong-tin", "can-xem", "nghiem-trong"
bool severityFromCode(const std::string& code, Severity& out);

struct Alert {
    uint32_t id = 0;                // tăng dần, không dùng lại
    AlertKind kind = AlertKind::CpuHot;
    Severity severity = Severity::Info;
    int64_t openedAt = 0;           // giây Unix UTC
    int64_t closedAt = 0;           // 0: còn hiệu lực
    int64_t lastEventAt = 0;
    std::string evidence;           // "k=v;k=v", chỉ [A-Za-z0-9_.=;:+-], tối đa 120 byte
    bool seen = false;              // người dùng đã mở trang Cảnh báo kể từ lúc mở
};

// Làm sạch bằng chứng: chỉ giữ ký tự cho phép, cắt còn 120 byte (không bao giờ có dấu phẩy, ngoặc kép, xuống dòng).
std::string sanitizeEvidence(const std::string& evidence);

// Một sự kiện của cảnh báo, do Engine sinh ra và ghi nối vào canh-bao.csv.
struct AlertEvent {
    enum Type : uint8_t { Open, Raise, Close, Seen } type = Open;
    int64_t t = 0;
    uint32_t id = 0;
    AlertKind kind = AlertKind::CpuHot;
    Severity severity = Severity::Info;
    std::string evidence;
};
std::string alertEventLine(const AlertEvent& e);   // một dòng CSV, không có '\n'
std::string alertFileHeader();                      // hai dòng đầu tệp mới

struct AlertData {
    std::vector<Alert> alerts;      // theo id tăng dần
    uint32_t nextId = 1;
    int fileVersion = 0;            // 0: không có tệp
    bool newerThanApp = false;
    bool tailDamaged = false;
    int skippedLines = 0;
};

class AlertStore {
public:
    explicit AlertStore(std::string path) : path_(std::move(path)) {}
    void attach(DataHealth* health, Logger* log) { health_ = health; log_ = log; }

    // Phát lại tệp. Gọi lúc khởi động; trạng thái ở data().
    void load();
    const AlertData& data() const { return data_; }
    bool newerThanApp() const { return data_.newerThanApp; }

    // Mở cảnh báo mới, trả id (0 nếu không ghi được hoặc tệp chỉ đọc).
    uint32_t open(int64_t t, AlertKind kind, Severity sev, const std::string& evidence);
    // Đổi cấp hoặc bằng chứng của cảnh báo đang mở.
    bool raise(int64_t t, uint32_t id, Severity sev, const std::string& evidence);
    bool close(int64_t t, uint32_t id);
    // Người dùng mở trang Cảnh báo: đánh dấu đã xem mọi cảnh báo chưa xem.
    bool markAllSeen(int64_t t);

    // Nén (ghi lại nguyên tử) khi có cảnh báo đã đóng mà sự kiện cuối cũ hơn keepDays. Trả true nếu đã nén.
    bool compact(int64_t now, int keepDays = kAlertKeepDays);

private:
    bool appendEvent(const std::string& line);
    Alert* find(uint32_t id);
    std::string path_;
    AlertData data_;
    DataHealth* health_ = nullptr;
    Logger* log_ = nullptr;
};

} // namespace sj
