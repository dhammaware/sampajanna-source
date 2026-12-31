// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Sampler: luồng đọc số đo (đặc tả 03 mục 3). Dựng Reader trong luồng, lặp đọc theo nhịp, công bố View bất biến.
// Không chạm Qt, không ghi đĩa. Reader treo thì stop() trả false và tách luồng (không giữ ứng dụng).
#pragma once
#include "sampajanna/clock.h"
#include "sampajanna/engine.h"
#include "sampajanna/config.h"
#include "sampajanna/logger.h"
#include "sampajanna/mailbox.h"
#include "sampajanna/reader.h"
#include "sampajanna/update.h"
#include "sampajanna/view.h"
#include "sampajanna/writer.h"
#include <functional>
#include <memory>

namespace sj {

using ReaderFactory = std::function<std::unique_ptr<Reader>()>;

class Sampler {
public:
    struct Deps {
        ReaderFactory makeReader;
        const Clock* clock = nullptr;       // phải sống đến hết đời tiến trình (luồng bị tách vẫn dùng)
        Writer* writer = nullptr;           // chưa dùng ở S7; Engine (S8) sẽ ghi qua đây
        Logger* log = nullptr;
        std::function<NetCounters()> readNet;   // bộ đếm mạng; chỉ gọi khi Config::widgetSec > 0
        int openMsOverride = 0, bgMsOverride = 0;   // 0: theo Config (chỉ để thử)
        // Engine: bật khi engine = true. Mọi lần ghi đi qua writer.
        bool engine = false;
        struct Paths { std::string alerts, pin, may; } paths;
        // Kiểm bản mới (S11): chỉ chạy khi có http, updateGate = true và Config::updateEnabled. Bản phát hành để
        // updateGate theo kUpdateCheckEnabled (tắt); bản thử đặt true.
        HttpClient* http = nullptr;
        bool updateGate = kUpdateCheckEnabled;
        std::string version, platformKey;
        std::function<void(const NotifyRequest&)> onNotify;   // gọi trên luồng Sampler
    };
    using OnView = std::function<void(std::shared_ptr<const View>)>;   // gọi trên luồng Sampler

    Sampler(Deps deps, OnView onView);
    ~Sampler();
    Sampler(const Sampler&) = delete;
    Sampler& operator=(const Sampler&) = delete;

    void start(const Config& cfg);
    void post(const Command& c);
    bool stop(std::chrono::milliseconds joinTimeout);   // false nếu luồng còn kẹt trong read()
    std::shared_ptr<const View> latest() const;
    // Dấu thoát êm: ghi run.clean = 1 ngay (an toàn đa luồng, gọi được cả khi Reader đang treo).
    void markCleanExit();
    int currentIntervalMs() const;                       // nhịp đang dùng (để giao diện tính viewStale)

private:
    struct Shared;
    std::shared_ptr<Shared> sh_;
    Deps deps_;
    OnView onView_;
    bool started_ = false;
};

} // namespace sj
