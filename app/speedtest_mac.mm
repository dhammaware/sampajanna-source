// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền của máy đo tốc độ cho macOS: NSURLSession của hệ điều hành (như kiểm bản mới), không cookie, không bộ nhớ đệm.
// Hệ điều hành gọi lại ở hàng đợi riêng; chỉ ghi sự kiện vào hàng đợi chung, không gọi thẳng sang giao diện.
#include "speedtest.h"
#import <Foundation/Foundation.h>
#include <map>
#include <mutex>

namespace {

struct Task { int id; qint64 max; qint64 got; bool isPost; };

struct Shared {
    std::mutex m;
    std::map<NSUInteger, Task> tasks;       // theo taskIdentifier; bỏ khỏi đây là bỏ mọi sự kiện của nó
    std::vector<sj::NetEvent> events;
    void push(int id, sj::NetEvent::Type t, qint64 n, const QString& colo = QString()) { events.push_back({id, t, n, sj::speedNowMs(), colo}); }
};

} // namespace

@interface SJSpeedDelegate : NSObject <NSURLSessionDataDelegate>
- (instancetype)initWithState:(std::shared_ptr<Shared>)state;
@end

@implementation SJSpeedDelegate {
    std::shared_ptr<Shared> _s;
}
- (instancetype)initWithState:(std::shared_ptr<Shared>)state {
    if ((self = [super init])) _s = state;
    return self;
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data {
    std::lock_guard<std::mutex> l(_s->m);
    auto it = _s->tasks.find(task.taskIdentifier);
    if (it == _s->tasks.end() || it->second.isPost) return;   // thân trả lời của POST không tính
    it->second.got += qint64(data.length);
    if (it->second.got > it->second.max) {                    // máy chủ gửi quá phần đã xin: ngắt
        _s->push(it->second.id, sj::NetEvent::Fail, 0);
        _s->tasks.erase(it);
        [task cancel];
        return;
    }
    _s->push(it->second.id, sj::NetEvent::Data, qint64(data.length));
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didSendBodyData:(int64_t)sent totalBytesSent:(int64_t)total totalBytesExpectedToSend:(int64_t)expected {
    std::lock_guard<std::mutex> l(_s->m);
    auto it = _s->tasks.find(task.taskIdentifier);
    if (it != _s->tasks.end()) _s->push(it->second.id, sj::NetEvent::Data, qint64(sent));
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))handler {
    handler(nil);   // không theo chuyển hướng
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    std::lock_guard<std::mutex> l(_s->m);
    auto it = _s->tasks.find(task.taskIdentifier);
    if (it == _s->tasks.end()) return;
    NSHTTPURLResponse* http = [task.response isKindOfClass:[NSHTTPURLResponse class]] ? (NSHTTPURLResponse*)task.response : nil;
    QString colo;
    for (NSString* key in http.allHeaderFields)
        if ([key caseInsensitiveCompare:@"X-Speed-Colo"] == NSOrderedSame) colo = QString::fromNSString(http.allHeaderFields[key]).left(8);
    const bool ok = !error && http.statusCode == 200;
    _s->push(it->second.id, ok ? sj::NetEvent::Done : sj::NetEvent::Fail, 0, colo);
    _s->tasks.erase(it);
}
@end

namespace sj {
namespace {

class MacSpeedTransport : public SpeedTransport {
public:
    MacSpeedTransport() {
        NSURLSessionConfiguration* c = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        c.HTTPShouldSetCookies = NO;
        c.URLCache = nil;
        c.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
        c.timeoutIntervalForRequest = 8;
        c.HTTPMaximumConnectionsPerHost = 6;
        session_ = [NSURLSession sessionWithConfiguration:c delegate:[[SJSpeedDelegate alloc] initWithState:s_] delegateQueue:nil];
    }
    ~MacSpeedTransport() override {
        abortAll();
        [session_ invalidateAndCancel];
    }
    void get(int id, const QUrl& url, qint64 maxBytes) override {
        @autoreleasepool {
            NSMutableURLRequest* rq = request(url);
            add([session_ dataTaskWithRequest:rq], {id, maxBytes, 0, false});
        }
    }
    void post(int id, const QUrl& url, const QByteArray& body) override {
        @autoreleasepool {
            NSMutableURLRequest* rq = request(url);
            rq.HTTPMethod = @"POST";
            [rq setValue:@"application/octet-stream" forHTTPHeaderField:@"Content-Type"];
            add([session_ uploadTaskWithRequest:rq fromData:body.toNSData()], {id, 0, 0, true});
        }
    }
    void abortAll() override {
        {
            std::lock_guard<std::mutex> l(s_->m);
            s_->tasks.clear();
            s_->events.clear();
        }
        [session_ getAllTasksWithCompletionHandler:^(NSArray<NSURLSessionTask*>* all) {
            for (NSURLSessionTask* t in all) [t cancel];
        }];
    }
    std::vector<NetEvent> take() override {
        std::lock_guard<std::mutex> l(s_->m);
        std::vector<NetEvent> out;
        out.swap(s_->events);
        return out;
    }

private:
    static NSMutableURLRequest* request(const QUrl& url) {
        NSMutableURLRequest* rq = [NSMutableURLRequest requestWithURL:url.toNSURL()];
        [rq setValue:@"Sampajanna" forHTTPHeaderField:@"User-Agent"];
        [rq setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];
        [rq setValue:@"1" forHTTPHeaderField:@"X-Sampajanna-Speed"];
        return rq;
    }
    void add(NSURLSessionTask* task, const Task& t) {
        {
            std::lock_guard<std::mutex> l(s_->m);
            s_->tasks[task.taskIdentifier] = t;
        }
        [task resume];
    }
    std::shared_ptr<Shared> s_ = std::make_shared<Shared>();
    NSURLSession* session_ = nil;
};

} // namespace

std::unique_ptr<SpeedTransport> makeSpeedTransport() { return std::unique_ptr<SpeedTransport>(new MacSpeedTransport()); }

} // namespace sj
