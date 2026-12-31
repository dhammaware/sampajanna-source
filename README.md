# Sampajañña

Ứng dụng giám sát sức khoẻ máy, thành viên của DhammaWare.

- Giới thiệu / About: https://dhammaware.org/sampajanna/
- Tải về / Download: https://dhammaware.org/#software

*Sampajañña*: biết rõ việc mình đang làm. Ứng dụng giúp máy "tự biết" tình trạng của mình: pin (mức sạc, độ chai, chu kỳ, hiệu chuẩn), nhiệt độ, CPU, RAM, ổ đĩa, và năm ứng dụng đang làm máy nặng nhất. Mục đích: giúp người học pháp bớt lo máy học tập hỏng.

## Nguyên tắc
- Mọi số liệu ở lại trên máy. Không tài khoản, không gửi số liệu giám sát đi đâu. Kết nối mạng duy nhất là kiểm bản mới qua dhammaware.org.
- Số đo là số thật, kèm nguồn. Máy không báo thì ghi "Máy không báo", không đoán.
- Chỉ dùng quyền người dùng thường. Riêng nhiệt độ CPU trên Windows cần trình điều khiển PawnIO, là tuỳ chọn khi cài.
- Không tự đóng ứng dụng khác, không tự đổi ngưỡng sạc: chỉ báo và mở đúng chỗ cài đặt.
- Chạy độc lập; không có Hub (đã loại khỏi dự án ngày 10/12/2026).

## Cấu trúc
- `core/`: lõi C++17 dùng chung (đánh giá tình trạng, Top 5, hiệu chuẩn pin, lịch sử pin).
- `platform/windows`, `platform/macos`, `platform/linux`: đọc số liệu của từng hệ.
- `tests/`: kiểm thử lõi. `tools/probe.cpp`: `sj_probe` in số liệu đọc được trên máy thật.

## Dựng
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build/sj_probe        # Windows: build\Release\sj_probe.exe
```

Copyright © 2026 Devamanussānaṃ. Giấy phép: PolyForm Noncommercial 1.0.0 (xem `LICENSE`).
