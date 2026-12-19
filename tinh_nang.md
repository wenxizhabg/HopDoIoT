# Tính năng nổi bật

**Chạm thẻ là nhận ngăn, chạm lại là lấy đồ.** Không cần chìa khóa, không cần ghi sổ. Quản trị viên quản lý tủ bằng một núm xoay ngay trên tủ, hoặc từ xa qua trình duyệt, đăng nhập bằng mã của Google Authenticator.

Phần cứng gồm hai ESP32-C3, đầu đọc thẻ NFC PN532, màn hình màu 320×240, 3 khóa servo, 3 công tắc cửa và nguồn pin dự phòng.

> - Cơ chế hai khối, giao tiếp, nguồn: [README](README.md).
> - Cách dùng từng bước, các mốc thời gian, xử lý tình huống: [Hướng dẫn sử dụng](huong_dan_su_dung.md).

---

### 1. Người dùng chỉ cần một tấm thẻ

- **Chạm thẻ:** tủ tự tìm ngăn trống. Người dùng mở cửa, cất đồ, đóng cửa là xong.
- **Chạm lại đúng thẻ đó:** chọn *Mở tạm* để lấy bớt đồ mà vẫn giữ ngăn, hoặc *Trả ngăn* để kết thúc.
- **Mỗi thẻ giữ một ngăn.** Tủ nhận diện thẻ bằng UID, nên dùng được các thẻ RFID/NFC 13,56 MHz phổ biến (MIFARE, NTAG), không cần ghi dữ liệu vào thẻ.

### 2. Tủ biết cửa đang thật sự đóng hay mở

Mỗi ngăn có một **công tắc hành trình** báo trạng thái thật của cửa. Tủ dựa vào trạng thái này để quyết định, không chỉ dựa vào nút người dùng bấm.

- **Thẻ chỉ được gán khi cửa đã mở rồi đóng lại.** Chọn "Nhận ngăn" nhưng không mở cửa thì ngăn không bị giữ oan.
- **Chỉ khóa khi cửa đã đóng yên 3 giây.** Tủ không khóa lúc cửa còn hé. Nếu người dùng mở lại cửa, tủ chờ lần đóng sau.
- **Mở khóa mà không ai mở cửa thì tự khóa lại.** Sau 15 giây tủ khóa và báo "Cửa không được mở trong thời gian chờ".
- **Khởi động lại lúc có cửa đang mở thì không khóa ngay.** Tủ để chốt mở và chờ cửa đóng mới khóa, tránh chốt kẹt vào cánh cửa.

### 3. Một núm xoay cho mọi thao tác

- **Xoay để chọn, nhấn để làm.** Nhập mã 6 số bằng cách nhấn giữ núm rồi xoay, thả ra là chốt số.
- **Mọi màn thao tác đều có đếm ngược.** Người dùng bỏ đi giữa chừng thì tủ tự quay về và khóa lại.
- **Đếm ngược được làm mới khi người dùng còn thao tác.** Xoay núm, mở hay đóng cửa đều đếm lại từ đầu, nên người đang thao tác không bị đuổi ra.
- **Cột bên phải luôn hiện 3 ngăn:** màu cho biết có chủ hay trống, biểu tượng cho biết cửa đóng/mở và chốt khóa/mở. Nhìn là biết tủ đang thế nào.
- **Giao diện thiết kế bằng EEZ Studio, vẽ bằng LVGL.** Có hiệu ứng chuyển màu, font tiếng Việt và mã QR vẽ ngay trên màn hình.

### 4. Mã quản trị thay đổi mỗi 30 giây (TOTP)

- Mã quản trị dùng chuẩn **TOTP** (RFC 6238), giống mã của ngân hàng và Google. Quản trị viên quét QR trên tủ bằng Google Authenticator, sau đó mỗi lần đăng nhập chỉ cần đọc mã trên điện thoại.
- **Khóa bí mật** được tạo bằng bộ sinh số ngẫu nhiên phần cứng của ESP32. Tủ **chỉ lưu khóa mới sau khi quản trị viên nhập đúng mã** do ứng dụng tạo ra, nên không có chuyện điện thoại và tủ lệch nhau rồi bị khóa ngoài.
- **Lộ một mã cũng không sao:** mã đó chỉ dùng được trong tối đa khoảng 1,5 phút.

### 5. Cấp Wi-Fi bằng điện thoại qua Bluetooth

- **Tủ không có bàn phím nhưng vẫn vào được Wi-Fi.** Tủ hiện một mã QR. Người dùng quét bằng ứng dụng *ESP BLE Provisioning*, chọn mạng, nhập mật khẩu, và điện thoại gửi thông tin Wi-Fi cho tủ qua Bluetooth.
- **Mỗi lần mở là một mã bảo mật mới, kênh Bluetooth được mã hóa** (Security 1). Mã nằm sẵn trong QR nên không phải gõ tay.
- **Màn QR hiện từng bước của điện thoại:** đã kết nối, đang vào Wi-Fi, sai mật khẩu, không thấy mạng, điện thoại đã ngắt. Mỗi bước làm 180 s đếm lại từ đầu.
- **Tủ chỉ báo "Đã kết nối Wi-Fi" sau khi ứng dụng đã nhận kết quả** (điện thoại ngắt Bluetooth, tối đa 15 s).
- **Mạng mới chỉ được lưu khi đã ra được Internet**, tức là đã lấy được giờ qua mạng đó. Nhập nhầm mạng hoặc bỏ dở thì tủ tự quay về mạng cũ.

### 6. Đồng hồ Internet và biểu tượng mạng 3 trạng thái

- **Tủ lấy giờ chuẩn qua SNTP mỗi phút**, từ 3 máy chủ dự phòng nhau, múi giờ Việt Nam.
- **Biểu tượng Wi-Fi có 3 trạng thái:** đủ (có mạng và có giờ), dấu **?** (có Wi-Fi nhưng không ra được Internet) và gạch chéo (mất Wi-Fi). Nhìn là phân biệt được lỗi router với lỗi đường truyền.
- **Giờ chuẩn là điều kiện để TOTP đúng.** Vì vậy nút Quản trị tự dẫn sang màn cấp Wi-Fi khi tủ chưa có giờ.

### 7. Quản trị từ xa qua trình duyệt

Mở `http://<IP của tủ>/quantri` trên máy tính hoặc điện thoại cùng mạng. IP hiện sẵn trên màn Quản trị của tủ.

- **Xem 3 ngăn theo thời gian thực:** UID thẻ đang giữ, giờ nhận ngăn, cửa đóng/mở, chốt khóa/mở. Trang cập nhật mỗi 0,5 giây.
- **Mở ngăn và thu hồi ngăn từ xa.** Đóng cửa trên tủ thì trang web cập nhật ngay.
- **Tại một thời điểm chỉ một nơi điều khiển.** Chỉ đăng nhập được khi tủ đang rảnh. Trong lúc quản trị qua web, tủ hiện "Đang quản trị qua web" và tạm ngưng nhận thẻ.
- **Bảo vệ:** đăng nhập bằng cùng mã TOTP, phiên dùng cookie ngẫu nhiên 128 bit, nhập sai phải chờ 5 giây, 30 giây không có lệnh thì tự đăng xuất.
- **Trang web nằm ngay trong firmware** (khoảng 12 KB, biểu tượng SVG, không tải gì từ Internet). Chỉ cần mạng nội bộ là chạy, giao diện cùng phong cách với màn hình của tủ.
- **Trang `/log` xem log của tủ qua Wi-Fi.** Gỡ lỗi khi tủ đã lắp kín mà không cần cắm cáp USB.

### 8. Mất điện vẫn chạy, rảnh thì ngủ

- **Tự phát hiện mất điện lưới và chuyển sang pin.** Tủ vẫn nhận thẻ và cho xem ngăn, nhưng tạm khóa các nút mở ngăn vì servo cần điện lưới. Màn hình ghi rõ "Đang mất điện, tạm ngưng mở ngăn".
- **Chạy pin và 30 giây không ai dùng thì cả hai ESP ngủ sâu.** Trước khi ngủ, tủ tắt màn hình, nhả servo, cho đầu đọc thẻ ngủ và giữ mức các chân để không rò dòng.
- **Thức dậy khi nhấn hoặc xoay núm, hoặc khi có điện lưới trở lại.** Chủ các ngăn, mã quản trị, Wi-Fi và đồng hồ được giữ trong RTC RAM qua giấc ngủ.
- **Mất điện vẫn chờ được khoảng 2,5 - 3 ngày** với pin 2000 mAh ở chế độ ngủ (đo được 23 mA).
- **Màn hình sáng 50%, tự giảm còn 20%** sau 60 giây không có thao tác.
- **Đầu đọc thẻ chỉ chạy ở màn chính.** Màn khác cho PN532 ngủ (PowerDown).

### 9. Hai ESP tách việc, servo an toàn

- **3 servo không bao giờ quay cùng lúc** mà lần lượt cách nhau 250 ms, để không sụt áp làm ESP khởi động lại.
- **ESP chính lo toàn bộ logic, ESP phụ chỉ vẽ và giữ khóa** theo gói trạng thái gửi mỗi 250 ms. Đổi giao diện không đụng tới logic.
- **Mất liên lạc với ESP chính thì ESP phụ nhả servo và đi ngủ.** Servo không bị giữ ở trạng thái cũ khi bên điều khiển đã không còn chạy.

---

## Ứng dụng

Mô hình này dùng được cho mọi nơi cần **giữ đồ tạm thời mà không có người trông**:

- **Trường học, thư viện, phòng thi:** gửi đồ bằng thẻ, không phải xin chìa khóa.
- **Phòng gym, hồ bơi, khu vui chơi:** gửi đồ bằng thẻ thành viên.
- **Tủ nhận hàng, tủ cho mượn thiết bị:** quản trị viên mở ngăn và thu hồi từ xa qua web.
- **Văn phòng dùng chỗ ngồi linh hoạt:** nhân viên nhận một ngăn theo ngày.

**Hướng mở rộng:**

- Đẩy trạng thái lên MQTT hoặc cloud để quản lý nhiều tủ trên một bảng điều khiển.
- Gửi thông báo khi cửa mở quá lâu.
- Lưu lịch sử gửi/lấy đồ.
- Thay thẻ bằng QR trên điện thoại.
