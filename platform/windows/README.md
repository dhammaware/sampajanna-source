# Windows
- Sàn Windows 7 (`_WIN32_WINNT=0x0601`), như DhammaKey. Bản phát hành dựng với Qt 5.15.
- Nhiệt độ CPU: dịch vụ `sj_sensor` (quyền hệ thống) nạp `PawnIOLib.dll` của PawnIO đã cài và mô-đun đã ký `IntelMSR.bin` / `AMDFamily17.bin`, mỗi 2 giây đọc một số, đặt vào vùng nhớ chung `Global\DhammaWare.Sampajanna.Cpu` (người dùng đã đăng nhập chỉ đọc). Ứng dụng chạy quyền người dùng thường chỉ đọc vùng nhớ ấy. Vì trình điều khiển PawnIO chỉ cho quyền hệ thống và quản trị mở, nên phải có dịch vụ này.
  - Intel: `IA32_PACKAGE_THERM_STATUS` (0x1B1) trừ từ TjMax (`IA32_TEMPERATURE_TARGET`, 0x1A2).
  - AMD họ 17h trở lên: SMN 0x00059800, số Tctl; giữ mutex `Global\Access_PCI` khi đọc.
  - PawnIO dùng chữ ký trình điều khiển của Windows 10 trở lên, nên Windows 7, 8 không có tuỳ chọn này; máy ấy dùng vùng nhiệt ACPI và nhiệt độ pin.
  - Thử tay: `sj_sensor --thu` trong cửa sổ lệnh quản trị.
- Không dùng WinRing0 (Defender chặn từ 3/2025).
- GPU theo ứng dụng: bộ đếm PDH `GPU Engine(*)\Utilization Percentage` (Windows 10 1709 trở lên), cộng các động cơ cùng loại của một tiến trình rồi lấy loại cao nhất, như Trình quản lý tác vụ. Máy cũ hơn: cột GPU ghi "—".
