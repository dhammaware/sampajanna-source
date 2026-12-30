// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// macOS: HttpClient bằng NSURLSession (TLS của hệ điều hành; không OpenSSL). Phiên tạm (không cookie, không bộ nhớ
// đệm trên đĩa); chuyển hướng chỉ được trong cùng máy chủ; thân quá giới hạn thì dừng ngay (đặc tả 04 mục 7.2).
#import <Foundation/Foundation.h>
#include "sampajanna/update.h"

@interface SJFetch : NSObject <NSURLSessionDataDelegate>
@property(nonatomic) NSMutableData* body;
@property(nonatomic) NSString* host;
@property(nonatomic) NSUInteger maxBytes;
@property(nonatomic) int maxRedirects;
@property(nonatomic) int redirects;
@property(nonatomic) int status;
@property(nonatomic) BOOL tooLarge, hostBad, failed, tls, timedOut;
@property(nonatomic) dispatch_semaphore_t done;
@end

@implementation SJFetch
- (void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)t willPerformHTTPRedirection:(NSHTTPURLResponse*)r newRequest:(NSURLRequest*)req
  completionHandler:(void (^)(NSURLRequest*))handler {
    NSURL* u = req.URL;
    if (![u.scheme isEqualToString:@"https"] || ![u.host isEqualToString:self.host] || ++self.redirects > self.maxRedirects) {
        self.hostBad = YES;
        handler(nil);           // dừng: không theo
        [t cancel];
        return;
    }
    handler(req);
}
- (void)URLSession:(NSURLSession*)s dataTask:(NSURLSessionDataTask*)t didReceiveResponse:(NSURLResponse*)r
  completionHandler:(void (^)(NSURLSessionResponseDisposition))handler {
    if ([r isKindOfClass:[NSHTTPURLResponse class]]) self.status = int(((NSHTTPURLResponse*)r).statusCode);
    handler(NSURLSessionResponseAllow);
}
- (void)URLSession:(NSURLSession*)s dataTask:(NSURLSessionDataTask*)t didReceiveData:(NSData*)d {
    [self.body appendData:d];
    if (self.body.length > self.maxBytes) { self.tooLarge = YES; [t cancel]; }
}
- (void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)t didCompleteWithError:(NSError*)e {
    if (e && !self.tooLarge && !self.hostBad) {
        self.failed = YES;
        if (e.code == NSURLErrorTimedOut) self.timedOut = YES;
        if (e.code <= NSURLErrorSecureConnectionFailed && e.code >= NSURLErrorClientCertificateRequired) self.tls = YES;
    }
    dispatch_semaphore_signal(self.done);
}
@end

namespace sj {
namespace {

class MacHttpClient final : public HttpClient {
public:
    HttpResult get(const std::string& url, const HttpOptions& o) override {
        HttpResult res;
        @autoreleasepool {
            NSURL* u = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
            if (!u || ![u.scheme isEqualToString:@"https"] || ![u.host isEqualToString:[NSString stringWithUTF8String:o.host.c_str()]]) {
                res.err = ErrCode::ReplyHostNotAllowed; return res;
            }
            NSURLSessionConfiguration* cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
            cfg.HTTPCookieAcceptPolicy = NSHTTPCookieAcceptPolicyNever;
            cfg.HTTPShouldSetCookies = NO;
            cfg.URLCache = nil;
            cfg.timeoutIntervalForRequest = o.connectMs / 1000.0;
            cfg.timeoutIntervalForResource = o.totalMs / 1000.0;
            SJFetch* f = [SJFetch new];
            f.body = [NSMutableData data]; f.host = [NSString stringWithUTF8String:o.host.c_str()];
            f.maxBytes = o.maxBytes; f.maxRedirects = o.maxRedirects; f.done = dispatch_semaphore_create(0);
            NSURLSession* ses = [NSURLSession sessionWithConfiguration:cfg delegate:f delegateQueue:nil];
            NSMutableURLRequest* rq = [NSMutableURLRequest requestWithURL:u];
            [rq setValue:[NSString stringWithUTF8String:o.userAgent.c_str()] forHTTPHeaderField:@"User-Agent"];
            [rq setValue:@"application/json" forHTTPHeaderField:@"Accept"];
            [[ses dataTaskWithRequest:rq] resume];
            const long waited = dispatch_semaphore_wait(f.done, dispatch_time(DISPATCH_TIME_NOW, int64_t(o.totalMs + 2000) * NSEC_PER_MSEC));
            [ses invalidateAndCancel];
            if (waited != 0) { res.err = ErrCode::NetTimeout; return res; }
            if (f.hostBad) res.err = ErrCode::ReplyHostNotAllowed;
            else if (f.tooLarge) res.err = ErrCode::ReplyTooLarge;
            else if (f.tls) res.err = ErrCode::NetTls;
            else if (f.timedOut) res.err = ErrCode::NetTimeout;
            else if (f.failed) res.err = ErrCode::NetUnreachable;
            else { res.status = f.status; res.body.assign(static_cast<const char*>(f.body.bytes), f.body.length); }
        }
        return res;
    }
};

} // namespace

std::unique_ptr<HttpClient> makeHttpClient() { return std::unique_ptr<HttpClient>(new MacHttpClient()); }

} // namespace sj
