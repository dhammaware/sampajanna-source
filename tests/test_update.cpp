// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử kiểm bản mới (S11): U-1..U-4.
#include "sampajanna/minijson.h"
#include "sampajanna/update.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

struct FakeClock : Clock {
    int64_t now = 1796468400;
    int64_t nowUnix() const override { return now; }
    int64_t steadyMs() const override { return now * 1000; }
};

struct FakeHttp : HttpClient {
    HttpResult next;
    int calls = 0;
    std::string lastUa, lastUrl;
    HttpResult get(const std::string& url, const HttpOptions& o) override { ++calls; lastUa = o.userAgent; lastUrl = url; return next; }
};

static const char* kSha = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static std::string entry(const std::string& ver, const std::string& url, const std::string& sha, const std::string& notes = "") {
    std::string e = "{\"version\":\"" + ver + "\",\"url\":\"" + url + "\",\"sha256\":\"" + sha + "\"";
    if (!notes.empty()) e += ",\"notes\":\"" + notes + "\"";
    return e + "}";
}
static const std::string kGoodUrl = "https://dhammaware.org/download/sampajanna/0.2.0/Sampajanna-0.2.0.msi";

static UpdateState run(const std::string& body, int status = 200, ErrCode err = ErrCode::Ok, bool manual = false, const char* cur = "0.1.0") {
    FakeClock clk; FakeHttp http;
    http.next.status = status; http.next.body = body; http.next.err = err;
    UpdateChecker uc(http, clk, cur, "sampajanna-win-x64");
    return uc.check(manual, UpdateState());
}

// U-1: UpdateChecker với FakeHttp
static void testChecker() {
    // (a) bản mới
    UpdateState s = run("{\"sampajanna-win-x64\":" + entry("0.2.0", kGoodUrl, kSha, "Ban moi") + "}");
    CHECK(s.outcome == UpdateOutcome::Available && s.latestVersion == "0.2.0" && s.url == kGoodUrl && s.sha256 == kSha && s.notes == "Ban moi");
    CHECK(s.consecutiveFailures == 0 && s.lastOk != 0 && UpdateChecker::shouldShow(s));
    // (b) bằng hoặc cũ
    CHECK(run("{\"sampajanna-win-x64\":" + entry("0.1.0", kGoodUrl, kSha) + "}").outcome == UpdateOutcome::UpToDate);
    CHECK(run("{\"sampajanna-win-x64\":" + entry("0.0.9", kGoodUrl, kSha) + "}").outcome == UpdateOutcome::UpToDate);
    // (c) JSON hỏng
    CHECK(run("{\"sampajanna\":").outcome == UpdateOutcome::FormatBad);
    CHECK(run("[]").outcome == UpdateOutcome::FormatBad);
    // (d) version lạ
    CHECK(run("{\"sampajanna\":" + entry("1.2.x", kGoodUrl, kSha) + "}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("{\"sampajanna\":" + entry("abc", kGoodUrl, kSha) + "}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("{\"sampajanna\":" + entry("1", kGoodUrl, kSha) + "}").outcome == UpdateOutcome::FormatBad);
    // (e) url ngoài dhammaware.org hoặc http
    CHECK(run("{\"sampajanna\":" + entry("0.2.0", "https://evil.example/x.msi", kSha) + "}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("{\"sampajanna\":" + entry("0.2.0", "http://dhammaware.org/x.msi", kSha) + "}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("{\"sampajanna\":" + entry("0.2.0", "https://dhammaware.org.evil.example/x", kSha) + "}").outcome == UpdateOutcome::FormatBad);
    // (f) sha256 63 hoặc 65 ký tự
    CHECK(run("{\"sampajanna\":" + entry("0.2.0", kGoodUrl, std::string(kSha).substr(1)) + "}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("{\"sampajanna\":" + entry("0.2.0", kGoodUrl, std::string(kSha) + "a") + "}").outcome == UpdateOutcome::FormatBad);
    // (g) thân > 64 KiB
    CHECK(run(std::string(70000, ' ') + "{}").outcome == UpdateOutcome::FormatBad);
    CHECK(run("", 200, ErrCode::ReplyTooLarge).outcome == UpdateOutcome::FormatBad);
    // (h) 500
    CHECK(run("{}", 500).outcome == UpdateOutcome::Unreachable);
    // (i) quá giờ
    CHECK(run("", 0, ErrCode::NetTimeout).outcome == UpdateOutcome::Unreachable);
    // (j) chuyển hướng ra ngoài
    CHECK(run("", 0, ErrCode::ReplyHostNotAllowed).outcome == UpdateOutcome::FormatBad);
    // (k) khoá nền tảng không có -> rơi về sampajanna
    s = run("{\"sampajanna\":" + entry("0.3.0", kGoodUrl, kSha) + "}");
    CHECK(s.outcome == UpdateOutcome::Available && s.latestVersion == "0.3.0");
    // (l) chỉ có khoá dhammakey -> UpToDate, không báo
    s = run("{\"dhammakey\":" + entry("9.9.9", kGoodUrl, kSha) + ",\"version\":\"9.9.9\"}");
    CHECK(s.outcome == UpdateOutcome::UpToDate && !UpdateChecker::shouldShow(s));
    // Ca lỗi: không bao giờ báo bản mới
    s = run("{\"sampajanna\":" + entry("0.2.0", "https://x.example/", kSha) + "}");
    CHECK(!UpdateChecker::shouldShow(s) && s.consecutiveFailures == 1);
    // notes: bỏ ký tự điều khiển, cắt kUpdateNotesMax byte
    s = run("{\"sampajanna\":" + entry("0.2.0", kGoodUrl, kSha, "a\\nb\\tc" + std::string(700, 'x')) + "}");
    CHECK(s.outcome == UpdateOutcome::Available && s.notes.size() == kUpdateNotesMax && s.notes.compare(0, 4, "a|bc") == 0);
    // sha chữ hoa -> chữ thường
    s = run("{\"sampajanna\":" + entry("0.2.0", kGoodUrl, "ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789") + "}");
    CHECK(s.sha256 == "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789");
    // Nhãn thiết bị: chỉ phiên bản và lý do, không hệ điều hành
    FakeClock clk; FakeHttp http; http.next.status = 200; http.next.body = "{}";
    UpdateChecker uc(http, clk, "0.1.0", "sampajanna-win-x64");
    uc.check(false, UpdateState()); CHECK(http.lastUa == "Sampajanna/0.1.0 (tuan)");
    uc.check(true, UpdateState());  CHECK(http.lastUa == "Sampajanna/0.1.0 (tay)");
    CHECK(http.lastUrl == "https://dhammaware.org/update/latest.json");
    // dismissedVersion được giữ
    UpdateState before; before.dismissedVersion = "0.2.0";
    http.next.body = "{\"sampajanna\":" + entry("0.2.0", kGoodUrl, kSha) + "}";
    s = uc.check(false, before);
    CHECK(s.dismissedVersion == "0.2.0" && !UpdateChecker::shouldShow(s));
    http.next.body = "{\"sampajanna\":" + entry("0.2.1", kGoodUrl, kSha) + "}";
    CHECK(UpdateChecker::shouldShow(uc.check(false, before)));       // bản mới hơn: nhắc lại
    CHECK(!kUpdateCheckEnabled);                                      // cổng phát hành tắt
}

// U-2: lịch
static void testSchedule() {
    const int64_t t = 1796468400;
    CHECK(UpdateChecker::firstCheckAt(t) == t + 24 * 3600);
    UpdateState s;
    CHECK(!UpdateChecker::dueAt(s, t));                               // chưa đặt lịch: chưa đến hạn
    s.nextAt = t + 100;
    CHECK(!UpdateChecker::dueAt(s, t + 99) && UpdateChecker::dueAt(s, t + 100));
    CHECK(UpdateChecker::nextAfter(0, true, t) == t + 7 * 86400);
    CHECK(UpdateChecker::nextAfter(1, false, t) == t + 3600);
    CHECK(UpdateChecker::nextAfter(2, false, t) == t + 6 * 3600);
    CHECK(UpdateChecker::nextAfter(3, false, t) == t + 24 * 3600);
    CHECK(UpdateChecker::nextAfter(4, false, t) == t + 7 * 86400);
    CHECK(UpdateChecker::nextAfter(40, false, t) == t + 7 * 86400);
    // lỗi liên tiếp lùi dần theo đúng bảng
    FakeClock clk; FakeHttp http; http.next.status = 500;
    UpdateChecker uc(http, clk, "0.1.0", "sampajanna-win-x64");
    UpdateState st;
    const int64_t want[] = {3600, 6 * 3600, 24 * 3600, 7 * 86400};
    for (int i = 0; i < 4; ++i) { st = uc.check(false, st); CHECK(st.nextAt == clk.now + want[i] && st.consecutiveFailures == i + 1); }
    http.next.status = 200; http.next.body = "{}";
    st = uc.check(true, st);                                           // thành công: về nhịp 7 ngày, xoá đếm lỗi
    CHECK(st.consecutiveFailures == 0 && st.nextAt == clk.now + 7 * 86400 && st.outcome == UpdateOutcome::UpToDate);
}

// U-3: minijson
static void testMiniJson() {
    JsonValue v;
    CHECK(parseJson("{\"a\":1,\"b\":[true,null,\"x\"],\"c\":{\"d\":-1.5e2}}", v) && v.find("a") && v.find("a")->num == 1 && v.find("c")->find("d")->num == -150);
    CHECK(parseJson("  {\"s\":\"\\u00e1\\n\\ud83d\\ude00\"}  ", v) && v.find("s")->str == "\xC3\xA1\n\xF0\x9F\x98\x80");
    CHECK(!parseJson("{\"a\":", v) && !parseJson("{\"a\":1,}", v) && !parseJson("{\"a\" 1}", v) && !parseJson("", v));
    CHECK(!parseJson("{} x", v) && !parseJson("{\"a\":01}", v) && !parseJson("{\"a\":'x'}", v));
    // độ sâu: 8 được, 9 không
    std::string d8, d9;
    for (int i = 0; i < 8; ++i) { d8 += "["; }
    for (int i = 0; i < 8; ++i) { d8 += "]"; }
    for (int i = 0; i < 9; ++i) { d9 += "["; }
    for (int i = 0; i < 9; ++i) { d9 += "]"; }
    CHECK(parseJson(d8, v) && !parseJson(d9, v));
    // số khoá: 64 được, 65 không
    std::string k64 = "{", k65 = "{";
    for (int i = 0; i < 65; ++i) { std::string e = "\"k" + std::to_string(i) + "\":1"; if (i < 64) k64 += (i ? "," : "") + e; k65 += (i ? "," : "") + e; }
    CHECK(parseJson(k64 + "}", v) && !parseJson(k65 + "}", v));
    // chuỗi: 4096 được, 4097 không
    CHECK(parseJson("{\"s\":\"" + std::string(4096, 'a') + "\"}", v) && !parseJson("{\"s\":\"" + std::string(4097, 'a') + "\"}", v));
    // \u0000 và UTF-8 hỏng, nửa thay thế lẻ
    CHECK(!parseJson("{\"s\":\"\\u0000\"}", v));
    CHECK(!parseJson("{\"s\":\"\xC3\"}", v) && !parseJson("{\"s\":\"\xC0\xAF\"}", v) && !parseJson("{\"s\":\"\xED\xA0\x80\"}", v));
    CHECK(!parseJson("{\"s\":\"\\ud83d\"}", v) && !parseJson("{\"s\":\"\\ude00\"}", v));
    CHECK(!parseJson(std::string("{\"s\":\"a\nb\"}"), v));          // ký tự điều khiển thô trong chuỗi
    // thử mờ nhẹ: 10 000 đầu vào ngẫu nhiên (xác định) không sập
    unsigned seed = 12345;
    const std::string alpha = "{}[]\",:\\ut0123456789.eE-+ nflsa\xC3\xA1";
    for (int n = 0; n < 10000; ++n) {
        std::string in;
        seed = seed * 1103515245u + 12345u; const size_t len = (seed >> 16) % 60;
        for (size_t k = 0; k < len; ++k) { seed = seed * 1103515245u + 12345u; in += alpha[(seed >> 16) % alpha.size()]; }
        JsonValue o; parseJson(in, o);
    }
    CHECK(true);
}

// U-4: so phiên bản
static bool lt(const char* a, const char* b) { int x[4], y[4]; return parseVersion(a, x) && parseVersion(b, y) && compareVersion(x, y) < 0; }
static bool eq(const char* a, const char* b) { int x[4], y[4]; return parseVersion(a, x) && parseVersion(b, y) && compareVersion(x, y) == 0; }
static void testVersion() {
    CHECK(lt("0.9.0", "0.10.0") && !lt("0.10.0", "0.9.0"));
    CHECK(eq("1.2.3", "1.2.3.0") && lt("1.2.3", "1.2.3.1") && lt("1.2", "1.2.1"));       // ba phần so với bốn phần
    CHECK(lt("1.2.3.4", "1.2.3.5") && lt("1.2.3.99", "1.2.4"));
    int o[4];
    CHECK(!parseVersion("", o) && !parseVersion("1", o) && !parseVersion("1.", o) && !parseVersion(".1", o) && !parseVersion("1..2", o));
    CHECK(!parseVersion("1.2.3.4.5", o) && !parseVersion("1.a", o) && !parseVersion("v1.2", o) && !parseVersion("1.2 ", o) && !parseVersion("1234567890.1", o));
    CHECK(parseVersion("1.2", o) && o[0] == 1 && o[1] == 2 && o[2] == 0);
}

// Nội dung cập nhật hai thứ tiếng và lịch sử kiểm
static void testNotesAndHistory() {
    UpdateState s = run("{\"sampajanna\":{\"version\":\"0.2.0\",\"url\":\"" + kGoodUrl + "\",\"sha256\":\"" + std::string(kSha) + "\",\"notes\":\"Sua: a|Them: b\",\"notes_en\":\"Fix: a|Add: b\"}}");
    CHECK(s.notes == "Sua: a|Them: b" && s.notesEn == "Fix: a|Add: b");
    CHECK(s.history.find(",2,0.2.0") != std::string::npos);            // mã 2 = Available
    UpdateState u = run("{\"sampajanna\":" + entry("0.1.0", kGoodUrl, kSha) + "}");
    CHECK(u.notesEn.empty() && u.history.find(",1,") != std::string::npos);   // UpToDate
    // lịch sử: mới nhất cuối, giữ kUpdateHistoryMax dòng, lọc phiên bản lạ
    std::string h;
    for (int i = 0; i < kUpdateHistoryMax + 5; ++i) h = UpdateChecker::appendHistory(h, 1000 + i, UpdateOutcome::UpToDate, "0.1.0");
    int n = 1; for (char c : h) if (c == ';') ++n;
    CHECK(n == kUpdateHistoryMax && h.compare(0, 5, "1005,") == 0);
    CHECK(UpdateChecker::appendHistory("", 7, UpdateOutcome::Available, "1.2;<x>").find("7,2,1.2") == 0);
}

int main() {
    testNotesAndHistory();
    testChecker(); testSchedule(); testMiniJson(); testVersion();
    std::printf("%d/%d dat\n", total - fails, total);
    return fails ? 1 : 0;
}
