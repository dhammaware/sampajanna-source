// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Luồng ghi đĩa duy nhất (đặc tả 03 mục 4). Hàng đợi, hợp nhất cùng đường dẫn, giới hạn tốc độ cho tệp ghi dày
// (may.ini), mỗi tệp có DataHealth riêng. Việc lỗi không ném, không thử lại ngay.
#pragma once
#include "sampajanna/clock.h"
#include "sampajanna/datahealth.h"
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace sj {

class Writer {
public:
    struct Job {
        enum Kind : unsigned char { WriteAtomic, AppendLine, AppendLineDurable, Remove, Func } kind = WriteAtomic;
        std::string path, data;
        std::function<bool()> fn;   // Func: việc tuỳ ý chạy trên luồng Writer (nén, ghi tệp...); path chỉ để tính DataHealth
        int minIntervalSec = 0;     // WriteAtomic: > 0 thì ghi tối đa mỗi chừng ấy giây, giữ bản mới nhất
        bool urgent = false;        // ghi ngay, bỏ qua giới hạn
    };

    explicit Writer(const Clock& clock);
    ~Writer();                                  // drain 2 giây rồi dừng
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    void submit(Job j);                         // không chặn
    bool drain(std::chrono::milliseconds timeout);   // chờ hết việc (kể cả việc đang giữ); false nếu quá giờ
    DataHealth health() const;                  // gộp: số lần lỗi liên tiếp cao nhất của các tệp
    DataHealth healthOf(const std::string& path) const;
    int writes() const;                         // số lần ghi thật đã chạy (để thử)

private:
    struct Held { Job job; int64_t dueMs; };
    void run();
    bool exec(const Job& j);
    const Clock& clock_;
    mutable std::mutex m_;
    std::condition_variable cv_, idle_;
    std::deque<Job> q_;
    std::map<std::string, Held> held_;
    std::map<std::string, int64_t> lastWriteMs_;
    std::map<std::string, DataHealth> health_;
    bool stop_ = false, busy_ = false, flushHeld_ = false;
    int writes_ = 0;
    std::thread th_;
};

} // namespace sj
