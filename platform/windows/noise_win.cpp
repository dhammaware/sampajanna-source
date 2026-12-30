// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Micro trên Windows qua waveIn (winmm): có từ Windows 7, không cần COM. Windows 10 trở lên chặn micro của
// ứng dụng máy tính bằng công tắc Quyền riêng tư > Micro: khi bị chặn, waveIn vẫn mở được nhưng chỉ trả toàn
// số 0, nên toàn số 0 được báo là Denied (cũng gặp khi micro bị tắt tiếng).
#include "sampajanna/noise.h"
#include <windows.h>
#include <mmsystem.h>
#include <chrono>
#include <vector>

namespace sj {
namespace {

class WinMeter : public NoiseMeter {
public:
    MicAccess access() override { return waveInGetNumDevs() == 0 ? MicAccess::NoDevice : MicAccess::Unknown; }
    void requestAccess(std::function<void(MicAccess)> done) override { done(access()); }
    int sampleRate() const override { return 16000; }
    MicAccess capture(int seconds, const std::atomic<bool>& cancel, LevelMeter& meter) override {
        if (waveInGetNumDevs() == 0) return MicAccess::NoDevice;
        WAVEFORMATEX fmt{};
        fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 1; fmt.nSamplesPerSec = 16000;
        fmt.wBitsPerSample = 16; fmt.nBlockAlign = 2; fmt.nAvgBytesPerSec = 32000;
        HWAVEIN h = nullptr;
        const MMRESULT r = waveInOpen(&h, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL);
        if (r != MMSYSERR_NOERROR) return r == MMSYSERR_NODRIVER || r == MMSYSERR_BADDEVICEID ? MicAccess::NoDevice : MicAccess::Denied;
        constexpr int kBufs = 4, kSamples = 1600;   // 100 ms mỗi bộ đệm
        std::vector<int16_t> data(size_t(kBufs) * kSamples);
        WAVEHDR hdr[kBufs] = {};
        for (int i = 0; i < kBufs; ++i) {
            hdr[i].lpData = reinterpret_cast<LPSTR>(&data[size_t(i) * kSamples]);
            hdr[i].dwBufferLength = kSamples * sizeof(int16_t);
            waveInPrepareHeader(h, &hdr[i], sizeof(WAVEHDR));
            waveInAddBuffer(h, &hdr[i], sizeof(WAVEHDR));
        }
        waveInStart(h);
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        int next = 0;
        while (!cancel.load() && std::chrono::steady_clock::now() < end) {
            WAVEHDR& w = hdr[next];
            if (w.dwFlags & WHDR_DONE) {
                meter.feed(reinterpret_cast<const int16_t*>(w.lpData), w.dwBytesRecorded / sizeof(int16_t));
                w.dwFlags &= ~DWORD(WHDR_DONE);
                waveInAddBuffer(h, &w, sizeof(WAVEHDR));
                next = (next + 1) % kBufs;
            } else {
                Sleep(20);
            }
        }
        waveInStop(h);
        waveInReset(h);
        for (int i = 0; i < kBufs; ++i) waveInUnprepareHeader(h, &hdr[i], sizeof(WAVEHDR));
        waveInClose(h);
        NoiseResult nr;
        if (meter.result(nr) && nr.silent) return MicAccess::Denied;
        return MicAccess::Granted;
    }
};

} // namespace

std::unique_ptr<NoiseMeter> makeNoiseMeter() { return std::make_unique<WinMeter>(); }

} // namespace sj
