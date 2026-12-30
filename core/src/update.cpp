// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/update.h"
#include <vector>
#include "sampajanna/minijson.h"
#include <cstdlib>

namespace sj {

bool parseVersion(const std::string& s, int out[4]) {
    for (int k = 0; k < 4; ++k) out[k] = 0;
    int part = 0;
    size_t digits = 0;
    bool any = false;
    for (size_t i = 0; i <= s.size(); ++i) {
        const char c = i < s.size() ? s[i] : '.';
        if (c >= '0' && c <= '9') {
            if (++digits > 9) return false;
            if (part >= 4) return false;
            out[part] = out[part] * 10 + (c - '0');
            any = true;
        } else if (c == '.') {
            if (digits == 0) return false;
            digits = 0;
            if (i < s.size()) { if (++part >= 4) return false; }
        } else return false;
    }
    return any && part >= 1;     // ít nhất hai phần
}

int compareVersion(const int a[4], const int b[4]) {
    for (int k = 0; k < 4; ++k) { if (a[k] != b[k]) return a[k] < b[k] ? -1 : 1; }
    return 0;
}

UpdateChecker::UpdateChecker(HttpClient& http, const Clock& clock, std::string currentVersion, std::string platformKey)
    : http_(http), clock_(clock), version_(std::move(currentVersion)), key_(std::move(platformKey)) {}

bool UpdateChecker::dueAt(const UpdateState& s, int64_t now) { return s.nextAt != 0 && now >= s.nextAt; }

int64_t UpdateChecker::nextAfter(int failures, bool ok, int64_t now) {
    if (ok) return now + 7 * 24 * 3600;
    switch (failures) {
    case 0: case 1: return now + 3600;
    case 2: return now + 6 * 3600;
    case 3: return now + 24 * 3600;
    default: return now + 7 * 24 * 3600;
    }
}

namespace {

bool isHex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    return true;
}

std::string cleanNotes(const std::string& n) {
    std::string o;
    for (unsigned char c : n) {
        if (c == '\n') o += '|';                         // xuống dòng thành dấu ngăn mục
        else if (c >= 0x20 && c != 0x7F) o += char(c);
    }
    if (o.size() > kUpdateNotesMax) {
        size_t cut = kUpdateNotesMax;
        while (cut > 0 && (static_cast<unsigned char>(o[cut]) & 0xC0) == 0x80) --cut;   // không cắt giữa ký tự UTF-8
        o.resize(cut);
    }
    return o;
}

std::string fetchUrl() {
#ifdef SJ_TESTING
    if (const char* t = std::getenv("SJ_UPDATE_TEST")) if (*t) return t;   // chỉ bản dựng thử; có thể là http loopback
#endif
    return kUpdateUrl;
}

} // namespace

std::string UpdateChecker::appendHistory(const std::string& history, int64_t when, UpdateOutcome outcome, const std::string& version) {
    std::vector<std::string> items;
    size_t i = 0;
    while (i < history.size()) {
        size_t j = history.find(';', i); if (j == std::string::npos) j = history.size();
        if (j > i) items.push_back(history.substr(i, j - i));
        i = j + 1;
    }
    std::string v;
    for (char c : version) if ((c >= '0' && c <= '9') || c == '.') v += c;
    items.push_back(std::to_string(when) + "," + std::to_string(int(outcome)) + "," + v);
    while (items.size() > size_t(kUpdateHistoryMax)) items.erase(items.begin());
    std::string out;
    for (const auto& it : items) { if (!out.empty()) out += ';'; out += it; }
    return out;
}

UpdateState UpdateChecker::check(bool userInitiated, const UpdateState& before) {
    UpdateState s = checkImpl(userInitiated, before);
    s.history = appendHistory(before.history, s.lastTry, s.outcome, s.latestVersion);
    return s;
}

UpdateState UpdateChecker::checkImpl(bool userInitiated, const UpdateState& before) {
    UpdateState s = before;
    const int64_t now = clock_.nowUnix();
    s.lastTry = now;
    auto fail = [&](UpdateOutcome o) {
        s.outcome = o;
        ++s.consecutiveFailures;
        s.nextAt = nextAfter(s.consecutiveFailures, false, now);
        return s;
    };
    HttpOptions opt;
    opt.userAgent = "Sampajanna/" + version_ + (userInitiated ? " (tay)" : " (tuan)");
    HttpResult r;
    try { r = http_.get(fetchUrl(), opt); } catch (...) { return fail(UpdateOutcome::Unreachable); }
    if (r.err == ErrCode::ReplyTooLarge || r.err == ErrCode::ReplyHostNotAllowed) return fail(UpdateOutcome::FormatBad);
    if (r.err != ErrCode::Ok || r.status != 200) return fail(UpdateOutcome::Unreachable);
    if (r.body.size() > opt.maxBytes) return fail(UpdateOutcome::FormatBad);

    JsonValue root;
    if (!parseJson(r.body, root) || root.type != JsonValue::Object) return fail(UpdateOutcome::FormatBad);

    // Mục theo nền tảng, không có thì rơi về "sampajanna"; khoá của ứng dụng khác bị bỏ qua.
    const JsonValue* e = root.find(key_);
    if (!e) e = root.find("sampajanna");
    // Thành công kết nối: lịch 7 ngày, dù không có mục (chưa phát hành) hay đã mới nhất.
    auto okNone = [&](UpdateOutcome o) {
        s.outcome = o; s.lastOk = now; s.consecutiveFailures = 0;
        s.nextAt = nextAfter(0, true, now);
        s.latestVersion.clear(); s.url.clear(); s.sha256.clear(); s.notes.clear(); s.notesEn.clear();
        return s;
    };
    if (!e) return okNone(UpdateOutcome::UpToDate);
    if (e->type != JsonValue::Object) return fail(UpdateOutcome::FormatBad);

    const JsonValue* ver = e->find("version");
    const JsonValue* url = e->find("url");
    const JsonValue* sha = e->find("sha256");
    const JsonValue* notes = e->find("notes");
    const JsonValue* notesEn = e->find("notes_en");
    int latest[4], cur[4];
    if (!ver || !ver->isString() || !parseVersion(ver->str, latest)) return fail(UpdateOutcome::FormatBad);
    if (!url || !url->isString() || url->str.compare(0, std::string(kUpdateAllowedPrefix).size(), kUpdateAllowedPrefix) != 0) return fail(UpdateOutcome::FormatBad);
    if (!sha || !sha->isString() || !isHex64(sha->str)) return fail(UpdateOutcome::FormatBad);
    if (!parseVersion(version_, cur)) return fail(UpdateOutcome::FormatBad);
    if (compareVersion(latest, cur) <= 0) return okNone(UpdateOutcome::UpToDate);

    s.outcome = UpdateOutcome::Available;
    s.lastOk = now; s.consecutiveFailures = 0;
    s.nextAt = nextAfter(0, true, now);
    s.latestVersion = ver->str;
    s.url = url->str;
    s.sha256.clear();
    for (char c : sha->str) s.sha256 += char((c >= 'A' && c <= 'F') ? c - 'A' + 'a' : c);
    s.notes = (notes && notes->isString()) ? cleanNotes(notes->str) : std::string();
    s.notesEn = (notesEn && notesEn->isString()) ? cleanNotes(notesEn->str) : std::string();
    return s;
}

} // namespace sj
