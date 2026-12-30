// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử ghi tệp an toàn (S2): F-1, F-2, F-3 và P-1 (kill giữa chừng, 2000 lần).
// Dựng cùng SJ_TESTING nên có móc thử lỗi. Tiến trình con chạy lại chính tệp này với "--writer <tệp>".
#include "sampajanna/fsutil.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Nội dung kiểm được: tiêu đề "SJ1 <n> <độ dài>", thân xác định theo n, dòng kết "END".
static std::string makeContent(long n) {
    const size_t len = 3000 + size_t(n % 977);
    std::string body(len, 'a');
    for (size_t i = 0; i < len; ++i) body[i] = char('a' + (n + long(i)) % 26);
    return "SJ1 " + std::to_string(n) + " " + std::to_string(len) + "\n" + body + "\nEND\n";
}
static bool validContent(const std::string& s) {
    long n = 0; size_t len = 0;
    if (std::sscanf(s.c_str(), "SJ1 %ld %zu\n", &n, &len) != 2) return false;
    return s == makeContent(n);
}

static std::string readOrEmpty(const std::string& p) { std::string s; fsx::readAll(p, s); return s; }

// ---- F-1 -------------------------------------------------------------------------------------
static void testF1(const std::string& dir) {
    const std::string f = fsx::join(dir, "f1.txt");
    CHECK(fsx::writeAtomic(f, "một\n"));
    CHECK(readOrEmpty(f) == "một\n");
    CHECK(fsx::writeAtomic(f, makeContent(7)));
    CHECK(validContent(readOrEmpty(f)));
    CHECK(!fsx::exists(f + ".tmp"));
    CHECK(fsx::writeAtomic(f, ""));              // tệp rỗng hợp lệ
    CHECK(readOrEmpty(f).empty() && fsx::exists(f));
}

// ---- F-2 -------------------------------------------------------------------------------------
static const char* g_crashAt = nullptr;
static bool crashHook(const char* point) { return g_crashAt && std::strcmp(point, g_crashAt) == 0; }

static void testF2(const std::string& dir) {
    fsx::setFaultHook(crashHook);
    const char* points[] = {"after_create", "after_write", "after_flush", "before_rename", "after_rename"};
    for (const char* pt : points) {
        const std::string f = fsx::join(dir, std::string("f2_") + pt + ".txt");
        const std::string oldC = makeContent(1), newC = makeContent(2);
        CHECK(fsx::writeAtomic(f, oldC));                 // bản cũ
        g_crashAt = pt;
        CHECK(!fsx::writeAtomic(f, newC));                // giả vờ mất điện tại điểm này
        g_crashAt = nullptr;
        const std::string now = readOrEmpty(f);
        CHECK(now == oldC || now == newC);                // không bao giờ nửa vời
        const bool renamed = std::strcmp(pt, "after_rename") == 0;
        CHECK(now == (renamed ? newC : oldC));
        // lần khởi động sau: dọn .tmp mồ côi
        fsx::cleanStaleTmp(dir, 0);
        CHECK(!fsx::exists(f + ".tmp"));
        CHECK(validContent(readOrEmpty(f)));
    }
    // tệp đích chưa từng có: mất điện trước khi đổi tên thì vẫn không có tệp đích cụt
    const std::string g = fsx::join(dir, "f2_new.txt");
    g_crashAt = "before_rename";
    CHECK(!fsx::writeAtomic(g, makeContent(3)));
    g_crashAt = nullptr;
    CHECK(!fsx::exists(g));
    fsx::cleanStaleTmp(dir, 0);
    CHECK(!fsx::exists(g + ".tmp"));
    // cleanStaleTmp chỉ xoá tệp đủ cũ và chỉ xoá .tmp
    const std::string keep = fsx::join(dir, "giu.txt"), young = fsx::join(dir, "tre.tmp");
    CHECK(fsx::writeAtomic(keep, "x"));
    CHECK(fsx::writeAtomic(young, "y"));
    CHECK(fsx::cleanStaleTmp(dir, 3600) == 0 && fsx::exists(young));
    CHECK(fsx::cleanStaleTmp(dir, 0) >= 1 && !fsx::exists(young) && fsx::exists(keep));
    fsx::setFaultHook(nullptr);
}

// ---- F-3 -------------------------------------------------------------------------------------
static void testF3(const std::string& dir) {
    const std::string f = fsx::join(dir, "f3.csv");
    fsx::removeFile(f); fsx::removeFile(fsx::join(dir, "f3_moi.csv"));   // lần chạy trước có thể còn sót
    CHECK(fsx::appendLine(f, "dong1"));
    CHECK(fsx::appendLine(f, "dong2\n"));                 // không thêm hai '\n'
    CHECK(fsx::appendLine(f, "dong3", true));             // durable
    CHECK(readOrEmpty(f) == "dong1\ndong2\ndong3\n");
    // cắt dở một dòng (ghi nửa dòng, không '\n')
    fsx::setFaultHook([](const char* pt) { return std::strcmp(pt, "append_half") == 0; });
    CHECK(!fsx::appendLine(f, "dong4-day-du"));
    fsx::setFaultHook(nullptr);
    const std::string cut = readOrEmpty(f);
    CHECK(cut.size() > std::string("dong1\ndong2\ndong3\n").size() && cut.back() != '\n');
    // dòng kế tiếp phải xuống dòng trước, không dính vào dòng cụt
    CHECK(fsx::appendLine(f, "dong5"));
    const std::string after = readOrEmpty(f);
    CHECK(after.size() >= 6 && after.compare(after.size() - 6, 6, "dong5\n") == 0);
    CHECK(after.find(cut + "\n") == 0);
    CHECK(after.find("dong4-day-du") == std::string::npos);
    // tệp chưa có thì tạo
    const std::string g = fsx::join(dir, "f3_moi.csv");
    CHECK(fsx::appendLine(g, "x") && readOrEmpty(g) == "x\n");
}

// ---- P-1: tiến trình con ghi liên tục, bị giết ở thời điểm ngẫu nhiên ----------------------------
static int writerMain(const std::string& f) {
    for (long n = 1;; ++n) {
        if (!fsx::writeAtomic(f, makeContent(n))) return 2;
    }
}

#if defined(_WIN32)
static bool runKillRound(const std::string& self, const std::string& f, int delayMs) {
    std::wstring cmd = L"\"" + std::wstring(self.begin(), self.end()) + L"\" --writer \"" + std::wstring(f.begin(), f.end()) + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
    TerminateProcess(pi.hProcess, 1);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return true;
}
static std::string selfPath() {
    wchar_t b[MAX_PATH + 1]; const DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH);
    std::wstring w(b, n);
    const int m = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(m), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], m, nullptr, nullptr);
    return s;
}
#else
static bool runKillRound(const std::string&, const std::string& f, int delayMs) {
    const pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) _exit(writerMain(f));
    std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
    kill(pid, SIGKILL);
    int st = 0; waitpid(pid, &st, 0);
    return true;
}
static std::string selfPath() { return {}; }
#endif

static void testP1(const std::string& dir) {
    int rounds = 2000;
    if (const char* r = std::getenv("SJ_P1_ROUNDS")) rounds = std::atoi(r);
    const std::string f = fsx::join(dir, "p1.dat");
    const std::string self = selfPath();
    unsigned seed = 12345;
    int bad = 0, empty = 0;
    for (int i = 0; i < rounds; ++i) {
        seed = seed * 1103515245u + 12345u;
        const int delay = int((seed >> 16) % 25);   // 0 đến 24 ms
        if (!runKillRound(self, f, delay)) { std::printf("không chạy được tiến trình con\n"); ++fails; return; }
        if (!fsx::exists(f)) { ++empty; continue; }  // bị giết trước lần ghi đầu tiên
        if (!validContent(readOrEmpty(f))) ++bad;
        fsx::cleanStaleTmp(dir, 0);
    }
    std::printf("P-1: %d vòng, %d tệp hỏng, %d lần chưa kịp ghi\n", rounds, bad, empty);
    CHECK(bad == 0);
}

int main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--writer") == 0) return writerMain(argv[2]);
    const std::string dir = fsx::join(fsx::tempDir(), "sj_fsx_test");
    fsx::makeDirs(dir);
    testF1(dir);
    testF2(dir);
    testF3(dir);
    testP1(dir);
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
