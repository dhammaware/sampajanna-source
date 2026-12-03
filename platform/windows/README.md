# Windows: việc còn lại
- Nhiệt độ CPU qua trình điều khiển PawnIO (tuỳ chọn trong bộ cài, Sư chọn 03/12/2026): đọc MSR nhiệt (Intel) hoặc SMN (AMD) qua mô-đun PawnIO đã ký. Không dùng WinRing0 (Defender chặn từ 3/2025). Không có PawnIO thì dùng vùng nhiệt ACPI và nhiệt độ pin.
- GPU theo ứng dụng: bộ đếm PDH `GPU Engine(*)\Utilization Percentage`, gom theo pid.
