// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/history.h"
#include "sampajanna/clock.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/paths.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <sstream>

namespace sj {

namespace {

constexpr int kVersion = 2;
const char* const kHeader = "# sj-pin 2\n# ngay,day_wh,thiet_ke_wh,chu_ky,uoc_tinh\n";

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t a = 0;
    for (;;) {
        const size_t b = s.find(sep, a);
        if (b == std::string::npos) { out.push_back(s.substr(a)); break; }
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}

bool digits(const std::string& s, size_t from, size_t n) {
    if (s.size() < from + n) return false;
    for (size_t i = from; i < from + n; ++i) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

bool validDate(const std::string& d) {
    if (d.size() != 10 || !digits(d, 0, 4) || d[4] != '-' || !digits(d, 5, 2) || d[7] != '-' || !digits(d, 8, 2)) return false;
    const int m = std::atoi(d.substr(5, 2).c_str()), dd = std::atoi(d.substr(8, 2).c_str());
    return m >= 1 && m <= 12 && dd >= 1 && dd <= 31;
}

// Số thực với dấu chấm, không phụ thuộc locale. Sai dạng thì trả false.
bool parseNum(const std::string& s, double& out) {
    if (s.empty()) return false;
    std::istringstream is(s); is.imbue(std::locale::classic());
    double v = 0; is >> v;
    if (is.fail() || !is.eof()) return false;
    out = v;
    return true;
}

std::string fmtNum(double v, int decimals) {
    std::ostringstream o; o.imbue(std::locale::classic());
    o.setf(std::ios::fixed); o.precision(decimals);
    o << v;
    return o.str();
}

std::string lineOf(const DayPoint& p) {
    std::string s = p.date + "," + fmtNum(p.fullWh, 2) + "," + fmtNum(p.designWh, 3) + ",";
    if (p.cycles >= 0) s += std::to_string(p.cycles);
    s += ",";
    if (p.estimated >= 0) s += p.estimated ? "1" : "0";
    return s;
}

} // namespace

std::string History::defaultPath() { return fsx::join(dataDir(), "pin.csv"); }

long daysFromDate(const std::string& d) {
    if (d.size() < 10) return 0;
    int y = std::atoi(d.substr(0, 4).c_str()), m = std::atoi(d.substr(5, 2).c_str()), dd = std::atoi(d.substr(8, 2).c_str());
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + dd - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + long(doe) - 719468;
}

HistoryData History::loadData() const {
    HistoryData d;
    std::string all;
    if (!fsx::exists(path_) || !fsx::readAll(path_, all)) return d;
    d.fileVersion = 1;   // không có dòng phiên bản: bản 1 cũ
    if (!all.empty() && all.back() != '\n') {
        d.tailDamaged = true;                       // dòng cuối bị cắt dở: bỏ qua
        const size_t cut = all.rfind('\n');
        all = cut == std::string::npos ? std::string() : all.substr(0, cut + 1);
    }
    std::istringstream in(all);
    std::string line;
    std::vector<DayPoint> raw;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (line.compare(0, 9, "# sj-pin ") == 0) {
                const int v = std::atoi(line.c_str() + 9);
                if (v >= 1) d.fileVersion = v;
            }
            continue;
        }
        const auto f = split(line, ',');
        if (f.size() < 4) { ++d.skippedLines; continue; }
        DayPoint p;
        double full = 0, design = 0;
        if (!validDate(f[0]) || !parseNum(f[1], full) || !parseNum(f[2], design) || full <= 0 || design <= 0) { ++d.skippedLines; continue; }
        p.date = f[0]; p.fullWh = full; p.designWh = design;
        if (!f[3].empty()) {
            char* end = nullptr;
            const long c = std::strtol(f[3].c_str(), &end, 10);
            if (*end != '\0' || c < 0 || c > 1000000) { ++d.skippedLines; continue; }
            p.cycles = int(c);
        }
        if (f.size() >= 5 && !f[4].empty()) {
            if (f[4] == "0") p.estimated = 0; else if (f[4] == "1") p.estimated = 1;
            else { ++d.skippedLines; continue; }
        }
        raw.push_back(p);
    }
    d.newerThanApp = d.fileVersion > kVersion;
    // sắp theo ngày; trùng ngày giữ dòng sau cùng
    std::stable_sort(raw.begin(), raw.end(), [](const DayPoint& a, const DayPoint& b) { return a.date < b.date; });
    for (const auto& p : raw) {
        if (!d.points.empty() && d.points.back().date == p.date) d.points.back() = p;
        else d.points.push_back(p);
    }
    return d;
}

bool History::finish(bool ok, const char* what) {
    if (health_) health_->onWrite(ok);
    if (!ok && log_) {
        LogLine l; l.t = SystemClock().nowUnix(); l.level = LogLevel::Warn; l.code = ErrCode::WriteFailed; l.area = "history"; l.detail = what;
        log_->log(l);
    }
    return ok;
}

bool History::compact(const std::string& today, int keepDays) {
    HistoryData d = loadData();
    if (d.newerThanApp) return false;               // bản mới hơn: không bao giờ ghi lại
    const long t = daysFromDate(today);
    std::string out = kHeader;
    for (const auto& p : d.points) {
        if (t - daysFromDate(p.date) > keepDays) continue;
        out += lineOf(p) + "\n";
    }
    if (!fsx::makeDirs(fsx::parent(path_))) return finish(false, "mkdir");
    return finish(fsx::writeAtomic(path_, out), "compact");
}

bool History::addDay(const std::string& date, const Battery& b, int keepDays) {
    if (!b.fullWh || !b.designWh) return false;
    DayPoint np;
    np.date = date; np.fullWh = *b.fullWh; np.designWh = *b.designWh;
    np.cycles = b.cycles.valueOr(-1);
    np.estimated = (b.fullWh.quality == Quality::Estimated || b.designWh.quality == Quality::Estimated) ? 1 : 0;
    return addPoint(np, keepDays);
}

bool History::addPoint(const DayPoint& np, int keepDays) {
    const std::string& date = np.date;
    if (!validDate(date) || np.fullWh <= 0 || np.designWh <= 0) return false;
    const HistoryData d = loadData();
    if (d.newerThanApp) return false;
    for (const auto& p : d.points) if (p.date == date) return false;   // mỗi ngày một dòng
    const long today = daysFromDate(date);
    bool needCompact = d.fileVersion != kVersion || d.tailDamaged || d.skippedLines > 0;
    for (const auto& p : d.points) if (today - daysFromDate(p.date) > keepDays + kPinCompactSlackDays) { needCompact = true; break; }
    if (!needCompact) {
        if (!fsx::makeDirs(fsx::parent(path_))) return finish(false, "mkdir");
        return finish(fsx::appendLine(path_, lineOf(np)), "append");
    }
    // nén: ghi lại cả tệp (bản 2) kèm điểm mới, cắt điểm quá hạn
    std::string out = kHeader;
    for (const auto& p : d.points) {
        if (today - daysFromDate(p.date) > keepDays) continue;
        out += lineOf(p) + "\n";
    }
    out += lineOf(np) + "\n";
    if (!fsx::makeDirs(fsx::parent(path_))) return finish(false, "mkdir");
    return finish(fsx::writeAtomic(path_, out), "compact");
}

void History::clear() { fsx::removeFile(path_); }

} // namespace sj
