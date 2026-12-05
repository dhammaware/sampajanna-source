// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Engine: nhận Snapshot, trả hiệu ứng (đặc tả 01 mục 5). Không I/O, không Qt, không luồng; cùng chuỗi mẫu và
// cùng đồng hồ cho cùng chuỗi hiệu ứng. Quy tắc cảnh báo có độ trễ, chính sách thông báo, giờ yên tĩnh,
// phát hiện số % lệch (A6), theo dõi hiệu chuẩn, mỗi ngày một điểm lịch sử.
#pragma once
#include "sampajanna/alerts.h"
#include "sampajanna/calibration.h"
#include "sampajanna/clock.h"
#include "sampajanna/config.h"
#include "sampajanna/health.h"
#include "sampajanna/history.h"
#include "sampajanna/hub.h"
#include "sampajanna/logger.h"
#include "sampajanna/state.h"
#include "sampajanna/top.h"
#include <map>
#include <optional>
#include <vector>

namespace sj {

struct NotifyRequest {
    AlertKind kind = AlertKind::CpuHot;
    Severity severity = Severity::Info;
    std::string evidence;
    bool isSummary = false;     // thông báo tóm tắt sau giờ yên tĩnh
};

struct Effects {
    Verdict verdict;
    std::vector<AlertEvent> alertEvents;
    std::vector<NotifyRequest> notify;      // đã lọc: bật/tắt, giờ yên tĩnh, chống lặp
    bool statusDirty = false;               // cần ghi kênh Hub
    bool stateDirty = false;                // cần ghi may.ini (Writer gộp 60 giây)
    bool stateUrgent = false;               // ghi ngay: hiệu chuẩn đổi bước, drift đổi
    std::optional<DayPoint> historyPoint;   // cần nối vào pin.csv
    std::vector<LogLine> log;
};

Level levelFor(Severity maxActive, bool anyActive);   // không có hay Info: Tot; Watch: CanXem; Critical: Nong

class Engine {
public:
    Engine(const Config& cfg, const EngineState& st, std::vector<Alert> alerts, const Clock& clock);

    // Lúc khởi động, trước khi ghi dấu chạy mới. Phát hiện máy tắt bất thường (A6).
    Effects onStartup(const RunInfo& prev);
    Effects onSample(const Snapshot& s);
    // Mỗi 60 giây kể cả khi không có mẫu: nhịp sống, hết giờ yên tĩnh.
    Effects onTimer();
    Effects setConfig(const Config& c);
    Effects calibrationStart(const Battery& b);
    Effects calibrationCancel();
    Effects markAlertsSeen();
    Effects setUpdate(const UpdateState& u);     // kết quả kiểm bản mới (S11): chỉ đổi may.ini, không đụng Hub

    const EngineState& state() const { return st_; }
    const Config& config() const { return cfg_; }
    std::vector<Alert> activeAlerts() const;
    HubStatus hubStatus() const;            // điều nói với Hub: không có tên ứng dụng (đặc tả 04 mục 2.3)
    std::vector<Alert> recentAlerts(int days = 30) const;   // đã đóng trong số ngày đó
    bool calibrationSuggested() const;
    std::vector<AppLoad> top(size_t n) const { return top_.top(n); }
    uint32_t nextAlertId() const { return nextId_; }

private:
    struct Cond { int open = -1; int keep = -1; std::string ev; };   // 0 Info, 1 Watch, 2 Critical, -1 không có
    struct Streak { int up = 0, down = 0; };
    Cond condition(AlertKind k, const Snapshot& s, int64_t now) const;
    void runAlert(AlertKind k, const Cond& c, int64_t now, Effects& e);
    void notifyCandidate(AlertKind k, Severity sev, const std::string& ev, int64_t now, Effects& e);
    Verdict verdictNow() const;
    void finishVerdict(Effects& e);
    void syncCal();
    Alert* openOf(AlertKind k);
    Config cfg_;
    EngineState st_;
    std::vector<Alert> alerts_;
    const Clock& clk_;
    TopTracker top_{600};
    Calibration cal_;
    std::map<int, Streak> streak_;
    std::map<int, int64_t> kindLastNotify_;
    uint32_t nextId_ = 1;
    bool inQuiet_ = false, warned15_ = false, haveVerdict_ = false;
    double prevPercent_ = -1;
    int64_t prevTime_ = 0;
    std::string topApp_;
    Verdict lastVerdict_;
    std::optional<Severity> lastMaxSev_;
};

} // namespace sj
