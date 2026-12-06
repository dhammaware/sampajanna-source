// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "i18n.h"
#include <QHash>
#include <QLocale>

namespace sj {
namespace {
Lang g_lang = Lang::Vi;

struct Pair { const char* vi; const char* en; };
const QHash<QString, Pair>& table() {
    static const QHash<QString, Pair> t = {
        {"app.sub", {"Sức khoẻ máy", "Computer health"}},
        {"tab.overview", {"Tổng quan", "Overview"}},
        {"tab.battery", {"Pin", "Battery"}},
        {"tab.apps", {"Ứng dụng", "Apps"}},
        {"tab.config", {"Cấu hình", "Settings"}},
        {"tab.reminders", {"Nhắc việc", "Reminders"}},
        {"lvl.tot", {"Tốt", "Good"}},
        {"lvl.can-xem", {"Cần xem", "Check"}},
        {"lvl.nong", {"Nóng", "Hot"}},
        {"stale", {"Số đo chưa cập nhật", "Readings not updated"}},
        {"stale.sub", {"Phần mềm đang chờ máy trả số đo mới. Các số bên dưới có thể đã cũ.", "Waiting for the computer to return new readings. The numbers below may be out of date."}},
        {"tile.battery", {"Pin", "Battery"}},
        {"tile.health", {"Sức khoẻ pin", "Battery health"}},
        {"tile.temp", {"Nhiệt độ", "Temperature"}},
        {"tile.load", {"CPU · RAM", "CPU · RAM"}},
        {"na", {"Máy không báo", "Not reported"}},
        {"nobattery", {"Máy không có pin", "No battery"}},
        {"charging", {"Đang sạc", "Charging"}},
        {"discharging", {"Đang dùng pin", "On battery"}},
        {"onac", {"Cắm điện", "Plugged in"}},
        {"design", {"thiết kế", "design"}},
        {"wear", {"Chai", "Wear"}},
        {"cycles", {"chu kỳ", "cycles"}},
        {"speed", {"tốc độ", "speed"}},
        {"battery.temp", {"Pin", "Battery"}},
        {"disk.free", {"trống", "free"}},
        {"top5", {"Top 5 ứng dụng đang làm máy khổ sở", "Top 5 apps working the computer hardest"}},
        {"top5.note", {"trung bình 10 phút", "10-minute average"}},
        {"col.app", {"Ứng dụng", "App"}},
        {"col.weight", {"Mức nặng", "Load"}},
        {"col.io", {"Đọc/ghi ổ", "Disk I/O"}},
        {"heats", {"làm nóng máy", "heating the computer"}},
        {"procs", {"tiến trình", "processes"}},
        {"hist.title", {"Sức chứa so với lúc mới", "Capacity compared with new"}},
        {"hist.empty", {"Chưa có lịch sử. Mỗi ngày ứng dụng ghi một điểm.", "No history yet. One point is recorded each day."}},
        {"hist.src", {"Nguồn: bộ quản lý pin của máy (đọc mỗi ngày một lần)", "Source: the battery gauge (read once a day)"}},
        {"cal.title", {"Hiệu chuẩn pin", "Battery calibration"}},
        {"cal.s1", {"Sạc đầy 100%, cắm thêm 2 giờ", "Charge to 100%, keep plugged in 2 more hours"}},
        {"cal.s2", {"Rút sạc, dùng bình thường đến khi máy tự ngủ đông ở 5%", "Unplug and use normally until it hibernates at 5%"}},
        {"cal.s3", {"Để máy nghỉ ít nhất 3 giờ", "Let it rest for at least 3 hours"}},
        {"cal.s4", {"Sạc liền một lần lên 100%, không rút giữa chừng", "Charge to 100% in one go, without unplugging"}},
        {"cal.start", {"Bắt đầu hiệu chuẩn", "Start calibration"}},
        {"cal.cancel", {"Huỷ", "Cancel"}},
        {"cal.done", {"Đã hiệu chuẩn xong. Sức chứa trước và sau:", "Calibration finished. Capacity before and after:"}},
        {"cal.aborted", {"Đã dừng:", "Stopped:"}},
        {"cal.why", {"Vì sao đề nghị lúc này: máy tắt khi còn báo pin, số % đang lệch.", "Why now: the computer shut down while still showing charge, so the % is off."}},
        {"cal.notneeded", {"Chưa cần hiệu chuẩn. Chỉ làm khi số % lệch, tối đa 3 tháng một lần.", "No calibration needed. Only when the % is off, at most every 3 months."}},
        {"tips", {"Mẹo giữ pin", "Battery tips"}},
        {"tip.limit", {"Máy cắm sạc liên tục nhiều ngày: bật giới hạn sạc 80% của hãng.", "Plugged in for days: turn on the maker's 80% charge limit."}},
        {"tip.range", {"Dùng hằng ngày trong khoảng 20–80%; tránh để máy nóng trên chăn, nệm.", "Day to day, stay between 20–80%; keep the computer off blankets and cushions."}},
        {"tip.cal", {"Hiệu chuẩn chỉ khi số % lệch, tối đa 3 tháng một lần; xả cạn thường xuyên làm pin mau chai.", "Calibrate only when the % is off, at most every 3 months; frequent deep discharges wear the battery."}},
        {"open.power", {"Mở cài đặt pin", "Open battery settings"}},
        {"tip.open", {"Xem hướng dẫn", "Show help"}},
        {"tip.lang.title", {"Ngôn ngữ", "Language"}},
        {"tip.lang.body", {"Đổi chữ trong ứng dụng giữa tiếng Việt và tiếng Anh. Có hiệu lực ngay, không cần khởi động lại.", "Switches the app text between Vietnamese and English. Takes effect immediately; no restart needed."}},
        {"tip.theme.title", {"Giao diện", "Appearance"}},
        {"tip.theme.body", {"Chọn nền sáng, nền tối, hoặc theo hệ điều hành. Chỉ đổi màu, không đổi số liệu.", "Choose a light or dark look, or follow the system. Only changes colours, never the readings."}},
        {"cfg.skin", {"Kiểu giao diện", "Look"}},
        {"cfg.skin.default", {"Mặc định", "Default"}},
        {"cfg.skin.temple", {"Thiền viện", "Temple"}},
        {"tip.skin.title", {"Kiểu giao diện", "Look"}},
        {"tip.skin.body", {"Mặc định, hoặc Thiền viện (tông cà phê, vàng y, nâu gỗ). Đổi bất kỳ lúc nào; chỉ đổi màu, không đổi số liệu.", "Default, or Temple (coffee, saffron and wood tones). Change any time; only colours change, never the readings."}},
        {"tip.notify.title", {"Thông báo", "Notifications"}},
        {"tip.notify.body", {"Bật thì ứng dụng báo khi máy nóng hoặc cần xem. Tắt thì không có thông báo nào; cảnh báo vẫn được ghi ở trang Nhắc việc.", "When on, the app tells you when the computer is hot or needs a look. When off, no notices appear; alerts are still recorded on the Reminders page."}},
        {"tip.clear.title", {"Xoá lịch sử pin", "Delete battery history"}},
        {"tip.clear.body", {"Xoá các điểm sức khoẻ pin đã ghi trên máy này. Không hoàn lại được; số đo mới sẽ ghi lại từ đầu.", "Removes the battery-health points saved on this computer. This cannot be undone; new readings start a fresh history."}},
        {"cfg.lang", {"Ngôn ngữ", "Language"}},
        {"cfg.theme", {"Giao diện", "Appearance"}},
        {"cfg.auto", {"Tự động (theo hệ điều hành)", "Automatic (follow system)"}},
        {"cfg.light", {"Sáng", "Light"}},
        {"cfg.dark", {"Tối", "Dark"}},
        {"cfg.notify", {"Thông báo khi máy nóng hoặc cần xem", "Notify when the computer is hot or needs a look"}},
        {"cfg.meditate", {"Chế độ hành thiền", "Meditation mode"}},
        {"tip.meditate.title", {"Chế độ hành thiền", "Meditation mode"}},
        {"tip.meditate.body", {"Bật thì ứng dụng không phát tiếng và không hiện thông báo nổi nào, kể cả khi máy nóng. Cảnh báo vẫn được ghi ở trang Nhắc việc để xem sau. Tắt lại bất kỳ lúc nào.", "When on, the app makes no sound and shows no pop-up notices, even if the computer gets hot. Alerts are still recorded on the Reminders page to read later. Turn it off any time."}},
        {"cfg.clear", {"Xoá lịch sử pin", "Delete battery history"}},
        {"cfg.machine", {"Máy này", "This computer"}},
        {"cfg.privacy", {"Mọi số liệu ở lại trên máy này. Ứng dụng không gửi số liệu đi đâu và không cần tài khoản; chỉ kiểm bản mới qua dhammaware.org.", "All data stays on this computer. Nothing is sent anywhere and no account is needed; it only checks dhammaware.org for updates."}},
        {"cfg.cleared", {"Đã xoá lịch sử pin.", "Battery history deleted."}},
        {"rem.none", {"Không có việc gì cần nhắc.", "Nothing to remind you about."}},
        {"rem.plugged", {"Máy cắm sạc liên tục %1 ngày. Nên bật giới hạn sạc 80% của hãng.", "Plugged in for %1 days. Consider the maker's 80% charge limit."}},
        {"rem.cal", {"Số % pin đang lệch. Nên hiệu chuẩn pin (trang Pin).", "The battery % is off. Consider calibrating (Battery tab)."}},
        {"rem.disk", {"Ổ hệ thống gần đầy.", "The system drive is almost full."}},
        {"rem.wear", {"Pin chai nhiều. Nên tính chuyện thay pin.", "The battery is heavily worn. Consider replacing it."}},
        {"notif.hot", {"Máy đang nóng", "The computer is hot"}},
        {"notif.check", {"Máy cần xem", "The computer needs a look"}},
        {"info.cores", {"(%1 nhân, %2 luồng)", "(%1 cores, %2 threads)"}},
        {"info.ram", {"RAM %1 GB", "RAM %1 GB"}},
        {"notif.cal", {"Hiệu chuẩn pin", "Battery calibration"}},
        {"notif.cal.save", {"Hãy lưu việc đang làm: máy có thể tắt khi pin cạn.", "Save your work: the computer may shut down when the battery runs out."}},
        {"notif.cal.low", {"Pin còn 15%, hãy lưu việc ngay.", "Battery is at 15%, save your work now."}},
        {"cal.abort.0", {"", ""}},
        {"cal.abort.1", {"Đã huỷ.", "Cancelled."}},
        {"cal.abort.2", {"Máy được sạc trước khi nghỉ đủ 3 giờ.", "Charged before the 3-hour rest was over."}},
        {"cal.abort.3", {"Sạc bị ngắt giữa chừng ở bước 4.", "Charging was interrupted in step 4."}},
        {"cal.abort.4", {"Máy tắt sớm hơn dự kiến khi đang xả pin.", "The computer shut down earlier than expected while discharging."}},
        {"cal.abort.5", {"Không còn thấy pin trong máy.", "The battery is no longer detected."}},
        {"tray.open", {"Mở Sampajañña", "Open Sampajañña"}},
        {"tray.quit", {"Thoát", "Quit"}},
        {"see.top5", {"Xem Top 5", "See Top 5"}},
    };
    return t;
}
} // namespace

void setLang(Lang l) { g_lang = l; }
Lang lang() { return g_lang; }
Lang systemLang() { return QLocale::system().language() == QLocale::Vietnamese ? Lang::Vi : Lang::En; }

QString T(const char* key) {
    auto it = table().constFind(QString::fromLatin1(key));
    if (it == table().constEnd()) return QString::fromLatin1(key);
    return QString::fromUtf8(g_lang == Lang::Vi ? it->vi : it->en);
}

bool hasKey(const char* key) { return table().constFind(QString::fromLatin1(key)) != table().constEnd(); }

std::vector<QString> keysWithPrefix(const char* prefix) {
    std::vector<QString> out;
    const QString p = QString::fromLatin1(prefix);
    for (auto it = table().constBegin(); it != table().constEnd(); ++it) if (it.key().startsWith(p)) out.push_back(it.key());
    return out;
}

QString tFor(const char* key, Lang l) {
    auto it = table().constFind(QString::fromLatin1(key));
    if (it == table().constEnd()) return QString();
    return QString::fromUtf8(l == Lang::Vi ? it->vi : it->en);
}

QString num(double v, int d) {
    QLocale loc(g_lang == Lang::Vi ? QLocale::Vietnamese : QLocale::English);
    return loc.toString(v, 'f', d);
}

} // namespace sj
