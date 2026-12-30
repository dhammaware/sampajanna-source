// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/noise.h"
#include "sampajanna/fsutil.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace sj {

NoiseLevel noiseLevelOf(double db) {
    if (db < 40) return NoiseLevel::Quiet;
    if (db < 55) return NoiseLevel::Normal;
    if (db < 70) return NoiseLevel::Loud;
    return NoiseLevel::VeryLoud;
}

double estimateDb(double dbfs) {
    return std::min(110.0, std::max(20.0, dbfs + kNoiseOffsetDb));
}

namespace {
double rmsToDb(double meanSq) {
    // Sàn -120 dBFS để im lặng tuyệt đối không ra vô cực.
    const double rms = std::sqrt(std::max(meanSq, 1e-12));
    return estimateDb(20.0 * std::log10(rms));
}
} // namespace

LevelMeter::LevelMeter(int sampleRate) : rate_(sampleRate > 0 ? sampleRate : 16000), blockLen_(rate_ / 10) {}

void LevelMeter::feed(const int16_t* s, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        const double x = double(s[i]) / 32768.0;
        if (s[i] != 0) anyNonZero_ = true;
        sumSq_ += x * x;
        if (++inBlock_ == size_t(blockLen_)) {
            const double ms = sumSq_ / double(blockLen_);
            totalEnergy_ += ms;
            peakRms_ = std::max(peakRms_, ms);
            ++blocks_;
            sumSq_ = 0; inBlock_ = 0;
            if (onBlock_) onBlock_(rmsToDb(ms));
        }
    }
}

void LiveLevels::push(double db) {
    std::lock_guard<std::mutex> g(m_);
    recent_.push_back(float(db));
    if (recent_.size() > size_t(kLiveKeepBlocks)) recent_.pop_front();
    energy_ += std::pow(10.0, db / 10.0);
    peak_ = count_ == 0 ? db : std::max(peak_, db);
    now_ = db; ++count_;
}

LiveSnapshot LiveLevels::snapshot() const {
    std::lock_guard<std::mutex> g(m_);
    LiveSnapshot s;
    s.recent.assign(recent_.begin(), recent_.end());
    s.count = count_; s.now = now_; s.peak = peak_;
    s.avg = count_ ? 10.0 * std::log10(energy_ / count_) : 0;
    return s;
}

void LiveLevels::reset() {
    std::lock_guard<std::mutex> g(m_);
    recent_.clear(); energy_ = 0; peak_ = 0; now_ = 0; count_ = 0;
}

bool LevelMeter::result(NoiseResult& out) const {
    if (blocks_ == 0) return false;
    out.avgDb = rmsToDb(totalEnergy_ / blocks_);
    out.peakDb = rmsToDb(peakRms_);
    out.seconds = blocks_ / 10;
    out.silent = !anyNonZero_;
    return true;
}

std::vector<NoiseResult> NoiseStore::load() const {
    std::vector<NoiseResult> v;
    std::string all;
    if (!fsx::readAll(path_, all)) return v;
    std::istringstream in(all);
    std::string line;
    while (std::getline(in, line)) {
        long long t = 0; double a = 0, p = 0; int sec = 0;
        if (std::sscanf(line.c_str(), "%lld,%lf,%lf,%d", &t, &a, &p, &sec) != 4) continue;   // dòng hỏng bỏ qua
        if (t <= 0 || !(a >= 0 && a <= 200) || !(p >= 0 && p <= 200)) continue;
        NoiseResult r; r.unixTime = t; r.avgDb = a; r.peakDb = p; r.seconds = sec;
        v.push_back(r);
    }
    return v;
}

bool NoiseStore::add(const NoiseResult& r) {
    std::vector<NoiseResult> v = load();
    v.push_back(r);
    const int64_t cutoff = r.unixTime - int64_t(30) * 86400;
    v.erase(std::remove_if(v.begin(), v.end(), [cutoff](const NoiseResult& x) { return x.unixTime < cutoff; }), v.end());
    if (v.size() > 2000) v.erase(v.begin(), v.begin() + (v.size() - 2000));
    std::string out;
    char b[96];
    for (const auto& x : v) {
        std::snprintf(b, sizeof b, "%lld,%.1f,%.1f,%d\n", (long long)x.unixTime, x.avgDb, x.peakDb, x.seconds);
        out += b;
    }
    fsx::makeDirs(fsx::parent(path_));
    return fsx::writeAtomic(path_, out);
}

bool NoiseStore::clear() {
    if (!fsx::exists(path_)) return true;
    return fsx::removeFile(path_);
}

} // namespace sj
