// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/migrate.h"
#include "sampajanna/fsutil.h"

namespace sj {
namespace {

bool isTrue(const std::string& v) { return v == "true" || v == "1"; }
bool isFalse(const std::string& v) { return v == "false" || v == "0"; }

// Đặt khoá nếu tệp chưa có; không ghi đè dữ liệu đã có.
void putIfAbsent(KvFile& kv, const std::string& key, const std::string& value) {
    if (!kv.has(key)) kv.set(key, value);
}

void putBool(KvFile& kv, const std::string& key, const std::string& v) {
    if (isTrue(v)) putIfAbsent(kv, key, "1");
    else if (isFalse(v)) putIfAbsent(kv, key, "0");
}

} // namespace

bool migrateFromLegacy(const std::map<std::string, std::string>& legacy, KvFile& config, KvFile& state) {
    if (state.getInt("mig.qsettings", 0, 0, 1) == 1) return false;
    if (legacy.empty()) return false;
    for (const auto& kv : legacy) {
        const std::string& k = kv.first;
        const std::string& v = kv.second;
        if (k == "lang") putIfAbsent(config, "lang", (v == "vi" || v == "en") ? v : "auto");
        else if (k == "theme") putIfAbsent(config, "theme", v == "1" ? "light" : v == "2" ? "dark" : "auto");
        else if (k == "notify") putBool(config, "notify.enabled", v);
        else if (k == "cleanExit") putBool(state, "run.clean", v);
        else if (k == "lastPercent") putIfAbsent(state, "bat.last_percent", v);
        else if (k == "lastOnAc") putBool(state, "bat.last_on_ac", v);
        else if (k == "pluggedSince") putIfAbsent(state, "bat.plugged_since", v);
        else if (k == "drift") putBool(state, "bat.drift", v);
        else if (k == "histDay") putIfAbsent(state, "bat.hist_day", v);
        else if (k == "cal/step") putIfAbsent(state, "cal.step", v);
        else if (k == "cal/stepStart") putIfAbsent(state, "cal.step_start", v);
        else if (k == "cal/fullSince") putIfAbsent(state, "cal.full_since", v);
        else if (k == "cal/fullWhBefore") putIfAbsent(state, "cal.full_wh_before", v);
        else if (k == "cal/fullWhAfter") putIfAbsent(state, "cal.full_wh_after", v);
        else if (k == "cal/lastDone") putIfAbsent(state, "cal.last_done", v);
        else if (k == "cal/abortReason") {
            // chuỗi tiếng Việt của bản cũ thành mã (dùng khoá byte UTF-8 để lõi không chứa chữ có dấu)
            const std::string& t = v;
            int code = 0;
            if (t.find("\xC6\xB0\xE1\xBB\x9B" "c 4") != std::string::npos) code = 3;       // "buoc 4": sac bi ngat
            else if (t.find("c khi ngh") != std::string::npos) code = 2;                           // sac truoc khi nghi du
            else if (!t.empty()) code = 1;
            putIfAbsent(state, "cal.abort_reason", std::to_string(code));
        }
        // khoá khác (kích thước cửa sổ, v.v.) ở lại QSettings
    }
    state.setInt("mig.qsettings", 1);
    return true;
}

bool migrateLegacyAtStartup(const std::string& dir, const std::map<std::string, std::string>& legacy) {
    KvFile config("cau-hinh", 1), state("may", 1);
    const std::string cp = fsx::join(dir, "cau-hinh.ini"), sp = fsx::join(dir, "may.ini");
    if (!config.load(cp).ok() || !state.load(sp).ok()) return false;   // tệp hỏng nặng: để nguyên, không nhập
    if (!migrateFromLegacy(legacy, config, state)) return false;
    // may.ini ghi sau cùng: có cờ mig.qsettings tức là cau-hinh.ini đã ghi xong
    if (!config.save(cp).ok()) return false;
    if (!state.save(sp).ok()) return false;
    return true;
}

} // namespace sj
