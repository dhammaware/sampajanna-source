// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Linux: đọc /sys và /proc. Dùng để kiểm thử lõi trên CI và cho bản Linux sau này.
#include "sampajanna/reader.h"
#include <dirent.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <fstream>
#include <map>
#include <sstream>

namespace sj {
namespace {

std::optional<double> readNum(const std::string& p) {
    std::ifstream in(p);
    double v;
    if (in >> v) return v;
    return std::nullopt;
}
std::string readStr(const std::string& p) {
    std::ifstream in(p);
    std::string s;
    std::getline(in, s);
    return s;
}

class LinuxReader : public Reader {
public:
    Snapshot read() override {
        Snapshot s;
        s.unixTime = time(nullptr);
        readBattery(s.battery);
        readThermal(s.thermal);
        readLoad(s.load);
        readProcs(s);
        return s;
    }
    std::string osName() override { return "Linux"; }

private:
    void readBattery(Battery& b) {
        for (const char* n : {"BAT0", "BAT1", "BAT2"}) {
            const std::string d = std::string("/sys/class/power_supply/") + n + "/";
            if (readStr(d + "type") != "Battery") continue;
            b.present = true;
            b.source = Source::BatteryGauge;
            b.percent = readNum(d + "capacity");
            const std::string st = readStr(d + "status");
            b.charging = st == "Charging";
            b.onAc = st == "Charging" || st == "Full" || st == "Not charging";
            // energy_* (µWh) hoặc charge_* (µAh, nhân điện áp thiết kế)
            if (auto f = readNum(d + "energy_full")) {
                b.fullWh = *f / 1e6;
                if (auto x = readNum(d + "energy_full_design")) b.designWh = *x / 1e6;
                if (auto x = readNum(d + "energy_now")) b.nowWh = *x / 1e6;
                if (auto x = readNum(d + "power_now")) b.rateW = (*b.charging ? 1 : -1) * *x / 1e6;
            } else if (auto c = readNum(d + "charge_full")) {
                const double v = readNum(d + "voltage_min_design").value_or(readNum(d + "voltage_now").value_or(0)) / 1e6;
                if (v > 0) {
                    b.fullWh = *c / 1e6 * v;
                    if (auto x = readNum(d + "charge_full_design")) b.designWh = *x / 1e6 * v;
                    if (auto x = readNum(d + "charge_now")) b.nowWh = *x / 1e6 * v;
                }
            }
            if (auto x = readNum(d + "cycle_count"); x && *x > 0) b.cycles = int(*x);
            if (auto x = readNum(d + "temp")) b.tempC = *x / 10.0;
            return;
        }
    }
    void readThermal(Thermal& t) {
        // hwmon: tìm cảm biến CPU (coretemp, k10temp, zenpower, cpu_thermal)
        for (int i = 0; i < 16; ++i) {
            const std::string d = "/sys/class/hwmon/hwmon" + std::to_string(i) + "/";
            const std::string n = readStr(d + "name");
            if (n.empty()) continue;
            if (n == "coretemp" || n == "k10temp" || n == "zenpower" || n == "cpu_thermal") {
                if (auto v = readNum(d + "temp1_input")) { t.cpuC = *v / 1000.0; t.cpuSource = Source::CpuSensor; }
                break;
            }
        }
        if (auto v = readNum("/sys/class/thermal/thermal_zone0/temp")) t.zoneC = *v / 1000.0;
        auto cur = readNum("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
        auto max = readNum("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq");
        if (cur && max && *max > 0) t.perfPercent = *cur / *max * 100.0;
    }
    void readLoad(Load& l) {
        std::ifstream st("/proc/stat");
        std::string cpu;
        unsigned long long u, n, s, idle, io, irq, sirq, steal;
        if (st >> cpu >> u >> n >> s >> idle >> io >> irq >> sirq >> steal) {
            const unsigned long long busy = u + n + s + irq + sirq + steal, total = busy + idle + io;
            if (prevTotal_ && total > prevTotal_) l.cpuPercent = 100.0 * double(busy - prevBusy_) / double(total - prevTotal_);
            cpuDelta_ = total - prevTotal_;
            prevBusy_ = busy; prevTotal_ = total;
        }
        std::ifstream mi("/proc/meminfo");
        std::string k; unsigned long long v; std::string unit;
        unsigned long long total = 0, avail = 0;
        while (mi >> k >> v >> unit) {
            if (k == "MemTotal:") total = v * 1024;
            else if (k == "MemAvailable:") avail = v * 1024;
        }
        if (total) { l.ramTotal = total; l.ramUsed = total - avail; }
        struct statvfs fs{};
        if (statvfs("/", &fs) == 0) {
            l.diskTotal = uint64_t(fs.f_blocks) * fs.f_frsize;
            l.diskFree = uint64_t(fs.f_bavail) * fs.f_frsize;
        }
    }
    void readProcs(Snapshot& s) {
        DIR* d = opendir("/proc");
        if (!d) return;
        const long page = sysconf(_SC_PAGESIZE);
        std::map<uint32_t, unsigned long long> now;
        while (dirent* e = readdir(d)) {
            const uint32_t pid = uint32_t(std::atoi(e->d_name));
            if (pid == 0) continue;
            std::ifstream f("/proc/" + std::string(e->d_name) + "/stat");
            std::string line;
            if (!std::getline(f, line)) continue;
            const auto l = line.find('('), r = line.rfind(')');
            if (l == std::string::npos || r == std::string::npos) continue;
            ProcSample p;
            p.pid = pid;
            p.app = line.substr(l + 1, r - l - 1);
            std::istringstream rest(line.substr(r + 2));
            std::string tok;
            unsigned long long ut = 0, stt = 0; long rss = 0;
            for (int i = 3; rest >> tok; ++i) {
                if (i == 14) ut = std::stoull(tok);
                else if (i == 15) stt = std::stoull(tok);
                else if (i == 24) { rss = std::stol(tok); break; }
            }
            const unsigned long long ticks = ut + stt;
            now[pid] = ticks;
            if (auto it = prevProc_.find(pid); it != prevProc_.end() && cpuDelta_ > 0)
                p.cpuPercent = 100.0 * double(ticks - it->second) / double(cpuDelta_);
            p.ramBytes = uint64_t(rss) * uint64_t(page);
            s.procs.push_back(p);
        }
        closedir(d);
        prevProc_.swap(now);
    }
    unsigned long long prevBusy_ = 0, prevTotal_ = 0, cpuDelta_ = 0;
    std::map<uint32_t, unsigned long long> prevProc_;
};

} // namespace

std::unique_ptr<Reader> makeReader() { return std::make_unique<LinuxReader>(); }

} // namespace sj
