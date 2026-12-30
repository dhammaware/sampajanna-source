// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/fsutil.h"
#include "sampajanna/noise.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

static std::vector<int16_t> sine(int rate, double seconds, double amp) {
    std::vector<int16_t> v(size_t(rate * seconds));
    for (size_t i = 0; i < v.size(); ++i) v[i] = int16_t(amp * 32767.0 * std::sin(2 * 3.14159265358979 * 440.0 * double(i) / rate));
    return v;
}

int main() {
    // Ngưỡng Sư chốt 08/12/2026.
    check(noiseLevelOf(39.9) == NoiseLevel::Quiet, "39,9 yên tĩnh");
    check(noiseLevelOf(40) == NoiseLevel::Normal, "40 bình thường");
    check(noiseLevelOf(54.9) == NoiseLevel::Normal, "54,9 bình thường");
    check(noiseLevelOf(55) == NoiseLevel::Loud, "55 hơi ồn");
    check(noiseLevelOf(69.9) == NoiseLevel::Loud, "69,9 hơi ồn");
    check(noiseLevelOf(70) == NoiseLevel::VeryLoud, "70 rất ồn");

    {   // sóng sin biên độ 0,1 đầy thang: RMS = 0,0707 -> -23 dBFS -> khoảng 97 dB ước lượng
        LevelMeter m(16000);
        const auto s = sine(16000, 2.0, 0.1);
        m.feed(s.data(), s.size());
        NoiseResult r;
        check(m.result(r), "có kết quả sau 2 giây");
        check(m.blocks() == 20, "20 khối 100 ms");
        check(std::fabs(r.avgDb - 97.0) < 0.5, "mức trung bình sóng sin");
        check(std::fabs(r.peakDb - r.avgDb) < 0.1, "sóng đều: đỉnh bằng trung bình");
        check(!r.silent && r.seconds == 2, "không im lặng, 2 giây");
    }
    {   // toàn số 0: báo silent, mức ở sàn
        LevelMeter m(16000);
        std::vector<int16_t> z(16000, 0);
        m.feed(z.data(), z.size());
        NoiseResult r;
        check(m.result(r) && r.silent, "toàn số 0 là silent");
        check(r.avgDb <= 20.0 + 1e-9, "im lặng chạm sàn 20 dB");
    }
    {   // cấp mẫu từng mẩu nhỏ cho cùng kết quả như cấp một lần
        LevelMeter a(16000), b(16000);
        const auto s = sine(16000, 1.0, 0.05);
        a.feed(s.data(), s.size());
        for (size_t i = 0; i < s.size(); i += 97) b.feed(s.data() + i, std::min<size_t>(97, s.size() - i));
        NoiseResult ra, rb;
        a.result(ra); b.result(rb);
        check(std::fabs(ra.avgDb - rb.avgDb) < 1e-9, "chia mẩu không đổi kết quả");
    }
    {   // một tiếng động ngắn: đỉnh cao hơn trung bình
        LevelMeter m(16000);
        std::vector<int16_t> quiet = sine(16000, 1.0, 0.001), loud = sine(16000, 0.1, 0.3);
        m.feed(quiet.data(), quiet.size()); m.feed(loud.data(), loud.size());
        NoiseResult r; m.result(r);
        check(r.peakDb > r.avgDb + 5, "đỉnh cao hơn trung bình khi có tiếng động ngắn");
    }
    {   // chưa đủ một khối: không có kết quả
        LevelMeter m(16000);
        int16_t x[10] = {1, 2, 3};
        m.feed(x, 10);
        NoiseResult r;
        check(!m.result(r), "chưa đủ 100 ms thì chưa có kết quả");
    }
    {   // kho các lần đo: thêm, đọc, xoá, bỏ dòng hỏng, cắt 30 ngày
        const std::string dir = fsx::join(fsx::tempDir(), "sj_noise_test");
        fsx::makeDirs(dir);
        const std::string path = fsx::join(dir, "noise.csv");
        NoiseStore st(path);
        st.clear();
        NoiseResult a; a.unixTime = 1700000000; a.avgDb = 42.0; a.peakDb = 51.0; a.seconds = 10;
        NoiseResult old = a; old.unixTime = a.unixTime - int64_t(31) * 86400;
        check(st.add(old) && st.add(a), "ghi hai lần đo");
        auto v = st.load();
        check(v.size() == 1 && v[0].unixTime == a.unixTime && std::fabs(v[0].avgDb - 42.0) < 0.05, "lần đo quá 30 ngày bị cắt");
        fsx::appendLine(path, "rác,không,đọc,được");
        check(st.load().size() == 1, "dòng hỏng bị bỏ qua");
        check(st.clear() && st.load().empty(), "xoá hết");
    }
    {   // nghe trực tiếp: gọi lại theo từng khối, chỉ giữ 30 giây cuối, trung bình theo năng lượng
        LevelMeter m(16000);
        LiveLevels live;
        m.setOnBlock([&](double db) { live.push(db); });
        std::vector<int16_t> loud(1600, 3000), quiet(1600, 30);
        m.feed(loud.data(), loud.size());
        m.feed(quiet.data(), quiet.size());
        auto s = live.snapshot();
        check(s.count == 2 && s.recent.size() == 2, "mỗi khối 100 ms gọi lại một lần");
        check(std::fabs(s.now - estimateDb(20 * std::log10(30 / 32768.0))) < 0.01, "mức hiện tại là khối mới nhất");
        check(s.peak > s.now + 30 && s.avg > s.now + 30 && s.avg < s.peak, "trung bình năng lượng nằm giữa, đỉnh là khối to nhất");
        for (int i = 0; i < 400; ++i) m.feed(quiet.data(), quiet.size());
        s = live.snapshot();
        check(s.recent.size() == size_t(kLiveKeepBlocks), "chỉ giữ 30 giây cuối trong bộ nhớ");
        check(s.count == 402, "số khối của cả phiên vẫn đếm đủ");
        live.reset();
        check(live.snapshot().count == 0 && live.snapshot().recent.empty(), "reset xoá sạch");
    }
    if (failures == 0) std::printf("noise: ok\n");
    return failures == 0 ? 0 : 1;
}
