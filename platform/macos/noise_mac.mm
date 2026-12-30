// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Micro trên macOS: AudioQueue (có từ 10.5) để thu, AVFoundation để hỏi và đọc quyền (từ macOS 10.14; 10.13 trở
// xuống không có quyền micro riêng). Info.plist phải có NSMicrophoneUsageDescription, thiếu thì hệ điều hành đóng
// ứng dụng ngay khi mở micro.
#include "sampajanna/noise.h"
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#include <chrono>
#include <thread>

namespace sj {
namespace {

struct Ctx { LevelMeter* meter; };

void onInput(void* user, AudioQueueRef q, AudioQueueBufferRef buf, const AudioTimeStamp*, UInt32, const AudioStreamPacketDescription*) {
    auto* c = static_cast<Ctx*>(user);
    c->meter->feed(static_cast<const int16_t*>(buf->mAudioData), buf->mAudioDataByteSize / sizeof(int16_t));
    AudioQueueEnqueueBuffer(q, buf, 0, nullptr);
}

MicAccess statusNow() {
    if (@available(macOS 10.14, *)) {
        switch ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]) {
            case AVAuthorizationStatusAuthorized: return MicAccess::Granted;
            case AVAuthorizationStatusDenied:
            case AVAuthorizationStatusRestricted: return MicAccess::Denied;
            default: return MicAccess::Unknown;
        }
    }
    return MicAccess::Unknown;
}

class MacMeter : public NoiseMeter {
public:
    MicAccess access() override { return statusNow(); }
    void requestAccess(std::function<void(MicAccess)> done) override {
        if (@available(macOS 10.14, *)) {
            if (statusNow() == MicAccess::Unknown) {
                auto cb = std::make_shared<std::function<void(MicAccess)>>(std::move(done));
                [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted) {
                    (*cb)(granted ? MicAccess::Granted : MicAccess::Denied);
                }];
                return;
            }
        }
        done(statusNow());
    }
    int sampleRate() const override { return 16000; }
    MicAccess capture(int seconds, const std::atomic<bool>& cancel, LevelMeter& meter) override {
        if (statusNow() == MicAccess::Denied) return MicAccess::Denied;
        AudioStreamBasicDescription f{};
        f.mSampleRate = 16000; f.mFormatID = kAudioFormatLinearPCM;
        f.mFormatFlags = kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
        f.mBitsPerChannel = 16; f.mChannelsPerFrame = 1; f.mFramesPerPacket = 1;
        f.mBytesPerFrame = 2; f.mBytesPerPacket = 2;
        Ctx ctx{&meter};
        AudioQueueRef q = nullptr;
        if (AudioQueueNewInput(&f, onInput, &ctx, nullptr, nullptr, 0, &q) != noErr || !q) return MicAccess::NoDevice;
        AudioQueueBufferRef bufs[3] = {};
        for (auto& b : bufs) {
            AudioQueueAllocateBuffer(q, 1600 * 2, &b);   // 100 ms
            AudioQueueEnqueueBuffer(q, b, 0, nullptr);
        }
        if (AudioQueueStart(q, nullptr) != noErr) { AudioQueueDispose(q, true); return statusNow() == MicAccess::Unknown ? MicAccess::Denied : MicAccess::NoDevice; }
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        while (!cancel.load() && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        AudioQueueStop(q, true);
        AudioQueueDispose(q, true);
        NoiseResult nr;
        if (meter.result(nr) && nr.silent) return MicAccess::Denied;   // người dùng bấm Không cho phép: hệ điều hành trả toàn số 0
        return MicAccess::Granted;
    }
};

} // namespace

std::unique_ptr<NoiseMeter> makeNoiseMeter() { return std::make_unique<MacMeter>(); }

} // namespace sj
