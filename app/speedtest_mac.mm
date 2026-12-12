// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền cho macOS: NSURLSession của hệ điều hành; WebSocket (NSURLSessionWebSocketTask) có từ macOS 10.15.
// Không cookie, không bộ nhớ đệm, không theo chuyển hướng. Hàm gọi lại chỉ ghi sự kiện vào hàng đợi chung.
#include "speednet.h"
#import <Foundation/Foundation.h>
#include <mutex>

namespace {

struct Shared {
    std::mutex m;
    std::vector<sj::NetEvent> events;
    unsigned gen = 0;      // tăng khi bỏ mọi kết nối
    unsigned current() { std::lock_guard<std::mutex> l(m); return gen; }
    void push(unsigned g, int id, sj::NetEvent::Type t, qint64 n = 0, int status = 0, const QByteArray& body = QByteArray()) {
        std::lock_guard<std::mutex> l(m);
        if (g == gen) events.push_back({id, t, n, sj::speedNowMs(), status, body});
    }
};

} // namespace

API_AVAILABLE(macos(10.15))
@interface SJNdtDelegate : NSObject <NSURLSessionWebSocketDelegate>
- (instancetype)initWithState:(std::shared_ptr<Shared>)state;
@end

@implementation SJNdtDelegate {
    std::shared_ptr<Shared> _s;
}
- (instancetype)initWithState:(std::shared_ptr<Shared>)state {
    if ((self = [super init])) _s = state;
    return self;
}
// Thẻ của từng việc ghi "lượt:số hiệu" ở taskDescription.
static void tagOf(NSURLSessionTask* t, unsigned& g, int& id) {
    NSArray<NSString*>* p = [t.taskDescription componentsSeparatedByString:@":"];
    g = p.count == 2 ? unsigned(p[0].intValue) : 0;
    id = p.count == 2 ? p[1].intValue : -1;
}
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didOpenWithProtocol:(NSString*)protocol {
    unsigned g; int id; tagOf(task, g, id);
    _s->push(g, id, sj::NetEvent::Open);
}
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didCloseWithCode:(NSURLSessionWebSocketCloseCode)code reason:(NSData*)reason {
    unsigned g; int id; tagOf(task, g, id);
    _s->push(g, id, sj::NetEvent::Closed);
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (!error || ![task isKindOfClass:[NSURLSessionWebSocketTask class]]) return;
    unsigned g; int id; tagOf(task, g, id);
    _s->push(g, id, sj::NetEvent::Fail);
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))handler {
    handler(nil);
}
@end

namespace {

API_AVAILABLE(macos(10.15))
void receiveNext(NSURLSessionWebSocketTask* task, std::shared_ptr<Shared> s, unsigned g, int id) {
    [task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage* m, NSError* error) {
        if (error || s->current() != g) return;   // đóng hay lỗi: delegate báo
        if (m.type == NSURLSessionWebSocketMessageTypeString) {
            const QByteArray text = QString::fromNSString(m.string).toUtf8();
            s->push(g, id, sj::NetEvent::Text, text.size(), 0, text);
        } else {
            s->push(g, id, sj::NetEvent::Binary, qint64(m.data.length));
        }
        receiveNext(task, s, g, id);
    }];
}

API_AVAILABLE(macos(10.15))
void sendNext(NSURLSessionWebSocketTask* task, std::shared_ptr<Shared> s, unsigned g, int id, std::shared_ptr<sj::UploadPlan> plan) {
    if (s->current() != g) return;
    const QByteArray bytes = plan->next(sj::speedNowMs());
    if (bytes.isEmpty()) {
        [task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeNormalClosure reason:nil];
        return;
    }
    const qint64 n = bytes.size();
    NSURLSessionWebSocketMessage* m = [[NSURLSessionWebSocketMessage alloc] initWithData:bytes.toNSData()];
    [task sendMessage:m completionHandler:^(NSError* error) {
        if (error) return;
        s->push(g, id, sj::NetEvent::Sent, n);
        sendNext(task, s, g, id, plan);
    }];
}

} // namespace

namespace sj {
namespace {

class API_AVAILABLE(macos(10.15)) MacSpeedTransport : public SpeedTransport {
public:
    explicit MacSpeedTransport(const QString& userAgent) {
        NSURLSessionConfiguration* c = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        c.HTTPShouldSetCookies = NO;
        c.URLCache = nil;
        c.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
        c.timeoutIntervalForRequest = 10;
        c.HTTPAdditionalHeaders = @{ @"User-Agent" : userAgent.toNSString() };
        session_ = [NSURLSession sessionWithConfiguration:c delegate:[[SJNdtDelegate alloc] initWithState:s_] delegateQueue:nil];
    }
    ~MacSpeedTransport() override {
        abortAll();
        [session_ invalidateAndCancel];
    }
    void httpGet(int id, const QUrl& url) override {
        @autoreleasepool {
            std::shared_ptr<Shared> s = s_;
            const unsigned g = s->current();
            NSURLSessionDataTask* t = [session_ dataTaskWithURL:url.toNSURL() completionHandler:^(NSData* data, NSURLResponse* r, NSError* error) {
                if (error || ![r isKindOfClass:[NSHTTPURLResponse class]] || data.length > 262144) { s->push(g, id, NetEvent::Fail); return; }
                s->push(g, id, NetEvent::Response, 0, int(((NSHTTPURLResponse*)r).statusCode), QByteArray::fromNSData(data));
            }];
            [t resume];
        }
    }
    void wsOpen(int id, const QUrl& url) override {
        @autoreleasepool {
            const unsigned g = s_->current();
            socket_ = [session_ webSocketTaskWithURL:url.toNSURL() protocols:@[ @(kNdtProtocol) ]];
            socket_.maximumMessageSize = 1 << 24;   // đặc tả ndt7
            socket_.taskDescription = [NSString stringWithFormat:@"%u:%d", g, id];
            [socket_ resume];
            receiveNext(socket_, s_, g, id);
        }
    }
    void wsUpload(int id, std::shared_ptr<UploadPlan> plan) override {
        if (socket_) sendNext(socket_, s_, s_->current(), id, plan);
    }
    void abortAll() override {
        {
            std::lock_guard<std::mutex> l(s_->m);
            ++s_->gen;
            s_->events.clear();
        }
        [socket_ cancel];
        socket_ = nil;
    }
    std::vector<NetEvent> take() override {
        std::lock_guard<std::mutex> l(s_->m);
        std::vector<NetEvent> out;
        out.swap(s_->events);
        return out;
    }

private:
    std::shared_ptr<Shared> s_ = std::make_shared<Shared>();
    NSURLSession* session_ = nil;
    NSURLSessionWebSocketTask* socket_ = nil;
};

} // namespace

bool speedSupported() {
    if (@available(macOS 10.15, *)) return true;
    return false;
}
std::unique_ptr<SpeedTransport> makeSpeedTransport(const QString& userAgent) {
    if (@available(macOS 10.15, *)) return std::unique_ptr<SpeedTransport>(new MacSpeedTransport(userAgent));
    return nullptr;
}

} // namespace sj
