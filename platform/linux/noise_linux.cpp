// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Micro trên Linux qua PulseAudio (cũng là cổng của PipeWire). Nạp libpulse-simple lúc chạy bằng dlopen,
// nên máy thiếu thư viện này chỉ không có tính năng đo, ứng dụng vẫn chạy. Khai báo tối thiểu, không cần tệp đầu.
#include "sampajanna/noise.h"
#include <dlfcn.h>
#include <chrono>
#include <thread>
#include <vector>

namespace sj {
namespace {

struct PaSpec { int format; uint32_t rate; uint8_t channels; };   // pa_sample_spec
constexpr int kPaS16LE = 3;
constexpr int kPaRecord = 2;                                       // PA_STREAM_RECORD
using NewFn = void* (*)(const char*, const char*, int, const char*, const char*, const PaSpec*, const void*, const void*, int*);
using ReadFn = int (*)(void*, void*, size_t, int*);
using FreeFn = void (*)(void*);

class LinuxMeter : public NoiseMeter {
public:
    LinuxMeter() {
        lib_ = dlopen("libpulse-simple.so.0", RTLD_LAZY);
        if (lib_) {
            new_ = (NewFn)dlsym(lib_, "pa_simple_new");
            read_ = (ReadFn)dlsym(lib_, "pa_simple_read");
            free_ = (FreeFn)dlsym(lib_, "pa_simple_free");
        }
    }
    ~LinuxMeter() override { if (lib_) dlclose(lib_); }
    bool ok() const { return new_ && read_ && free_; }
    MicAccess access() override { return ok() ? MicAccess::Unknown : MicAccess::NoDevice; }
    void requestAccess(std::function<void(MicAccess)> done) override { done(access()); }
    int sampleRate() const override { return 16000; }
    MicAccess capture(int seconds, const std::atomic<bool>& cancel, LevelMeter& meter) override {
        if (!ok()) return MicAccess::NoDevice;
        PaSpec ss{kPaS16LE, 16000, 1};
        int err = 0;
        void* s = new_(nullptr, "Sampajanna", kPaRecord, nullptr, "noise level", &ss, nullptr, nullptr, &err);
        if (!s) return MicAccess::NoDevice;
        std::vector<int16_t> buf(1600);   // 100 ms
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        while (!cancel.load() && std::chrono::steady_clock::now() < end) {
            if (read_(s, buf.data(), buf.size() * sizeof(int16_t), &err) < 0) break;
            meter.feed(buf.data(), buf.size());
        }
        free_(s);
        return MicAccess::Granted;
    }
private:
    void* lib_ = nullptr;
    NewFn new_ = nullptr;
    ReadFn read_ = nullptr;
    FreeFn free_ = nullptr;
};

} // namespace

std::unique_ptr<NoiseMeter> makeNoiseMeter() { return std::make_unique<LinuxMeter>(); }

} // namespace sj
