// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử luồng (S7): S-1 nhịp và không đọc chồng, S-2 đọc treo, S-3 thoát, S-4 MailBox, S-5 Writer.
#include "sampajanna/fsutil.h"
#include "sampajanna/state.h"
#include "sampajanna/sampler.h"
#include "sampajanna/update.h"
#include <atomic>
#include <cstdio>
#include <thread>

using namespace sj;
using std::chrono::milliseconds;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Đồng hồ giả chỉnh tay; dùng cho Writer (giới hạn tốc độ).
class FakeClock : public Clock {
public:
    int64_t nowUnix() const override { return 1796465000 + ms_.load() / 1000; }
    int64_t steadyMs() const override { return ms_.load(); }
    void advance(int64_t ms) { ms_ += ms; }
private:
    std::atomic<int64_t> ms_{1000};
};

struct FakeReader : Reader {
    std::atomic<int>* reads; std::atomic<int>* inRead; std::atomic<int>* overlap;
    std::atomic<bool>* block; bool throws = false; double hot = 0;
    std::atomic<int>* loadOnly = nullptr; std::atomic<int>* withProcs = nullptr;   // đếm theo phạm vi được đòi
    Snapshot read() override {
        if (++*inRead > 1) ++*overlap;
        ++*reads;
        if (loadOnly && scope_ == Scope::Load) ++*loadOnly;
        if (withProcs && has(scope_, Scope::Procs)) ++*withProcs;
        while (block && block->load()) std::this_thread::sleep_for(milliseconds(5));
        --*inRead;
        if (throws) throw 1;
        Snapshot s; s.unixTime = 100 + *reads;
        if (hot > 0) s.thermal.cpuC = Reading<double>::measured(hot, Source::CpuSensor);
        return s;
    }
    StaticInfo readStatic() override {
        StaticInfo i; i.machineModel = "SECRET-MODEL"; i.osName = "TestOS"; i.arch = "x64";
        i.cpuName = Reading<std::string>::measured("TEST-CPU", Source::SysInfo);
        return i;
    }
};

static std::string tmpdir() {
    const std::string d = fsx::join(fsx::tempDir(), "sj_thread_test");
    fsx::makeDirs(d);
    return d;
}

static void sleepMs(int ms) { std::this_thread::sleep_for(milliseconds(ms)); }

// S-4
static void testMailBox() {
    MailBox b;
    for (int i = 0; i < 200; ++i) { Command c; c.kind = Command::MarkAlertsSeen; b.post(c); }
    CHECK(b.size() == MailBox::kMax);                        // đầy 64: không chặn, bỏ lệnh cũ
    Command s; s.kind = Command::Shutdown; b.post(s);
    auto d = b.drain();
    CHECK(d.size() == MailBox::kMax + 1 && d.back().kind == Command::Shutdown);   // Shutdown luôn nhận
    Command c1; c1.kind = Command::SetConfig; c1.config.theme = "dark"; b.post(c1);
    Command c2 = c1; c2.config.theme = "light"; b.post(c2);
    Command r; r.kind = Command::RefreshNow; b.post(r); b.post(r); b.post(r);
    d = b.drain();
    CHECK(d.size() == 2 && d[0].config.theme == "light" && d[1].kind == Command::RefreshNow);   // hợp nhất
    CHECK(!b.waitFor(milliseconds(10)));
    b.post(r);
    CHECK(b.waitFor(milliseconds(10)));
}

// S-5
static void testWriter() {
    const std::string d = tmpdir();
    const std::string a = fsx::join(d, "w_a.txt"), may = fsx::join(d, "w_may.ini"), bad = fsx::join(fsx::join(a, "x"), "y.txt");
    fsx::removeFile(a); fsx::removeFile(may);
    FakeClock clk;
    {
        Writer w(clk);
        // hợp nhất: nhiều WriteAtomic cùng đường dẫn liên tiếp, bản cuối thắng
        for (int i = 0; i < 50; ++i) { Writer::Job j; j.path = a; j.data = "v" + std::to_string(i); w.submit(j); }
        CHECK(w.drain(milliseconds(2000)));
        std::string s; fsx::readAll(a, s);
        CHECK(s == "v49");
        CHECK(w.writes() < 50);
        // giới hạn 60 giây: lần đầu ghi ngay, các lần sau giữ bản mới nhất
        Writer::Job j; j.path = may; j.minIntervalSec = 60;
        j.data = "1"; w.submit(j);
        CHECK(w.drain(milliseconds(2000)));
        const int w0 = w.writes();
        j.data = "2"; w.submit(j); j.data = "3"; w.submit(j);
        sleepMs(100);
        CHECK(w.writes() == w0);                      // chưa tới hạn: chưa ghi
        fsx::readAll(may, s); CHECK(s == "1");
        // sự kiện then chốt: ghi ngay
        j.data = "4"; j.urgent = true; w.submit(j);
        CHECK(w.drain(milliseconds(2000)));
        fsx::readAll(may, s); CHECK(s == "4");
        // việc giữ: tới hạn thì ghi bản mới nhất
        j.urgent = false; j.data = "5"; w.submit(j); j.data = "6"; w.submit(j);
        clk.advance(61000);
        for (int i = 0; i < 100 && fsx::readAll(may, s) && s != "6"; ++i) sleepMs(20);
        fsx::readAll(may, s); CHECK(s == "6");
        // drain xả cả việc đang giữ
        j.data = "7"; w.submit(j);
        CHECK(w.drain(milliseconds(2000)));
        fsx::readAll(may, s); CHECK(s == "7");
        // nối dòng giữ thứ tự
        const std::string log = fsx::join(d, "w_log.txt"); fsx::removeFile(log);
        for (int i = 0; i < 5; ++i) { Writer::Job l; l.kind = Writer::Job::AppendLine; l.path = log; l.data = "d" + std::to_string(i); w.submit(l); }
        CHECK(w.drain(milliseconds(2000)));
        fsx::readAll(log, s); CHECK(s == "d0\nd1\nd2\nd3\nd4\n");
        // lỗi: DataHealth tăng, không ném, các tệp khác vẫn ghi
        fsx::writeAtomic(a, "la tep");
        for (int i = 0; i < 3; ++i) { Writer::Job b; b.path = bad; b.data = "x"; w.submit(b); w.drain(milliseconds(2000)); }
        CHECK(w.healthOf(bad).consecutiveFailures() == 3 && w.health().degraded());
        Writer::Job ok; ok.path = fsx::join(d, "w_ok.txt"); ok.data = "ok"; w.submit(ok);
        CHECK(w.drain(milliseconds(2000)));
        CHECK(w.healthOf(ok.path).consecutiveFailures() == 0);
    }
    // drain quá giờ: việc đang chạy chậm không thể giả lập dễ; kiểm drain trên hàng rỗng trả ngay
    FakeClock c2; Writer w2(c2);
    CHECK(w2.drain(milliseconds(10)));
}

static Sampler::Deps depsFor(FakeReader proto, const Clock* clk, int openMs, int bgMs) {
    Sampler::Deps d;
    d.makeReader = [proto] { auto r = std::unique_ptr<FakeReader>(new FakeReader(proto)); return std::unique_ptr<Reader>(std::move(r)); };
    d.clock = clk; d.openMsOverride = openMs; d.bgMsOverride = bgMs;
    return d;
}

// Cửa sổ thu gọn 1 giây: xen lần chỉ đọc tải, không đọc tiến trình dày, ẩn cửa sổ thì về đúng nhịp nền cũ.
static void testCompactRhythm() {
    static SystemClock clk;
    std::atomic<int> reads{0}, inRead{0}, overlap{0}, loadOnly{0}, withProcs{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr;
    proto.loadOnly = &loadOnly; proto.withProcs = &withProcs;
    Sampler s(depsFor(proto, &clk, 0, 0), nullptr);
    Config c; c.lightView = true; c.viewSec = 1;
    s.start(c);
    Command v; v.kind = Command::SetVisible; v.flag = true; s.post(v);
    sleepMs(3600);
    CHECK(s.currentIntervalMs() == 1000);
    CHECK(reads >= 4 && loadOnly >= 1);
    CHECK(withProcs <= 2);                        // lần đầu (lúc khởi động) và lần mở cửa sổ; 60 giây sau mới lại
    v.flag = false; s.post(v);
    sleepMs(200);
    CHECK(s.currentIntervalMs() == sampleTimes("medium").bgSec * 1000);
    CHECK(s.stop(milliseconds(2000)));
}

// Tốc độ mạng: cần hai lần đọc cùng một card; đổi card, bộ đếm lùi hay chưa nối thì không đoán.
static void testNetMeter() {
    NetMeter m;
    NetCounters c; c.ok = true; c.kind = NetKind::Wifi; c.id = "a"; c.rx = 1000; c.tx = 500;
    NetRate r = m.update(c, 1000); CHECK(r.ok && r.kind == NetKind::Wifi && !r.hasRate);
    c.rx += 4000; c.tx += 2000; r = m.update(c, 3000); CHECK(r.hasRate && r.down == 2000 && r.up == 1000);
    c.id = "b"; c.kind = NetKind::Lan; r = m.update(c, 4000); CHECK(r.kind == NetKind::Lan && !r.hasRate);
    c.rx = 0; r = m.update(c, 5000); CHECK(!r.hasRate);
    NetCounters off; off.ok = true; r = m.update(off, 6000); CHECK(r.ok && r.kind == NetKind::None && !r.hasRate);
    r = m.update(c, 7000); CHECK(!r.hasRate);
    CHECK(!m.update(NetCounters(), 8000).ok);
}

// Ô nhỏ bật, cửa sổ chính đã ẩn: đọc theo nhịp của ô, xen giữa chỉ đọc tải, không đọc tiến trình dày; tắt thì về nhịp nền.
static void testWidgetRhythm() {
    static SystemClock clk;
    std::atomic<int> reads{0}, inRead{0}, overlap{0}, loadOnly{0}, withProcs{0}, netReads{0}, partials{0}, rates{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr;
    proto.loadOnly = &loadOnly; proto.withProcs = &withProcs;
    Sampler::Deps d = depsFor(proto, &clk, 0, 0);
    d.readNet = [&netReads] { NetCounters n; n.ok = true; n.kind = NetKind::Lan; n.id = "e"; n.rx = uint64_t(++netReads) * 1000; return n; };
    Sampler s(d, [&](std::shared_ptr<const View> v) { if (v->partial) ++partials; if (v->net.hasRate) ++rates; });
    Config c; c.widgetSec = 1;
    s.start(c);
    Command v; v.kind = Command::SetVisible; v.flag = false; s.post(v);
    sleepMs(3600);
    CHECK(s.currentIntervalMs() == 1000);
    CHECK(reads >= 4 && loadOnly >= 2 && partials >= 2);
    CHECK(withProcs <= 2);
    CHECK(netReads >= 3 && rates >= 2);
    Command off; off.kind = Command::SetConfig; off.config = Config(); s.post(off);
    sleepMs(200);
    CHECK(s.currentIntervalMs() == sampleTimes("medium").bgSec * 1000);
    const int before = netReads;
    sleepMs(1300);
    CHECK(netReads - before <= 1);
    CHECK(s.stop(milliseconds(2000)));
}

// S-1 và I-7 (phần lõi): nhịp, SetVisible đổi nhịp, không đọc chồng, thứ tự seq
static void testSamplerRhythm() {
    static SystemClock clk;
    std::atomic<int> reads{0}, inRead{0}, overlap{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr;
    std::atomic<int> views{0}; std::atomic<uint32_t> lastSeq{0}; std::atomic<bool> ordered{true};
    Sampler s(depsFor(proto, &clk, 20, 400), [&](std::shared_ptr<const View> v) {
        if (v->seq != lastSeq.load() + 1) ordered = false;
        lastSeq = v->seq; ++views;
    });
    Config cfg;
    s.start(cfg);
    sleepMs(400);
    const int dense = reads.load();
    CHECK(dense >= 8 && dense <= 25);                  // ~ 400/20, có dung sai
    CHECK(s.latest() && s.latest()->seq == lastSeq.load());
    Command c; c.kind = Command::SetVisible; c.flag = false; s.post(c);
    sleepMs(100);
    const int before = reads.load();
    sleepMs(300);
    CHECK(reads.load() - before <= 2);                 // ẩn: thưa (400 ms một lần)
    c.flag = true; s.post(c);                           // mở lại: đọc ngay
    sleepMs(60);
    CHECK(reads.load() - before >= 2);
    Command r; r.kind = Command::RefreshNow; s.post(r);
    sleepMs(30);
    CHECK(s.currentIntervalMs() == 20);
    CHECK(overlap.load() == 0 && ordered.load() && views.load() == int(lastSeq.load()));
    CHECK(s.stop(milliseconds(1500)));
    const int after = reads.load();
    sleepMs(100);
    CHECK(reads.load() == after);                      // sau stop không đọc nữa
}

// S-2 và S-3: đọc treo
static void testSamplerStall() {
    static SystemClock clk;
    std::atomic<int> reads{0}, inRead{0}, overlap{0};
    std::atomic<bool> block{false};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = &block;
    std::atomic<int> views{0};
    Sampler s(depsFor(proto, &clk, 20, 400), [&](std::shared_ptr<const View>) { ++views; });
    s.start(Config());
    sleepMs(150);
    auto v0 = s.latest();
    CHECK(v0 && !viewStale(v0.get(), clk.steadyMs(), 20, 100));      // tươi
    block = true;                                                    // treo lần đọc kế
    sleepMs(300);
    const int vBefore = views.load();
    sleepMs(100);
    CHECK(views.load() == vBefore);                                  // không có View mới
    CHECK(viewStale(s.latest().get(), clk.steadyMs(), 20, 100));     // giao diện nhận ra số cũ
    CHECK(overlap.load() == 0);                                      // không đọc chồng
    block = false;                                                   // hồi phục
    sleepMs(150);
    CHECK(!viewStale(s.latest().get(), clk.steadyMs(), 20, 100));
    // S-3: treo rồi thoát: stop trả trong <= 2 giây (detach)
    block = true;
    sleepMs(100);
    const auto t0 = std::chrono::steady_clock::now();
    const bool joined = s.stop(milliseconds(300));
    const auto el = std::chrono::duration_cast<milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK(!joined && el < 2000);
    const int vAfter = views.load();
    block = false;                                                   // luồng bị tách thoát êm, không chạm gì nữa
    sleepMs(200);
    CHECK(views.load() == vAfter);
}

// Đọc ném ngoại lệ: giữ mẫu trước, đếm; 3 lần liên tiếp thì dừng
static void testSamplerThrows() {
    static SystemClock clk;
    std::atomic<int> reads{0}, inRead{0}, overlap{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr; proto.throws = true;
    Sampler s(depsFor(proto, &clk, 10, 400), nullptr);
    s.start(Config());
    sleepMs(300);
    CHECK(reads.load() == 3);                                        // dừng đúng sau 3 lần liên tiếp
    CHECK(s.stop(milliseconds(1500)));
}

// Sampler + Engine: Verdict vào View, cảnh báo ghi qua Writer, dấu chạy và dấu thoát êm
static void testSamplerEngine() {
    static SystemClock clk;
    const std::string d = tmpdir();
    const std::string alerts = fsx::join(d, "eng_canh-bao.csv"), pin = fsx::join(d, "eng_pin.csv"), may = fsx::join(d, "eng_may.ini");
    fsx::removeFile(alerts); fsx::removeFile(pin); fsx::removeFile(may);
    std::atomic<int> reads{0}, inRead{0}, overlap{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr; proto.hot = 97;
    std::atomic<int> notified{0};
    {
        Writer w(clk);
        Sampler::Deps dp = depsFor(proto, &clk, 20, 400);
        dp.writer = &w; dp.engine = true;
        dp.paths.alerts = alerts; dp.paths.pin = pin; dp.paths.may = may;
        dp.onNotify = [&](const NotifyRequest&) { ++notified; };
        Sampler s(dp, nullptr);
        s.start(Config());
        sleepMs(300);
        auto v = s.latest();
        CHECK(v && v->verdict.level == Level::Nong && v->verdict.code == VerdictCode::CpuHot && v->active.size() == 1);
        CHECK(v && v->info && v->info->machineModel == "SECRET-MODEL" && v->info->cpuName.v && *v->info->cpuName.v == "TEST-CPU");
        CHECK(v && v->info && !v->info->hasBattery);                    // FakeReader không có pin; hasBattery lấy từ mẫu đầu
        CHECK(v && v->info == s.latest()->info);                        // một bản dùng chung giữa các View
        CHECK(notified.load() == 1);                                  // đúng một thông báo cho một cảnh báo
        s.post([] { Command c; c.kind = Command::MarkAlertsSeen; return c; }());
        sleepMs(100);
        CHECK(s.latest()->active.size() == 1 && s.latest()->active[0].seen);
        s.markCleanExit();
        CHECK(s.stop(milliseconds(1500)));
        CHECK(w.drain(milliseconds(2000)));
    }
    {   // StaticInfo chỉ hiện trên màn: không có trong bất kỳ tệp nào Sampler ghi
        std::string all, t;
        for (const std::string& f : {alerts, pin, may}) { t.clear(); fsx::readAll(f, t); all += t; }
        CHECK(!all.empty());
        CHECK(all.find("SECRET-MODEL") == std::string::npos && all.find("TEST-CPU") == std::string::npos && all.find("TestOS") == std::string::npos);
    }
    std::string text; fsx::readAll(alerts, text);
    CHECK(text.find("# sj-canh-bao 1") == 0 && text.find(",mo,1,nhiet-cao,nghiem-trong,cpuC=97.0") != std::string::npos && text.find(",doc,1,") != std::string::npos);
    KvFile kv("may", 1); kv.load(may);
    const RunInfo r = runFrom(kv);
    CHECK(r.valid && r.cleanExit && r.start > 0);
    // lần chạy sau thấy dấu thoát êm; cảnh báo cũ còn mở được nạp lại và không mở trùng
    {
        Writer w(clk);
        Sampler::Deps dp = depsFor(proto, &clk, 20, 400);
        dp.writer = &w; dp.engine = true;
        dp.paths.alerts = alerts; dp.paths.pin = pin; dp.paths.may = may;
        Sampler s(dp, nullptr);
        s.start(Config());
        sleepMs(200);
        CHECK(s.latest() && s.latest()->active.size() == 1 && s.latest()->active[0].id == 1);
        CHECK(s.stop(milliseconds(1500)));
        w.drain(milliseconds(2000));
    }
    std::string again; fsx::readAll(alerts, again);
    size_t opens = 0, pos = 0;
    while ((pos = again.find(",mo,", pos)) != std::string::npos) { ++opens; pos += 4; }
    CHECK(opens == 1);
}

// S11: nối kiểm bản mới vào Sampler. Cổng tắt hoặc công tắc tắt thì không gọi mạng lần nào (T-Net-1).
struct CountHttp : HttpClient {
    std::atomic<int> calls{0};
    HttpResult get(const std::string&, const HttpOptions&) override {
        ++calls;
        HttpResult r; r.status = 200;
        r.body = "{\"sampajanna\":{\"version\":\"9.0.0\",\"url\":\"https://dhammaware.org/download/sampajanna/9.0.0/x.msi\",\"sha256\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}}";
        return r;
    }
};

static void testSamplerUpdate() {
    static SystemClock clk;
    const std::string d = tmpdir();
    std::atomic<int> reads{0}, inRead{0}, overlap{0};
    FakeReader proto; proto.reads = &reads; proto.inRead = &inRead; proto.overlap = &overlap; proto.block = nullptr; proto.hot = 20;
    auto run = [&](const char* tag, bool gate, bool enabled, CountHttp& http, bool wantFlush) {
        const std::string may = fsx::join(d, std::string("upd_") + tag + "_may.ini");
        fsx::removeFile(may);
        Writer w(clk);
        Sampler::Deps dp = depsFor(proto, &clk, 20, 400);
        dp.writer = &w; dp.engine = true;
        dp.paths.alerts = fsx::join(d, std::string("upd_") + tag + "_cb.csv"); dp.paths.pin = fsx::join(d, std::string("upd_") + tag + "_pin.csv"); dp.paths.may = may;
        dp.http = &http; dp.updateGate = gate; dp.version = "0.1.0"; dp.platformKey = "sampajanna-win-x64";
        Config cfg; cfg.updateEnabled = enabled;
        Sampler s(dp, nullptr);
        s.start(cfg);
        sleepMs(150);
        s.post([] { Command c; c.kind = Command::CheckUpdateNow; return c; }());
        sleepMs(250);
        std::shared_ptr<const View> v = s.latest();
        if (wantFlush) {
            CHECK(v && v->update.outcome == UpdateOutcome::Available && v->update.latestVersion == "9.0.0" && UpdateChecker::shouldShow(v->update));
            CHECK(v && v->update.nextAt > clk.nowUnix() + 6 * 86400);   // thành công: lịch 7 ngày
        } else {
            CHECK(v && v->update.outcome == UpdateOutcome::Never);
        }
        s.markCleanExit();
        CHECK(s.stop(milliseconds(1500)));
        w.drain(milliseconds(2000));
        return may;
    };
    CountHttp off; run("gate", false, true, off, false);
    CHECK(off.calls.load() == 0);                                  // cổng phát hành tắt: không một lần gọi
    CountHttp sw; run("sw", true, false, sw, false);
    CHECK(sw.calls.load() == 0);                                   // công tắc người dùng tắt: không một lần gọi
    CountHttp on; const std::string may = run("on", true, true, on, true);
    CHECK(on.calls.load() == 1);
    KvFile kv("may", 1); kv.load(may);
    const EngineState es = stateFrom(kv);                          // kết quả đã nhớ qua lần chạy sau
    CHECK(es.upd.outcome == UpdateOutcome::Available && es.upd.sha256.size() == 64 && es.upd.url.find("https://dhammaware.org/") == 0);
}

int main() {
    testMailBox(); testWriter(); testCompactRhythm(); testNetMeter(); testWidgetRhythm(); testSamplerRhythm(); testSamplerStall(); testSamplerThrows(); testSamplerEngine(); testSamplerUpdate();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
