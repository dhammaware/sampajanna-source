# Ghi chú cho Claude khi làm việc trên kho Sampajañña

Kho CÔNG KHAI. Không ghi tên người hay thông tin cá nhân ở bất cứ đâu trong kho, trừ dòng "Copyright © 2026 Devamanussānaṃ".

- Trao đổi tiếng Việt, gọi "Sư", xưng "con".
- Kế hoạch đã duyệt (03/12/2026): Claude Doc "Ứng dụng giám sát máy cho Hub: kế hoạch"; nhật ký ở kho `dhammaware/docs`.
- Nhánh `sampajanna/<tk>-…`; commit có dòng `Tài-khoản: tkN`; tác giả `DhammaWare <dev@dhammaware.org>`. Không đẩy thẳng lên `main`, không force push. PR gắn `cho-su-duyet`; Sư gộp.
- Làm Windows và macOS cùng lúc. Giao diện sáng và tối theo phong cách giao diện DhammaWare 1.0; mọi thay đổi giao diện vẽ mẫu, Sư duyệt rồi mới sửa mã.
- Không tự đặt số bản dựng, số phát hành.
- Riêng tư: không thêm kết nối mạng nào ngoài kiểm bản mới; đổi cách xử lý thông tin thì sửa trang Chính sách trên dhammaware.org trước.

## Dựng tự động (Tổng Biên tập dặn 03/12/2026, nhắc lần hai)
CI chỉ dựng hệ có tệp liên quan đổi, và không dựng lại mã nguồn đã dựng xong (`tools/ci/pham_vi.py`, job `pham-vi` trong `build.yml`, `installer.yml`). Không chọn hệ bằng tay; dựng thừa hay thiếu thì sửa bảng đường dẫn trong `pham_vi.py`. Ô `tat_ca` chỉ dùng khi Sư bảo. Quy tắc chung: docs `luat/dung-ban-tu-dong.md`.

## Ngân sách tài nguyên (Sư đặt 07/12/2026: ứng dụng phải "vô hình")
- "Ứng dụng không được làm hao phí tài nguyên nhiều hơn giá trị mà nó bảo vệ."
- Bản Chuẩn: nhàn rỗi dưới 0,3% CPU, RAM 30–80 MB, đọc ghi đĩa gần 0, không thăm dò dày. Lite: 15–30 MB, dưới 0,1%. Bản có AI phân tích: 80–200 MB.
- Chế độ Tối ưu (chỉ khi người dùng bấm): CPU 2–10%, RAM tăng tạm 100–200 MB; xong phải trả về mức nền. Không chạy nền liên tục tốn hơn phần nó giải phóng.
- Mọi hoạt ảnh, hẹn giờ, đồ thị mới phải dừng khi cửa sổ ẩn; không dựng lại giao diện hay đọc tệp ở mỗi lần đọc số. Đo CPU và RAM (nền và đang mở) trước khi gộp, ghi số đo vào PR.
