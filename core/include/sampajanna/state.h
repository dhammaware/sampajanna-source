// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Trạng thái máy móc nhớ giữa các lần chạy (may.ini, đặc tả 02 mục 4 và 6.5).
#pragma once
#include "sampajanna/calibration.h"
#include "sampajanna/clock.h"
#include "sampajanna/kvfile.h"
#include "sampajanna/logger.h"
#include <cstdint>
#include <string>

namespace sj {

enum class UpdateOutcome : uint8_t { Never, UpToDate, Available, Unreachable, FormatBad, Disabled };

struct UpdateState {
    UpdateOutcome outcome = UpdateOutcome::Never;
    int64_t lastTry = 0, lastOk = 0, nextAt = 0;
    int consecutiveFailures = 0;
    std::string latestVersion;          // khi Available
    std::string url, sha256, notes, notesEn;   // khi Available (đã kiểm: url thuộc dhammaware.org, sha256 64 hex)
    // Lịch sử kiểm (tối đa kUpdateHistoryMax dòng, mới nhất cuối): "giây,mã,phiên bản;..." với mã là UpdateOutcome.
    std::string history;
    std::string dismissedVersion;       // người dùng đã ẩn nhắc cho bản này
};

// Dấu của lần chạy trước, đọc lúc khởi động.
struct RunInfo {
    int64_t start = 0, beat = 0, bootTime = 0;
    int pid = 0;
    bool cleanExit = true;              // true mặc định cho lần chạy đầu tiên
    bool valid = false;                 // đã có dấu trong tệp
};

struct EngineState {
    double lastPercent = -1;
    bool lastOnAc = true;
    int64_t pluggedSince = 0;           // 0 = không cắm
    bool drift = false;
    std::string histDay;                // YYYY-MM-DD ngày đã ghi lịch sử gần nhất
    CalState cal;
    int64_t lastNotify = 0;
    int notifyDayCount = 0;
    std::string notifyDay;
    UpdateState upd;
};

EngineState stateFrom(const KvFile& kv);
void stateTo(const EngineState& s, KvFile& kv);
RunInfo runFrom(const KvFile& kv);
void runTo(const RunInfo& r, KvFile& kv);

// Kho may.ini: gom thay đổi, ghi tối đa một lần mỗi 60 giây (kèm run.beat); ghi ngay khi cal.step đổi,
// drift đổi, run.clean đổi, hoặc khi thoát (flush).
class StateStore {
public:
    static constexpr int kMinWriteIntervalSec = 60;

    StateStore(std::string path, const Clock& clock, Logger* log = nullptr);
    void load();
    const EngineState& state() const { return state_; }
    const RunInfo& run() const { return run_; }
    void update(const EngineState& s);
    void setRun(const RunInfo& r);
    void tick();                        // gọi định kỳ (mỗi mẫu); ghi nếu đã đủ 60 giây
    bool flush();                       // ghi ngay (thoát êm)
    int writes() const { return writes_; }
    const KvFile& file() const { return kv_; }
    KvFile& file() { return kv_; }

private:
    bool write();
    std::string path_;
    const Clock& clock_;
    Logger* log_;
    KvFile kv_{"may", 1};
    EngineState state_;
    RunInfo run_;
    int64_t lastWrite_ = 0;
    bool haveWritten_ = false;
    bool dirty_ = false;
    bool warnedNewer_ = false;
    int writes_ = 0;
};

} // namespace sj
