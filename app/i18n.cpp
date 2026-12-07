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
        {"end.menu", {"Kết thúc ứng dụng này…", "End this app…"}},
        {"end.title", {"Kết thúc ứng dụng", "End app"}},
        {"end.body", {"Kết thúc %1 (%2 tiến trình)?\n\nỨng dụng sẽ đóng ngay. Công việc chưa lưu có thể mất. Chỉ tiến trình của bạn được đóng; tiến trình hệ thống không bị ảnh hưởng.",
                      "End %1 (%2 processes)?\n\nThe app will close now. Unsaved work may be lost. Only your processes are closed; system processes are not affected."}},
        {"end.done", {"Đã gửi yêu cầu kết thúc tới %1 tiến trình. %2 tiến trình không đóng được (cần quyền khác hoặc đã thoát).",
                      "End request sent to %1 processes. %2 could not be ended (needs other rights or already exited)."}},
        {"end.none", {"Không có tiến trình nào để kết thúc.", "No processes to end."}},
        {"hist.title", {"Sức chứa so với lúc mới", "Capacity compared with new"}},
        {"chart.now", {"bây giờ", "now"}},
        {"bat.ecg.title", {"Đường pin", "Battery trace"}},
        {"bat.ecg.legend", {"Phần trăm pin. Vùng xanh lá: đang cắm sạc.", "Battery percent. Green band: plugged in."}},
        {"bat.ecg.empty", {"Chưa có số đo pin. Mỗi 30 giây một điểm.", "No battery readings yet. One point every 30 seconds."}},
        {"perf.title", {"Hiệu suất", "Performance"}},
        {"perf.cpu", {"CPU", "CPU"}},
        {"perf.ram", {"RAM", "RAM"}},
        {"perf.temp", {"Nhiệt độ", "Temperature"}},
        {"perf.empty", {"Chưa có số đo hiệu suất. Mỗi 30 giây một điểm.", "No performance readings yet. One point every 30 seconds."}},
        {"ov.d7", {"7 ngày", "7 days"}},
        {"tip.bat.ecg.title", {"Đường pin", "Battery trace"}},
        {"tip.bat.ecg.body", {"Đường xanh là phần trăm pin theo thời gian, mỗi 30 giây một điểm. Vùng xanh lá là lúc đang cắm sạc. Đường vẽ mượt, không thêm số đo nào. Chỉ lưu trong bộ nhớ: tắt ứng dụng là mất.", "The blue line is battery percent over time, one point every 30 seconds. The green band is when plugged in. The line is smoothed; no readings are added. Kept in memory only: closing the app clears it."}},
        {"tip.perf.title", {"Hiệu suất", "Performance"}},
        {"tip.perf.body", {"CPU, RAM và nhiệt độ theo thời gian, mỗi 30 giây một điểm. Chỗ không có số đo thì để hở. Ổ đĩa chưa có số đo tốc độ hệ thống nên chưa hiện. Chỉ lưu trong bộ nhớ: tắt ứng dụng là mất.", "CPU, RAM and temperature over time, one point every 30 seconds. Gaps stay open where there is no reading. System disk speed is not shown yet. Kept in memory only: closing the app clears it."}},
        {"tip.d7.title", {"7 ngày: sắp có", "7 days: coming later"}},
        {"tip.d7.body", {"Cần lưu số đo lâu hơn 24 giờ trên máy. Bản này chỉ giữ 24 giờ trong bộ nhớ.", "Needs readings kept longer than 24 hours on this computer. This version keeps 24 hours in memory only."}},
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
        {"cfg.med.sched", {"Tự bật theo khung giờ", "Turn on by time window"}},
        {"cfg.med.from", {"từ", "from"}},
        {"cfg.med.to", {"đến", "to"}},
        {"tip.medsched.title", {"Khung giờ hành thiền", "Meditation time window"}},
        {"tip.medsched.body", {"Trong khung giờ này ứng dụng tự bật chế độ hành thiền; ra khỏi khung thì tự tắt. Bạn vẫn bật hay tắt tay được giữa khung. Khung qua nửa đêm (ví dụ 22:00 đến 07:00) vẫn được. Mặc định tắt.", "Inside this window the app turns meditation mode on by itself, and off when it ends. You can still switch it on or off by hand. A window across midnight (for example 22:00 to 07:00) works. Off by default."}},
        {"tip.meditate.body", {"Bật thì ứng dụng không phát tiếng và không hiện thông báo nổi nào, kể cả khi máy nóng. Riêng khi đã chọn Ngủ hay Ngủ đông lúc quá nóng thì có khung báo trước, không tiếng. Cảnh báo vẫn được ghi ở trang Nhắc việc để xem sau. Tắt lại bất kỳ lúc nào.", "When on, the app makes no sound and shows no pop-up notices. The one exception: if you chose Sleep or Hibernate for overheating, a silent warning appears first. Alerts are still recorded on the Reminders page to read later. Turn it off any time."}},
        {"cfg.hot", {"Khi quá nóng lúc hành thiền", "If too hot while meditating"}},
        {"cfg.hot.text", {"Chỉ hiện chữ", "Text only"}},
        {"cfg.hot.throttle", {"Giảm tải", "Slow down the CPU"}},
        {"cfg.hot.sleep", {"Ngủ", "Sleep"}},
        {"cfg.hot.hibernate", {"Ngủ đông", "Hibernate"}},
        {"tip.hotaction.title", {"Khi quá nóng lúc hành thiền", "If too hot while meditating"}},
        {"tip.hotaction.body", {"Áp dụng khi CPU từ 95 °C. Chỉ hiện chữ: không làm gì với máy. Giảm tải: tạm hạ CPU tối đa còn 70% trong chế độ nguồn của Windows, trả lại khi nguội dưới 80 °C, khi hết hành thiền hoặc thoát ứng dụng. Ngủ hay Ngủ đông: báo trước 60 giây, có nút Huỷ. Chỉ hiện lựa chọn máy này làm được.", "Applies when the CPU reaches 95 °C. Text only: nothing is done to the computer. Slow down the CPU: temporarily caps the CPU at 70% in the Windows power plan, restored below 80 °C, when meditation ends, or when the app quits. Sleep or Hibernate: a 60-second warning with a Cancel button. Only choices this computer supports are listed."}},
        {"tip.hotcancel.title", {"Huỷ", "Cancel"}},
        {"tip.hotcancel.body", {"Máy không ngủ trong đợt nóng này. Chỉ đếm lại sau khi máy đã nguội rồi nóng lên lần nữa.", "The computer will not sleep during this hot spell. It counts again only after cooling down and heating up once more."}},
        {"hot.cancel", {"Huỷ", "Cancel"}},
        {"hot.count.sleep", {"Máy quá nóng. Sẽ ngủ sau %1 giây.", "The computer is too hot. Sleeping in %1 seconds."}},
        {"hot.count.hibernate", {"Máy quá nóng. Sẽ ngủ đông sau %1 giây.", "The computer is too hot. Hibernating in %1 seconds."}},
        {"hot.failed", {"Máy quá nóng nhưng hệ điều hành không cho ngủ.", "The computer is too hot, but the system refused to sleep."}},
        {"hot.throttle.failed", {"Máy quá nóng nhưng Windows không cho hạ tốc độ CPU.", "The computer is too hot, but Windows did not allow slowing the CPU."}},
        {"load.ram", {"RAM đang dùng %1%, đã trên 90% quá 5 phút.", "Memory is at %1%, above 90% for over 5 minutes."}},
        {"load.cpu", {"CPU đang chạy %1%, đã trên 90% quá 5 phút.", "CPU is at %1%, above 90% for over 5 minutes."}},
        {"load.tip", {"Nặng nhất lúc này: %1. Nếu không cần thì lưu việc rồi đóng.", "Heaviest right now: %1. If you do not need it, save your work and close it."}},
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
        {"app.motto", {"Rõ biết như nó đang là", "Knowing it as it is"}},
        {"nav.overview", {"Tổng quan", "Overview"}},
        {"nav.machine", {"Máy", "Computer"}},
        {"nav.battery", {"Pin", "Battery"}},
        {"nav.noise", {"Độ ồn", "Noise"}},
        {"nav.care", {"Bảo trì", "Maintenance"}},
        {"nav.alerts", {"Cảnh báo", "Alerts"}},
        {"nav.settings", {"Cài đặt", "Settings"}},
        {"soon.noise", {"Chưa đo độ ồn. Phần này đang được làm.", "Noise is not measured yet. This part is being built."}},
        {"soon.care", {"Kiểm tra máy và Dọn dẹp chưa có trong bản này. Phần này đang được làm.", "Checks and clean-up are not in this version yet. This part is being built."}},
        {"ov.sampling", {"Số liệu từ lúc mở ứng dụng", "Readings since the app started"}},
        {"ov.cputemp", {"Nhiệt CPU", "CPU temperature"}},
        {"ov.temp", {"Nhiệt độ", "Temperature"}},
        {"ov.disk", {"Ổ đĩa", "Disk"}},
        {"ov.used", {"%1 GB trống", "%1 GB free"}},
        {"ov.ramof", {"%1 trên %2 GB", "%1 of %2 GB"}},
        {"ov.fine", {"Máy đang ổn", "The computer is fine"}},
        {"ov.look", {"Có điều cần xem", "Something needs a look"}},
        {"ov.hot", {"Máy đang nóng", "The computer is hot"}},
        {"ov.khandha", {"Pañcakkhandha", "Pañcakkhandha"}},
        {"ov.rupa", {"CPU, RAM, ổ đĩa, nhiệt độ", "CPU, RAM, disk, temperature"}},
        {"ov.vedana", {"Máy nóng, hao pin", "Heat, battery drain"}},
        {"ov.sanna", {"Ứng dụng đang dùng nhiều tài nguyên", "Apps using the most resources"}},
        {"ov.sankhara", {"Tiến trình đang chạy", "Running processes"}},
        {"ov.vinnana", {"Hệ điều hành, cảnh báo", "Operating system, alerts"}},
        {"ov.trend", {"Nhiệt CPU và RAM", "CPU temperature and RAM"}},
        {"ov.trend.ram", {"RAM (máy này không báo nhiệt CPU)", "RAM (no CPU temperature on this computer)"}},
        {"ov.h1", {"1 giờ", "1 hour"}},
        {"ov.h6", {"6 giờ", "6 hours"}},
        {"ov.h24", {"24 giờ", "24 hours"}},
        {"ov.top", {"Năm ứng dụng làm máy nặng nhất", "Five heaviest apps"}},
        {"tip.ov.rupa.title", {"Rūpa · Sắc", "Rūpa · Form"}},
        {"tip.ov.rupa.body", {"Phần cứng của máy: tải CPU, RAM đang dùng, ổ đĩa hệ thống và nhiệt độ CPU hoặc pin khi máy báo.", "The hardware: CPU load, RAM in use, the system disk and CPU temperature or battery temperature when the machine reports it."}},
        {"tip.ov.vedana.title", {"Vedanā · Thọ", "Vedanā · Feeling"}},
        {"tip.ov.vedana.body", {"Điều bạn cảm nhận được: máy nóng, pin hao nhanh. Đo độ ồn chưa có.", "What you can feel: heat and fast battery drain. Noise measurement is not available yet."}},
        {"tip.ov.sanna.title", {"Saññā · Tưởng", "Saññā · Perception"}},
        {"tip.ov.sanna.body", {"Các ứng dụng đang dùng CPU và RAM nhiều nhất trong 10 phút qua.", "The apps that used the most CPU and RAM over the last 10 minutes."}},
        {"tip.ov.sankhara.title", {"Saṅkhāra · Hành", "Saṅkhāra · Formations"}},
        {"tip.ov.sankhara.body", {"Các tiến trình của những ứng dụng trên. Bạn có thể kết thúc một tiến trình, sau khi xác nhận.", "The processes behind those apps. You can end a process after confirming."}},
        {"tip.ov.vinnana.title", {"Viññāṇa · Thức", "Viññāṇa · Consciousness"}},
        {"tip.ov.vinnana.body", {"Phiên bản hệ điều hành và các cảnh báo của máy. Ứng dụng chỉ kết nối mạng để kiểm tra bản mới.", "The operating system version and the machine's alerts. The app only connects to the network to check for updates."}},
        {"tip.overview.title", {"Tổng quan", "Overview"}},
        {"tip.overview.body", {"Tình trạng máy ngay lúc này. Đường nhỏ và biểu đồ chỉ giữ trong bộ nhớ từ lúc mở ứng dụng, thoát là mất.", "The computer's state right now. The small lines and chart are kept in memory since the app started and are gone when you quit."}},
        {"tip.ov.battery.title", {"Pin", "Battery"}},
        {"tip.ov.battery.body", {"Mức pin hiện tại và đang sạc hay đang dùng.", "Current charge, and whether it is charging or in use."}},
        {"tip.ov.temp.title", {"Nhiệt độ", "Temperature"}},
        {"tip.ov.temp.body", {"Số máy báo. Máy không báo nhiệt CPU thì hiện mức nhiệt của hệ điều hành.", "As reported by the computer. Without a CPU temperature, the operating system's thermal level is shown."}},
        {"tip.ov.ram.title", {"RAM", "RAM"}},
        {"tip.ov.ram.body", {"Phần bộ nhớ đang dùng.", "Share of memory in use."}},
        {"tip.ov.disk.title", {"Ổ đĩa", "Disk"}},
        {"tip.ov.disk.body", {"Phần đã dùng của ổ hệ thống.", "Used share of the system disk."}},
        {"tip.ov.state.title", {"Tình trạng chung", "Overall state"}},
        {"tip.ov.state.body", {"Một câu tóm tắt từ các số đo mới nhất.", "One sentence from the latest readings."}},
        {"tip.ov.khandha.title", {"Năm uẩn", "Five aggregates"}},
        {"tip.ov.khandha.body", {"Mượn tên năm uẩn để chia việc theo dõi máy thành năm nhóm.", "The names of the five aggregates are borrowed to group what the app watches."}},
        {"tip.ov.trend.title", {"Biểu đồ", "Chart"}},
        {"tip.ov.trend.body", {"Nhiệt CPU (°C) và RAM (%) từ lúc mở ứng dụng. Chọn 1, 6 hay 24 giờ.", "CPU temperature (°C) and RAM (%) since the app started. Choose 1, 6 or 24 hours."}},
        {"tip.ov.top.title", {"Năm ứng dụng", "Five apps"}},
        {"tip.ov.top.body", {"Xếp theo mức nặng trung bình 10 phút.", "Ranked by their 10-minute average load."}},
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
