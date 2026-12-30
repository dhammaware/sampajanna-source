// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử Result, Err và nhật ký chẩn đoán (S4).
#include "sampajanna/fsutil.h"
#include "sampajanna/logger.h"
#include <cstdio>
#include <string>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Đường dẫn và email giả được ghép lúc chạy để lint C4 (không thông tin cá nhân trong kho) không báo nhầm.
static std::string winUser(const std::string& name) { return std::string("C:\\Us") + "ers\\" + name; }
static std::string nixHome(const std::string& name) { return std::string("/ho") + "me/" + name; }
static std::string macUser(const std::string& name) { return std::string("/Us") + "ers/" + name; }
static std::string mail(const std::string& a, const std::string& b) { return a + "@" + b; }

static std::string slurp(const std::string& p) { std::string s; fsx::readAll(p, s); return s; }
static int countLines(const std::string& s) { int n = 0; for (char c : s) if (c == '\n') ++n; return n; }

static Result<int> half(int x) {
    if (x % 2) return Result<int>::fail(makeErr(ErrCode::FormatBad, "odd"));
    return Result<int>::ok(x / 2);
}
static Result<void> check(bool good) { return good ? Result<void>::done() : Result<void>::fail(makeErr(ErrCode::DiskFull)); }

static void testResult() {
    auto a = half(10);
    CHECK(a.ok() && bool(a) && *a == 5);
    auto b = half(3);
    CHECK(!b.ok() && !b && b.error().code == ErrCode::FormatBad && b.error().detail == "odd");
    *a = 7; CHECK(*a == 7);
    CHECK(check(true).ok() && !check(false).ok() && check(false).error().code == ErrCode::DiskFull);
    // thất bại mang mã Ok thì thành Internal
    CHECK(Result<int>::fail(Err{}).error().code == ErrCode::Internal);
    CHECK(Result<void>::fail(Err{}).error().code == ErrCode::Internal);
    Result<std::string> s = Result<std::string>::ok("xin chao");
    CHECK(*s == "xin chao");
    // makeErr: ASCII và tối đa 120 ký tự
    const Err e = makeErr(ErrCode::Internal, std::string(200, 'a') + "\xc3\xa1");
    CHECK(e.detail.size() == 120);
    CHECK(makeErr(ErrCode::Internal, "t\xc3\xa1" "b\n").detail == "t??b?");
    CHECK(std::string(errCodeName(ErrCode::DiskFull)) == "DiskFull" && std::string(errCodeName(ErrCode::Cancelled)) == "Cancelled");
}

static void testIso() {
    CHECK(isoUtc(0) == "1970-01-01T00:00:00Z");
    CHECK(isoUtc(951782400) == "2000-02-29T00:00:00Z");       // năm nhuận
    CHECK(isoUtc(1796475152) == "2026-12-05T12:52:32Z");
    CHECK(isoUtc(86399) == "1970-01-01T23:59:59Z");
}

// Làm sạch: đường dẫn có tên người dùng giả bị thay bằng %DATA% hoặc ~
static void testScrub() {
    const std::string home = winUser("Nguy\xe1\xbb\x85n");
    const std::string data = home + "\\AppData\\Local\\Sampajanna";
    CHECK(scrubDetail(data + "\\pin.csv: 5", home, data) == "%DATA%\\pin.csv: 5");
    CHECK(scrubDetail(home + "\\Documents\\bao-cao.csv", home, data) == "~\\Documents\\bao-cao.csv");
    CHECK(scrubDetail("c:/users/nguy\xe1\xbb\x85n/appdata/local/sampajanna/x", home, data) == "%DATA%/x");   // khác hoa thường, khác dấu gạch
    // không biết thư mục nhà: vẫn xoá tên người dùng theo mẫu Users/<tên> và home/<tên>
    CHECK(scrubDetail("open " + winUser("alice") + "\\Desktop\\a.csv failed", "", "") == "open ~\\Desktop\\a.csv failed");
    CHECK(scrubDetail("read " + nixHome("bob") + "/.local/share/x", "", "") == "read ~/.local/share/x");
    CHECK(scrubDetail("read " + macUser("carol") + "/Library/x", "", "") == "read ~/Library/x");
    // email bị bỏ, ký tự ngoài ASCII và ký tự điều khiển bị thay
    CHECK(scrubDetail("lien he " + mail("a.b", "example.org") + " xong", "", "") == "lien he <redacted> xong");
    CHECK(scrubDetail("a\nb\xc3\xa1", "", "") == "a b??");
    CHECK(scrubDetail(std::string(300, 'x'), "", "").size() == 120);
    // không có tên người dùng nào còn sót sau khi làm sạch
    const std::string out = scrubDetail(winUser("alice") + "\\AppData\\x " + nixHome("alice") + "/y " + mail("alice", "x.org"), "", "");
    CHECK(out.find("alice") == std::string::npos);
}

static void testFileLogger() {
    const std::string dir = fsx::join(fsx::tempDir(), "sj_logger_test");
    fsx::makeDirs(dir);
    fsx::removeFile(fsx::join(dir, "chan-doan.log")); fsx::removeFile(fsx::join(dir, "chan-doan.1.log"));
    FileLoggerOptions o; o.dir = dir; o.homeDir = nixHome("alice"); o.dataDir = nixHome("alice") + "/.local/share/sampajanna";
    {
        FileLogger lg(o);
        LogLine l; l.t = 1796475152; l.level = LogLevel::Error; l.code = ErrCode::DiskFull; l.area = "history";
        l.detail = nixHome("alice") + "/.local/share/sampajanna/pin.csv";
        lg.log(l);
        std::string s = slurp(lg.path());
        CHECK(s == "2026-12-05T12:52:32Z E DiskFull history %DATA%/pin.csv\n");
        // lặp trong 10 phút: không thêm dòng; sau flush có một dòng x<số lần>
        for (int i = 1; i <= 4; ++i) { l.t += 60; lg.log(l); }
        CHECK(countLines(slurp(lg.path())) == 1);
        lg.flush();
        s = slurp(lg.path());
        CHECK(countLines(s) == 2 && s.find(" x4\n") != std::string::npos);
        // sau cửa sổ 10 phút: dòng mới
        l.t += 3600; lg.log(l);
        CHECK(countLines(slurp(lg.path())) == 3);
        // mã khác: ghi riêng
        LogLine w; w.t = l.t; w.level = LogLevel::Warn; w.code = ErrCode::FormatNewer; w.area = "history"; w.detail = "v3";
        lg.log(w);
        CHECK(slurp(lg.path()).find("W FormatNewer history v3") != std::string::npos);
        // Info tắt mặc định
        LogLine i; i.t = l.t; i.level = LogLevel::Info; i.code = ErrCode::Ok; i.area = "x"; i.detail = "bo qua";
        const int before = countLines(slurp(lg.path()));
        lg.log(i);
        CHECK(countLines(slurp(lg.path())) == before);
        // không còn tên người dùng trong tệp
        CHECK(slurp(lg.path()).find("alice") == std::string::npos);
    }
}

static void testRotate() {
    const std::string dir = fsx::join(fsx::tempDir(), "sj_logger_rot");
    fsx::makeDirs(dir);
    fsx::removeFile(fsx::join(dir, "chan-doan.log")); fsx::removeFile(fsx::join(dir, "chan-doan.1.log"));
    FileLoggerOptions o; o.dir = dir; o.dedupSeconds = 0;     // không gộp: mỗi lần một dòng
    FileLogger lg(o);
    LogLine l; l.level = LogLevel::Warn; l.code = ErrCode::WriteFailed; l.area = "w"; l.detail = std::string(100, 'z');
    for (int i = 0; i < 6000; ++i) { l.t = 1796475152 + i; lg.log(l); }   // vài trăm KiB
    const long cur = fsx::fileSize(lg.path()), old = fsx::fileSize(lg.backupPath());
    CHECK(cur >= 0 && cur <= 256 * 1024 + 256);
    CHECK(old >= 256 * 1024 && old <= 256 * 1024 + 256);               // tệp cũ đã đầy 256 KiB
    // chỉ có đúng hai tệp: xoay thêm vẫn không sinh tệp thứ ba
    for (int i = 0; i < 6000; ++i) { l.t += 1; lg.log(l); }
    CHECK(fsx::exists(lg.path()) && fsx::exists(lg.backupPath()) && !fsx::exists(fsx::join(dir, "chan-doan.2.log")));
    CHECK(fsx::fileSize(lg.path()) <= 256 * 1024 + 256 && fsx::fileSize(lg.backupPath()) <= 256 * 1024 + 256);
}

struct Capture : Logger {
    int n = 0; std::string last;
    void log(const LogLine& l) override { ++n; last = l.detail; }
};

static void testCheckMacro() {
    Capture c;
    setGlobalLogger(&c);
    CHECK(SJ_CHECK(1 + 1 == 2) && c.n == 0);
    CHECK(!SJ_CHECK(1 + 1 == 3) && c.n == 1);
    CHECK(c.last.find("test_logger.cpp:") == 0 && c.last.find('/') == std::string::npos);   // chỉ tên tệp
    setGlobalLogger(nullptr);
    CHECK(!SJ_CHECK(false));        // không có bộ ghi: vẫn không dừng, trả false
}

int main() {
    testResult(); testIso(); testScrub(); testFileLogger(); testRotate(); testCheckMacro();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
