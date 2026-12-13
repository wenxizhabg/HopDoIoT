# Khối điều khiển trung tâm (ESP chính)

Firmware ESP-IDF cho ESP32-C3 chính: đọc toàn bộ đầu vào, chạy logic tủ và gửi trạng thái sang Khối giao diện và chấp hành qua UART. Tổng quan hệ thống, phần cứng và luồng thao tác người dùng: xem [README chung](../README.md).

## Ý tưởng

Phần mềm chia thành **3 khối**: Đầu vào → Xử lý → Đầu ra. Mỗi nguồn đầu vào chạy độc lập (một task FreeRTOS hoặc một ngắt), không gọi hàm của nhau và không dùng chung biến. Các khối chỉ trao đổi với nhau qua **hàng đợi (queue)**:

```
 ĐẦU VÀO                              XỬ LÝ                     ĐẦU RA
[Ngắt encoder]   ─ XOAY ──────┐
[Task nút]       ─ NHAN ──────┤
[Task cửa]       ─ CUA_MO/DONG┼─> hàng đợi ─> [Task FSM] ─> hàng đợi ─> [Task UART] ─> Khối giao diện
[Task thẻ PN532] ─ THE ───────┘   sự kiện                  trạng thái
```

* **Sự kiện** (`SuKien { loai, giaTri }`): bản ghi "việc gì vừa xảy ra", ví dụ `{XOAY, +1}` là encoder vừa xoay sang phải một nấc (`-1` là sang trái), `{CUA_MO, 2}`. Mọi đầu vào đều gửi vào **cùng một hàng đợi sự kiện**; hàng đợi giữ đúng thứ tự xảy ra.

* **Task FSM**: nơi **duy nhất** giữ và sửa trạng thái hệ thống. Nhận từng sự kiện, chuyển màn hình, quyết định servo, rồi gửi trạng thái mới sang hàng đợi trạng thái.

* **Task UART**: gửi trạng thái sang Khối giao diện và chấp hành mỗi khi có bản mới, và gửi lặp lại mỗi 1 s.
