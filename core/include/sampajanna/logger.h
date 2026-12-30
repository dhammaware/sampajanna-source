// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Nhật ký chẩn đoán cục bộ (đặc tả 03 mục 6.5, 02 mục 6.6): chan-doan.log, xoay vòng 2 x 256 KiB.
// Không ghi email, tên người dùng, đường dẫn thật, tên ứng dụng, địa chỉ IP. Chỉ ở máy, không gửi đi.
#pragma once
#include "sampajanna/result.h"
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace sj {

enum class LogLevel : uint8_t { Error, Warn, Info };

struct LogLine {
    int64_t t = 0;                    // giây Unix UTC
    LogLevel level = LogLevel::Warn;
    ErrCode code = ErrCode::Ok;
    const char* area = "";            // tên vùng, ASCII, ví dụ "history"
    std::string detail;               // ngắn, chỉ số và mã; được làm sạch trước khi ghi
};

class Logger {
public:
    virtual ~Logger() = default;
    virtual void log(const LogLine& line) = 0;
};

// Làm sạch một chuỗi chi tiết trước khi ghi: thư mục dữ liệu thành %DATA%, thư mục nhà và mọi
// "Users/<tên>", "home/<tên>" thành ~, bỏ email, chỉ giữ ASCII in được, tối đa 120 ký tự.
std::string scrubDetail(const std::string& detail, const std::string& homeDir, const std::string& dataDir);

// Giây Unix UTC thành "YYYY-MM-DDTHH:MM:SSZ".
std::string isoUtc(int64_t unixSeconds);

struct FileLoggerOptions {
    std::string dir;                  // thư mục chứa chan-doan.log và chan-doan.1.log
    std::string homeDir;              // thay bằng ~ (có thể rỗng)
    std::string dataDir;              // thay bằng %DATA% (có thể rỗng)
    long maxBytes = 256 * 1024;       // mỗi tệp
    int dedupSeconds = 600;           // cùng mã và vùng trong khoảng này chỉ ghi một dòng kèm x<số lần>
    bool info = false;                // mức Info tắt mặc định
};

class FileLogger : public Logger {
public:
    explicit FileLogger(const FileLoggerOptions& o);
    ~FileLogger() override;
    void log(const LogLine& line) override;
    void flush();                     // ghi các dòng "x<số lần>" còn chờ
    std::string path() const;
    std::string backupPath() const;

private:
    struct Pending { int64_t first = 0, last = 0; int suppressed = 0; LogLevel level = LogLevel::Warn; };
    void writeLine(const std::string& text);
    void writeSummary(const std::string& key, int64_t t, const Pending& p);
    FileLoggerOptions o_;
    std::mutex mu_;
    std::map<std::string, Pending> pend_;
};

// Bộ ghi dùng chung cho SJ_CHECK; mặc định không có.
void setGlobalLogger(Logger* l);
Logger* globalLogger();
void logCheckFailed(const char* file, int line);

} // namespace sj

// Bất biến sai: ghi nhật ký rồi tiếp tục (không dừng ứng dụng). Trả true nếu đúng.
#define SJ_CHECK(c) ((c) ? true : (sj::logCheckFailed(__FILE__, __LINE__), false))
