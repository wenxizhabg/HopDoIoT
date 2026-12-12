# Tủ đồ thông minh 3 ngăn

Hệ thống quản lý tủ giữ đồ tự động 3 ngăn sử dụng kiến trúc hai vi điều khiển **ESP32-C3** phân tách độc lập giữa **Khối điều khiển trung tâm** và **Khối giao diện và chấp hành**, giao tiếp một chiều qua UART.

## 1. Kiến trúc phần cứng

* **ESP32-C3 Trái (Khối điều khiển trung tâm) đọc đầu vào:**

  * Đầu đọc thẻ RFID/NFC PN532 (I2C: SDA `IO2`, SCL `IO3`).

  * Rotary Encoder có nút nhấn (CLK `IO10`, DT `IO1`, SW `IO0`) để điều hướng giao diện.

  * 3 công tắc hành trình (`IO7`, `IO6`, `IO5`) giám sát trạng thái đóng/mở của 3 ngăn tủ.

  * Tín hiệu (`IO4`) giám sát nguồn điện lưới để phát hiện mất điện và chuyển sang chạy pin.

* **ESP32-C3 Phải (Khối giao diện và chấp hành) xuất đầu ra:**

  * Hiển thị giao diện người dùng (UI), các biểu tượng trạng thái và mã QR lên màn hình TFT 2.8 inch 320×240 (SPI: SCK `IO4`, MOSI `IO6`, CS `IO7`, DC `IO5`, RST `IO3`, BL `IO2`).

  * Điều khiển 3 động cơ Servo (`IO0`, `IO1`, `IO10`) đóng/mở chốt khóa cho 3 ngăn tủ.

* **Giao tiếp giữa hai vi điều khiển (Khối điều khiển trung tâm** $\rightarrow$ **Khối giao diện và chấp hành):**

  * Truyền dữ liệu một chiều qua UART (TX `IO21` nối sang RX `IO20`) để đồng bộ trạng thái màn hình, vị trí con trỏ điều hướng, góc đóng/mở của 3 servo, trạng thái ngủ sâu (Deep Sleep) và dùng chính đường truyền này để đánh thức khối giao diện khi hệ thống hoạt động trở lại.

## 2. Luồng thao tác người dùng (User Stories)

### A. Người dùng phổ thông (Sử dụng thẻ RFID/NFC)

* **Gửi đồ (Thẻ chưa đăng ký ngăn):**

  1. Tại màn hình chờ, người dùng chạm thẻ RFID/NFC vào đầu đọc.

  2. Hệ thống tự động tìm ngăn trống và gợi ý trên màn hình.

  3. Người dùng xoay/nhấn encoder chọn **Nhận ngăn** $\rightarrow$ Servo mở chốt khóa, màn hình đếm ngược 5 giây chờ mở cửa.

  4. Người dùng mở cửa cất đồ rồi đóng cửa lại $\rightarrow$ Hệ thống xác nhận gắn thẻ với ngăn đó và tự động khóa chốt sau 1 giây cửa đóng ổn định. *(Nếu hết 5 giây không mở cửa hoặc bấm Quay lại, hệ thống hủy thao tác và khóa lại).*

* **Lấy đồ tạm thời hoặc Trả ngăn (Thẻ đã giữ ngăn):**

  1. Tại màn hình chờ, người dùng chạm thẻ đang giữ ngăn vào đầu đọc.

  2. Màn hình hiển thị 2 tùy chọn:

     * **Lấy tạm:** Mở khóa để lấy/thêm đồ rồi đóng cửa lại; quyền sở hữu ngăn của thẻ vẫn được giữ nguyên.

     * **Trả ngăn:** Mở khóa để lấy toàn bộ đồ rồi đóng cửa lại; hệ thống xóa liên kết thẻ và trả ngăn về trạng thái trống.

### B. Quản trị viên (Cấu hình & Quản lý tủ)

* **Cấu hình mạng & Đồng bộ thời gian:**

  1. Tại màn hình chờ, nhấn nút **Quản trị**. Nếu tủ chưa có giờ chuẩn từ internet, hệ thống tự động mở màn hình **Mã QR cấp Wi-Fi (BLE Provisioning)**.

  2. Quản trị viên dùng điện thoại quét mã QR để gửi thông tin Wi-Fi; tủ tự kết nối mạng và đồng bộ giờ thực qua SNTP.

* **Đăng nhập & Thao tác quản trị:**

  1. Nhập mã PIN 6 chữ số bằng cách xoay và nhấn encoder (mặc định `000000` khi chưa thiết lập bảo mật, hoặc mã 6 số từ ứng dụng Google Authenticator/TOTP). Nhập sai 3 lần liên tiếp sẽ bị khóa tạm thời (nhân đôi thời gian sau mỗi lần khóa).

  2. Trong **Menu Quản trị**, quản trị viên có thể:

     * **Quản lý ngăn:** Xem trạng thái từng ngăn, ra lệnh **Mở ngăn** khẩn cấp hoặc **Thu hồi** quyền giữ ngăn của người dùng.

     * **Cài đặt:** Đổi mạng Wi-Fi mới hoặc tạo khóa bảo mật TOTP mới (quét mã QR vào app xác thực và nhập lại mã 6 số để kích hoạt).

     * Truy cập địa chỉ IP của tủ trên trình duyệt web (đăng nhập bằng mã TOTP) để giám sát và mở/thu hồi ngăn từ xa.

### C. Vận hành khi mất điện lưới

* Khi mất điện lưới, hệ thống tự động chuyển sang nguồn pin dự phòng và tạm khóa các thao tác mở ngăn (do servo dùng nguồn điện lưới).

* Nếu không có thao tác người dùng trong 30 giây và tất cả cửa đều đang đóng, Khối điều khiển trung tâm lưu toàn bộ trạng thái, báo Khối giao diện và chấp hành đi ngủ và đưa cả hệ thống vào chế độ **Deep Sleep.** Tự động thức dậy khi có điện lưới trở lại hoặc khi người dùng nhấn nút encoder.