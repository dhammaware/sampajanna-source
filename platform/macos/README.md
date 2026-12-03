# macOS
- Nhiệt độ CPU: chip Apple qua IOHIDEventSystemClient (cảm biến nhiệt, nạp bằng dlsym), chip Intel qua SMC (khoá TC0D/TC0E/TC0F/TCXC/TC0P). Không cần quyền root. Xem `cpu_temp_mac.cpp`.
- Sàn macOS 10.13: không dùng `std::filesystem`, `kIOMainPortDefault` (dùng `MACH_PORT_NULL`), hay hàm chỉ có từ 10.14 trở lên.
- GPU theo ứng dụng: IORegistry, `AppUsage.accumulatedGPUTime` của các user client dưới `IOAccelerator` (có trên máy chip Apple; máy Intel thường không có, cột GPU ghi "—"). Xem `gpu_mac.cpp`.
