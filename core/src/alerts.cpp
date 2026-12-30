// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/alerts.h"
#include "sampajanna/fsutil.h"
#include <cstdlib>
#include <sstream>

namespace sj {

namespace {

struct KindName { AlertKind k; const char* code; };
const KindName kKinds[] = {
    {AlertKind::CpuHot, "nhiet-cao"}, {AlertKind::Throttling, "giam-xung"}, {AlertKind::OsThermal, "nhiet-he-dieu-hanh"},
    {AlertKind::BatteryWorn, "pin-chai"}, {AlertKind::DiskFull, "o-day"}, {AlertKind::RamFull, "ram-day"},
    {AlertKind::LongPlugged, "cam-sac-lau"}, {AlertKind::CalibrationAdvice, "nen-hieu-chuan"}};

std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    for (;;) {
        const size_t b = s.find(',', a);
        if (b == std::string::npos) { out.push_back(s.substr(a)); break; }
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}

bool parseI64(const std::string& s, int64_t& out) {
    if (s.empty() || s.size() > 18) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    out = std::strtoll(s.c_str(), nullptr, 10);
    return true;
}

std::string eventLine(int64_t t, const char* ev, uint32_t id, const char* kind, const char* sev, const std::string& evidence) {
    return std::to_string(t) + "," + ev + "," + std::to_string(id) + "," + kind + "," + sev + "," + evidence;
}

const char* const kHeader = "# sj-canh-bao 1\n# t,sk,id,loai,cap,bang_chung\n";

} // namespace

const char* alertKindCode(AlertKind k) {
    for (const auto& e : kKinds) if (e.k == k) return e.code;
    return "nhiet-cao";
}
bool alertKindFromCode(const std::string& code, AlertKind& out) {
    for (const auto& e : kKinds) if (code == e.code) { out = e.k; return true; }
    return false;
}
const char* severityCode(Severity s) {
    return s == Severity::Info ? "thong-tin" : s == Severity::Watch ? "can-xem" : "nghiem-trong";
}
bool severityFromCode(const std::string& code, Severity& out) {
    if (code == "thong-tin") out = Severity::Info;
    else if (code == "can-xem") out = Severity::Watch;
    else if (code == "nghiem-trong") out = Severity::Critical;
    else return false;
    return true;
}

std::string sanitizeEvidence(const std::string& e) {
    std::string out;
    for (char c : e) {
        if (out.size() >= 120) break;
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        c == '_' || c == '.' || c == '=' || c == ';' || c == ':' || c == '+' || c == '-';
        if (ok) out += c;
    }
    return out;
}

std::string alertEventLine(const AlertEvent& e) {
    switch (e.type) {
    case AlertEvent::Open: return eventLine(e.t, "mo", e.id, alertKindCode(e.kind), severityCode(e.severity), sanitizeEvidence(e.evidence));
    case AlertEvent::Raise: return eventLine(e.t, "nang", e.id, alertKindCode(e.kind), severityCode(e.severity), sanitizeEvidence(e.evidence));
    case AlertEvent::Close: return eventLine(e.t, "dong", e.id, "", "", "");
    case AlertEvent::Seen: return eventLine(e.t, "doc", e.id, "", "", "");
    }
    return std::string();
}

std::string alertFileHeader() { return kHeader; }

Alert* AlertStore::find(uint32_t id) {
    for (auto& a : data_.alerts) if (a.id == id) return &a;
    return nullptr;
}

void AlertStore::load() {
    data_ = AlertData();
    std::string all;
    if (!fsx::exists(path_) || !fsx::readAll(path_, all)) return;
    data_.fileVersion = 1;
    if (!all.empty() && all.back() != '\n') {
        data_.tailDamaged = true;
        const size_t cut = all.rfind('\n');
        all = cut == std::string::npos ? std::string() : all.substr(0, cut + 1);
    }
    std::istringstream in(all);
    std::string line;
    uint32_t declaredNext = 1;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (line.compare(0, 14, "# sj-canh-bao ") == 0) { const int v = std::atoi(line.c_str() + 14); if (v >= 1) data_.fileVersion = v; }
            else if (line.compare(0, 7, "# next=") == 0) { const long n = std::atol(line.c_str() + 7); if (n > 0) declaredNext = uint32_t(n); }
            continue;
        }
        const auto f = split(line);
        int64_t t = 0, idv = 0;
        if (f.size() < 6 || !parseI64(f[0], t) || !parseI64(f[2], idv) || idv <= 0 || idv > 2000000000) { ++data_.skippedLines; continue; }
        const uint32_t id = uint32_t(idv);
        const std::string& ev = f[1];
        if (ev == "mo") {
            AlertKind k; Severity s;
            if (!alertKindFromCode(f[3], k) || !severityFromCode(f[4], s) || find(id)) { ++data_.skippedLines; continue; }
            Alert a; a.id = id; a.kind = k; a.severity = s; a.openedAt = t; a.lastEventAt = t; a.evidence = sanitizeEvidence(f[5]);
            data_.alerts.push_back(a);
        } else if (ev == "nang") {
            Alert* a = find(id); Severity s;
            if (!a || a->closedAt != 0 || !severityFromCode(f[4], s)) { ++data_.skippedLines; continue; }
            a->severity = s; a->evidence = sanitizeEvidence(f[5]); a->lastEventAt = t;
        } else if (ev == "dong") {
            Alert* a = find(id);
            if (!a || a->closedAt != 0) { ++data_.skippedLines; continue; }
            a->closedAt = t; a->lastEventAt = t;
        } else if (ev == "doc") {
            Alert* a = find(id);
            if (!a) { ++data_.skippedLines; continue; }
            a->seen = true; if (t > a->lastEventAt) a->lastEventAt = t;
        } else {
            ++data_.skippedLines;
        }
    }
    data_.newerThanApp = data_.fileVersion > 1;
    uint32_t mx = 0;
    for (const auto& a : data_.alerts) if (a.id > mx) mx = a.id;
    data_.nextId = (mx + 1 > declaredNext) ? mx + 1 : declaredNext;
}

bool AlertStore::appendEvent(const std::string& line) {
    bool ok = false;
    if (!data_.newerThanApp) {
        if (data_.tailDamaged) compact(0);   // dòng cuối cụt: ghi lại tệp trước khi nối (mốc 0: không bỏ gì)
        if (!fsx::makeDirs(fsx::parent(path_))) ok = false;
        else {
            // tệp mới tạo hay bản 1 không có dòng phiên bản: ghi đầu tệp trước
            if (!fsx::exists(path_)) fsx::writeAtomic(path_, kHeader);
            ok = fsx::appendLine(path_, line);
        }
    }
    if (health_ && !data_.newerThanApp) health_->onWrite(ok);
    if (!ok && !data_.newerThanApp && log_) {
        LogLine l; l.t = 0; l.level = LogLevel::Warn; l.code = ErrCode::WriteFailed; l.area = "alerts"; l.detail = "append";
        log_->log(l);
    }
    return ok;
}

uint32_t AlertStore::open(int64_t t, AlertKind kind, Severity sev, const std::string& evidence) {
    const std::string ev = sanitizeEvidence(evidence);
    const uint32_t id = data_.nextId;
    if (!appendEvent(eventLine(t, "mo", id, alertKindCode(kind), severityCode(sev), ev))) return 0;
    Alert a; a.id = id; a.kind = kind; a.severity = sev; a.openedAt = t; a.lastEventAt = t; a.evidence = ev;
    data_.alerts.push_back(a);
    data_.nextId = id + 1;
    return id;
}

bool AlertStore::raise(int64_t t, uint32_t id, Severity sev, const std::string& evidence) {
    Alert* a = find(id);
    if (!a || a->closedAt != 0) return false;
    const std::string ev = sanitizeEvidence(evidence);
    if (!appendEvent(eventLine(t, "nang", id, alertKindCode(a->kind), severityCode(sev), ev))) return false;
    a->severity = sev; a->evidence = ev; a->lastEventAt = t;
    return true;
}

bool AlertStore::close(int64_t t, uint32_t id) {
    Alert* a = find(id);
    if (!a || a->closedAt != 0) return false;
    if (!appendEvent(eventLine(t, "dong", id, "", "", ""))) return false;
    a->closedAt = t; a->lastEventAt = t;
    return true;
}

bool AlertStore::markAllSeen(int64_t t) {
    bool all = true;
    for (auto& a : data_.alerts) {
        if (a.seen) continue;
        if (appendEvent(eventLine(t, "doc", a.id, "", "", ""))) { a.seen = true; if (t > a.lastEventAt) a.lastEventAt = t; }
        else all = false;
    }
    return all;
}

bool AlertStore::compact(int64_t now, int keepDays) {
    if (data_.newerThanApp) return false;
    const int64_t limit = now - int64_t(keepDays) * 86400;
    bool any = false;
    for (const auto& a : data_.alerts) if (a.closedAt != 0 && a.lastEventAt < limit) { any = true; break; }
    if (!any && !data_.tailDamaged) return false;
    std::string out = kHeader;
    out += "# next=" + std::to_string(data_.nextId) + "\n";
    std::vector<Alert> keep;
    for (const auto& a : data_.alerts) {
        if (a.closedAt != 0 && a.lastEventAt < limit) continue;
        keep.push_back(a);
        out += eventLine(a.openedAt, "mo", a.id, alertKindCode(a.kind), severityCode(a.severity), a.evidence) + "\n";
        if (a.closedAt != 0) out += eventLine(a.closedAt, "dong", a.id, "", "", "") + "\n";
        if (a.seen) out += eventLine(a.lastEventAt, "doc", a.id, "", "", "") + "\n";
    }
    const bool ok = fsx::writeAtomic(path_, out);
    if (health_) health_->onWrite(ok);
    if (ok) { data_.alerts = keep; data_.tailDamaged = false; }
    return ok;
}

} // namespace sj
