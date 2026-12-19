# Hướng dẫn sử dụng tủ đồ 3 ngăn

Tủ có 3 ngăn, mỗi ngăn có khóa riêng. Người dùng chạm thẻ RFID/NFC để nhận một ngăn trống, cất đồ, rồi chạm lại đúng thẻ đó để lấy đồ. Quản trị viên nhập mã 6 số để mở hoặc thu hồi ngăn, đổi mã, đổi Wi-Fi, trực tiếp trên tủ hoặc qua trang web.

---

## 1. Làm quen với tủ

### 1.1. Bộ điều khiển

Tủ chỉ có **một núm xoay** (encoder có nút nhấn) và **một đầu đọc thẻ**.

| Thao tác | Tác dụng |
|---|---|
| Xoay phải / trái | Di chuyển con trỏ sang nút kế tiếp / nút trước. Con trỏ đi vòng. |
| Nhấn núm | Chọn nút đang được tô xanh. |
| Nhấn **giữ** núm rồi xoay | Chỉ ở màn nhập mã: đổi số của ô đang chọn (0 → 9). Thả núm là chốt số. |
| Chạm thẻ vào đầu đọc | Chỉ có tác dụng ở màn chính. |

### 1.2. Bố cục màn hình

```
+--------------------------------------------------------+
| [nguồn]        09:30  18/12/2026              [Wi-Fi]  |  <- thanh trạng thái
+--------------------------------------------------------+
|                                         |  1 [▣][🔒]  |
|        TIÊU ĐỀ                          |              |
|        dòng mô tả / đếm ngược           |  2 [▣][🔒]  |
|                                         |              |
|        › tên nút đang chọn              |  3 [▣][🔒]  |
|                                                        |
|   [ nút trái ]     [ nút giữa ]     [ nút phải ]       |
+--------------------------------------------------------+
```

- **Nút trái** luôn là *Quay lại* (nếu màn có nút).
- Dòng **› ...** cho biết nút đang chọn làm gì.
- Nút **xám** là nút đang bị khóa, không chọn được.

### 1.3. Ý nghĩa các biểu tượng

**Thanh trạng thái**

| Biểu tượng | Ý nghĩa |
|---|---|
| Pin có tia sét | Đang có điện lưới (adapter). |
| Pin đầy, không tia sét | Mất điện lưới, tủ đang chạy pin. |
| Wi-Fi đầy | Có mạng và giờ đã được đồng bộ từ Internet. |
| Wi-Fi có dấu **?** | Có Wi-Fi nhưng chưa lấy được giờ, hoặc đã hơn 70 giây chưa lấy được giờ. |
| Wi-Fi gạch chéo | Không có Wi-Fi. |
| `--:--` | Tủ chưa có giờ (mới cấp điện, chưa lên mạng). |

**Cột 3 ngăn (bên phải)**

| Thành phần | Trạng thái |
|---|---|
| Màu ô **xám** | Ngăn trống. |
| Màu ô **hồng** | Ngăn đã có chủ (đã gán cho một thẻ). |
| Màu ô **xanh** | Ngăn đang được nói tới trên màn hiện tại. |
| Thư mục đóng / mở | Cửa ngăn đang đóng / đang mở (theo công tắc hành trình). |
| Ổ khóa đóng / mở | Chốt servo đang khóa / đang mở khóa. |

---

## 2. Người gửi đồ

### US-01. Gửi đồ vào ngăn trống

> *Là người gửi đồ, tôi muốn chạm thẻ để nhận một ngăn trống và cất đồ, để chỉ thẻ của tôi mới mở lại được ngăn đó.*

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Chạm thẻ (thẻ chưa giữ ngăn nào) ở màn chính | **"Thẻ chưa đăng ký"** — "Vui lòng nhận ngăn k trong N giây". Ô ngăn k tô xanh. | 15 s để chọn |
| 2 | Xoay tới **Nhận ngăn** rồi nhấn | Servo mở khóa ngăn k. **"Ngăn k đã mở khóa"** — "Vui lòng mở cửa trong N giây". | 15 s để mở cửa |
| 3 | Mở cửa | **"Cửa ngăn k đang mở"** — "Vui lòng đóng cửa sau khi xong". | Không giới hạn |
| 4 | Cất đồ, đóng cửa | Thẻ được gán làm chủ ngăn k. **"Đã khóa ngăn k"** — "Ngăn k đã được gán cho thẻ này". | 3 s |
| 5 | — | Hết 3 s, cửa vẫn đóng → servo khóa, về màn chính. Ô ngăn k chuyển màu hồng. | |

**Điều kiện thành công**

- Thẻ chỉ được gán **khi cửa đã mở rồi đóng lại**. Mở khóa mà không mở cửa thì thẻ không được gán.

**Trường hợp khác**

- **Tủ đầy:** bước 1 hiện **"Tủ đã hết ngăn"** trong 3 s rồi về màn chính.
- **Đổi ý ở bước 1:** chọn **Quay lại**, hoặc để hết 15 s. Tủ về màn chính, không mở gì.
- **Đổi ý ở bước 2:** chọn **Quay lại**. Ngăn khóa lại ngay, thẻ không được gán.
- **Không mở cửa trong 15 s ở bước 2:** tủ tự khóa lại và báo **"Đã khóa lại ngăn k"** — "Cửa không được mở trong thời gian chờ".
- **Mở lại cửa trong 3 s ở bước 4:** tủ chưa khóa. Nó chờ cửa đóng lại và đứng yên đủ 3 s mới khóa.

### US-02. Lấy đồ nhưng vẫn giữ ngăn (Mở tạm)

> *Là người đang giữ ngăn, tôi muốn mở ngăn để lấy bớt hoặc thêm đồ mà vẫn giữ ngăn cho lần sau.*

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Chạm thẻ đang giữ ngăn | **"Ngăn k"** — "Mở tạm: giữ ngăn / Trả ngăn: kết thúc sử dụng". | 15 s để chọn |
| 2 | Chọn **Mở tạm** (nút giữa) | **"Ngăn k đã mở khóa"**. | 15 s để mở cửa |
| 3 | Mở cửa, lấy/thêm đồ, đóng cửa | **"Đã khóa ngăn k"** — "Ngăn vẫn được giữ cho thẻ này". | 3 s |
| 4 | — | Khóa, về màn chính. Ngăn vẫn thuộc thẻ này. | |

### US-03. Lấy hết đồ và trả ngăn

> *Là người đang giữ ngăn, tôi muốn lấy hết đồ và trả ngăn để người khác dùng.*

Các bước giống US-02, nhưng ở bước 2 chọn **Trả ngăn** (nút phải).

- Đóng cửa xong, tủ báo **"Đã trả ngăn k"** — "Cảm ơn quý khách".
- Ngăn trở về trống, ô chuyển màu xám.

> **Lưu ý:** ngăn chỉ được trả khi cửa **đã mở rồi đóng lại**. Chọn Trả ngăn rồi để hết giờ mà không mở cửa thì ngăn vẫn thuộc thẻ đó.

### Lưu ý chung cho người gửi đồ

- **Nhấc thẻ ra sau khi chạm.** Tủ đọc thẻ khoảng 0,5 s một lần. Nếu để thẻ nằm yên trên đầu đọc, khi tủ quay về màn chính nó sẽ đọc lại thẻ và mở lại màn của thẻ.
- **Mỗi thẻ chỉ giữ một ngăn.** Thẻ đã giữ ngăn luôn vào màn Mở tạm / Trả ngăn, không nhận thêm ngăn mới.
- **Đếm ngược được làm mới khi có thao tác.** Mỗi lần xoay núm, hoặc có cửa bất kỳ đóng/mở, thời gian chờ của màn đang hiện được đếm lại từ đầu.

---

## 3. Quản trị viên trên tủ

### 3.1. Bản đồ màn quản trị

```
MÀN CHÍNH ──[Quản trị]──> NHẬP MÃ ──(mã đúng)──> QUẢN TRỊ
                                                   ├─[Quản lý ngăn]──> CHỌN NGĂN ──> QUẢN LÝ NGĂN
                                                   │                                  ├─[Mở ngăn]
                                                   │                                  └─[Thu hồi]
                                                   └─[Cấu hình]──> CẤU HÌNH
                                                                     ├─[Mã PIN mới]──> QR mã mới ──> Xác nhận mã mới
                                                                     └─[Wi-Fi mới]───> QR cấp Wi-Fi
```

- **Quay lại** đi lên một cấp.
- Từ màn **QUẢN TRỊ**, Quay lại về màn chính.

### US-04. Đăng nhập quản trị

> *Là quản trị viên, tôi muốn nhập mã 6 số trên tủ để vào các chức năng quản trị.*

**Điều kiện trước:** tủ phải có Wi-Fi và đã lấy được giờ (biểu tượng **Wi-Fi đầy**). Nếu chưa, nút **Quản trị** sẽ mở màn cấp Wi-Fi (US-08) thay vì màn nhập mã.

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Ở màn chính, nhấn núm (nút Quản trị là nút duy nhất) | **"Nhập mã quản trị"** với 6 ô `_ _ _ _ _ _`. | 30 s không thao tác thì về màn chính |
| 2 | Xoay tới ô 1. **Nhấn giữ** núm, xoay để chọn số, **thả** núm để chốt | Ô đang sửa hiện số thật, ô đã nhập hiện `*`. | |
| 3 | Lặp lại cho đủ 6 ô | | |
| 4 | Xoay tới **Xác nhận** (nút phải) rồi nhấn | Mã đúng → màn **"Quản trị"**. Mã sai → **"Sai mã quản trị"** 3 s rồi về màn chính. | |

**Mã quản trị là gì**

- Khi chưa tạo mã riêng, mã là **000000**.
- Sau khi tạo mã (US-07), mã là **mã 6 số đang hiện trên ứng dụng xác thực** (Google Authenticator hoặc tương đương). Mã này đổi mỗi 30 giây. Tủ chấp nhận cả mã của 30 giây trước và 30 giây sau để bù đồng hồ lệch và thời gian gõ.

**Lưu ý khi nhập mã**

- Xác nhận khi **chưa nhập đủ 6 ô** thì tủ không làm gì.
- Màn **QUẢN TRỊ** hiện địa chỉ trang web, ví dụ `192.168.1.25/quantri`, khi tủ có IP.

### US-05. Mở một ngăn bất kỳ

> *Là quản trị viên, tôi muốn mở một ngăn mà không cần thẻ của chủ ngăn (ví dụ người dùng mất thẻ).*

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Quản trị → **Quản lý ngăn** | **"Chọn ngăn"**. Con trỏ đứng ở ô ngăn 1 trong cột bên phải. | 15 s |
| 2 | Xoay chọn ngăn, nhấn | **"Ngăn k"** — "Có chủ" / "Đang trống". | 15 s |
| 3 | Chọn **Mở ngăn** (nút giữa) | **"Ngăn k đã mở khóa"**. | 15 s để mở cửa |
| 4 | Mở cửa → đóng cửa | **"Đã khóa ngăn k"** — "Chủ ngăn giữ nguyên". | 3 s |
| 5 | — | Khóa, quay về màn **Quản trị**. | |

- Mở ngăn **không đổi chủ ngăn**. Muốn làm trống ngăn thì dùng Thu hồi (US-06).
- Chọn **Quay lại** ở bước 3, hoặc để hết giờ, thì ngăn khóa lại và quay về màn Quản trị.

### US-06. Thu hồi ngăn

> *Là quản trị viên, tôi muốn xóa liên kết giữa ngăn và thẻ (ví dụ thẻ bị mất) để ngăn trống trở lại.*

Quản trị → Quản lý ngăn → chọn ngăn → **Thu hồi** (nút phải).

- Tủ báo **"Đã thu hồi ngăn k"** — "Ngăn k đã trống" trong 3 s, rồi về màn Quản trị.
- Thu hồi **không mở khóa**. Đồ bên trong vẫn nằm trong ngăn đã khóa. Nếu cần lấy đồ ra, dùng Mở ngăn (US-05) trước hoặc sau khi thu hồi.

### US-07. Tạo mã quản trị mới (TOTP)

> *Là quản trị viên, tôi muốn thay mã 000000 bằng mã thay đổi theo thời gian trên điện thoại.*

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Quản trị → **Cấu hình** → **Mã PIN mới** | Màn QR: "Quét bằng ứng dụng xác thực, sau đó nhập mã". | 180 s |
| 2 | Mở ứng dụng xác thực, quét QR | Ứng dụng thêm mục **TuDo (quantri)** và bắt đầu hiện mã 6 số. | |
| 3 | Chọn **Tiếp tục** (nút giữa) | **"Xác nhận mã mới"** với 6 ô trống. | 30 s |
| 4 | Nhập mã đang hiện trên ứng dụng rồi chọn Xác nhận | Mã khớp → **"Đã lưu mã mới"** — "Dùng mã trên ứng dụng cho lần sau". Về màn Cấu hình. | 3 s |

**Thời điểm mã mới có hiệu lực**

- Mã mới **chỉ được lưu khi xác nhận đúng ở bước 4**.
- Nếu nhập sai, 6 ô được xóa trắng để nhập lại.
- Nếu chọn Quay lại hoặc hết giờ, mã cũ vẫn giữ nguyên.

**Lưu ý**

- Mỗi lần vào "Mã PIN mới" tủ sinh một khóa mới. Mục cũ trên ứng dụng sẽ không còn dùng được sau khi lưu mã mới. Nên xóa mục cũ khỏi ứng dụng để tránh nhầm.

### US-08. Kết nối / đổi Wi-Fi cho tủ

> *Là quản trị viên, tôi muốn cho tủ vào mạng Wi-Fi để tủ có giờ chuẩn và mở được trang web quản trị.*

Có hai lối vào:

- **Lần đầu, hoặc tủ đang mất mạng / mất giờ:** ở màn chính, nhấn **Quản trị**. Màn QR cấp Wi-Fi mở luôn, không cần mã.
- **Đổi sang mạng khác:** Quản trị → **Cấu hình** → **Wi-Fi mới**.

| # | Người dùng | Tủ hiển thị / làm gì | Thời gian |
|---|---|---|---|
| 1 | Mở màn QR cấp Wi-Fi | Hiện QR — "Quét bằng ứng dụng ESP BLE Provisioning". Tủ bật Bluetooth tên **Tu Do IoT**. | 180 s |
| 2 | Mở ứng dụng **ESP BLE Provisioning** trên điện thoại, chọn quét QR, quét mã trên tủ | "**Điện thoại đã kết nối, hãy chọn Wi-Fi**". Mã bảo mật đã nằm trong QR. Quét nhầm QR cũ thì hiện "Sai mã QR, hãy quét lại". | Đếm lại 180 s |
| 3 | Chọn mạng Wi-Fi (2,4 GHz), nhập mật khẩu, gửi | "**Đang vào Wi-Fi…**". Tủ thử kết nối, tối đa 3 lần. | Vài giây |
| 4a | Ứng dụng hiện kết nối thành công rồi tự ngắt Bluetooth | Trong lúc chờ ứng dụng: "Đã vào Wi-Fi, chờ điện thoại xác nhận". Khi ứng dụng ngắt (hoặc sau tối đa 15 s): **"Đã kết nối Wi-Fi"** — "Đồng hồ sẽ tự cập nhật". Sau 3 s tủ tắt Bluetooth và quay về nơi đã vào (màn chính hoặc màn Cấu hình). | ≤ 15 s + 3 s |
| 4b | — | Thất bại: màn QR hiện "**Sai mật khẩu, hãy gửi lại**" hoặc "**Không thấy mạng, hãy gửi lại**". Gửi lại từ điện thoại, không cần quét lại QR. | |
| — | Điện thoại tự ngắt Bluetooth giữa chừng | "**Điện thoại đã ngắt, hãy quét lại QR**". Bluetooth của tủ vẫn bật, QR trên màn vẫn dùng được. | |

**Lưu ý**

- **Wi-Fi chỉ được lưu sau khi tủ lấy được giờ qua mạng đó**, thường vài giây sau bước 4a. Mạng vào được nhưng không ra được Internet sẽ không được lưu.
- **Bỏ dở hoặc thất bại thì giữ mạng cũ.** Chọn Quay lại hoặc hết 180 s thì tủ tắt Bluetooth và quay lại mạng cũ (nếu có). Mỗi bước điện thoại làm thì 180 s đếm lại từ đầu. Hết giờ luôn về màn chính.
- **Chỉ dùng mạng 2,4 GHz.** ESP32-C3 không hỗ trợ Wi-Fi 5 GHz.
- **Mỗi lần mở màn QR, mã QR là mới.** QR chụp từ lần trước không dùng lại được.

### Thời gian chờ của nhánh quản trị

| Màn | Không thao tác trong | Thì về |
|---|---|---|
| Nhập mã | 30 s | Màn chính |
| Quản trị | 15 s | Màn chính |
| Chọn ngăn, Quản lý ngăn, Cấu hình | 15 s | Màn Quản trị |
| QR mã mới | 180 s | Màn Quản trị |
| Xác nhận mã mới | 30 s | Màn Quản trị |
| QR cấp Wi-Fi | 180 s | Màn chính |

---

## 4. Quản trị viên qua trang web

### US-09. Quản lý ngăn từ xa

> *Là quản trị viên, tôi muốn xem tình trạng các ngăn (thẻ nào giữ, nhận lúc nào) và mở / thu hồi ngăn từ trình duyệt.*

**Điều kiện trước**

- Máy tính hoặc điện thoại cùng mạng Wi-Fi với tủ.
- Tủ đang ở **màn chính**, tức không có ai đang dùng.

| # | Người dùng | Trang web | Trên tủ |
|---|---|---|---|
| 1 | Mở `http://<IP của tủ>/quantri` (IP xem ở màn Quản trị trên tủ) | Màn **Nhập mã quản trị**, 6 ô. | |
| 2 | Gõ mã 6 số (giống mã trên tủ), nhấn nút xác nhận | Vào màn **Quản lý ngăn**: 3 thẻ ngăn. | **"Đang quản trị qua web"** — "Tủ tạm ngưng sử dụng / Tự thoát sau N giây". Tủ không nhận thẻ, không nhận núm xoay. |
| 3 | Xem thông tin | Mỗi ngăn: UID thẻ, giờ nhận ngăn, cửa đóng/mở, khóa/mở khóa. | |
| 4a | Nhấn **Mở ngăn** | "Ngăn k đã mở khóa — Mở cửa trong N giây". | Đi theo luồng mở ngăn như US-05. Đóng cửa xong thì khóa và quay về màn "Đang quản trị qua web". |
| 4b | Nhấn **Thu hồi** | Ngăn chuyển sang "Đang trống". | Ngăn trống, không mở khóa. |
| 5 | Nhấn **Quay lại** (mũi tên) ở màn Quản lý ngăn | Đăng xuất, quay về màn nhập mã. | Về màn chính, dùng bình thường. |

**Thời gian và giới hạn**

- **Tự đăng xuất sau 30 s không có lệnh.** Chỉ Mở ngăn / Thu hồi mới tính là lệnh. Để trang mở và chỉ xem thì không tính. Trang luôn hiện "Tự đăng xuất sau N giây không thao tác".
- **Mã sai** thì phải **chờ 5 s** mới được thử lại.
- **Tủ đang có người dùng** (không ở màn chính): trang báo "Tủ đang có người dùng" và không cho đăng nhập.
- **Một phiên tại một thời điểm.** Khi đã có người đăng nhập web, tủ không còn ở màn chính, nên trình duyệt khác cũng nhận "Tủ đang có người dùng".
- **Nút trên web bị tắt** khi đang chờ mở cửa hoặc cửa đang mở. Mở ngăn cũng bị tắt khi tủ chạy pin.
- **Nút Quay lại đổi tác dụng theo màn:**
  - Đang chờ mở cửa: "Hủy, khóa lại ngăn k".
  - Cửa đang mở: bị tắt, gợi ý "Chờ cửa đóng".
  - Màn Quản lý ngăn: "Đăng xuất".
- **Trang tự cập nhật** mỗi 0,5 s. Cửa đóng/mở hay khóa thay đổi trên tủ thì trang hiện ngay.

### Trang log

- `http://<IP của tủ>/log` hiện các dòng log của ESP chính theo thời gian thực. Dùng để theo dõi khi chạy thử hoặc demo.
- Trang này **không cần đăng nhập**. Log không ghi số mã đang nhập và không ghi khóa TOTP.

---

## 5. Khi mất điện lưới (chạy pin)

### US-10. Tủ vẫn nhận diện thẻ khi mất điện

> *Là người dùng, khi mất điện tôi vẫn muốn biết thẻ mình đang giữ ngăn nào, dù chưa mở được ngăn.*

**Lúc mất điện lưới**

- Biểu tượng nguồn chuyển sang pin.
- Màn chính hiện "**Đang mất điện** / **Tạm ngưng mở ngăn**".

**Vẫn dùng được**

- Chạm thẻ: tủ vẫn hiện thẻ đã giữ ngăn nào, hoặc còn ngăn trống không.
- Thu hồi ngăn (trên tủ và trên web).
- Đăng nhập quản trị, cấu hình mã PIN và Wi-Fi.

**Bị tắt**

- Các nút cần servo: **Nhận ngăn, Mở tạm, Trả ngăn, Mở ngăn** (trên web cũng vậy). Màn chọn nút sẽ ghi "Chưa nhận ngăn được" / "Tạm ngưng mở ngăn".

### US-11. Tủ ngủ để tiết kiệm pin

| Điều kiện | Kết quả |
|---|---|
| Chạy pin **và** đang ở màn chính **và** **30 s** không có thao tác (xoay, nhấn, chạm thẻ, đóng/mở cửa) | Cả hai ESP vào ngủ sâu, màn hình tắt, servo nhả. |
| Đang ngủ, **nhấn hoặc xoay núm** | Tủ thức dậy, khởi động lại vài giây, giữ nguyên chủ các ngăn. |
| Đang ngủ, **có điện lưới trở lại** | Tủ tự thức dậy. |

> **Lưu ý:** khi tủ đang ngủ, **chạm thẻ không đánh thức được tủ**. Phải nhấn hoặc xoay núm trước.

- Tủ không bao giờ ngủ giữa một thao tác. Mọi màn khác đều tự hết giờ về màn chính trước.
- Sau khi thức, tủ tự kết nối lại Wi-Fi đã lưu và lấy lại giờ.

---

## 6. Dữ liệu được giữ đến khi nào

Tủ không ghi dữ liệu ra bộ nhớ flash. Mọi thứ nằm trong bộ nhớ RTC, nên được giữ qua giấc ngủ nhưng **mất khi cắt hẳn nguồn** (mất điện lưới và hết pin, hoặc rút cả hai).

| Dữ liệu | Khởi động lại do ngủ sâu | Cắt hẳn nguồn |
|---|---|---|
| Ngăn nào thuộc thẻ nào, giờ nhận ngăn | Giữ | **Mất**: mọi ngăn thành trống |
| Mã quản trị TOTP | Giữ | **Mất**: mã trở về 000000 |
| Wi-Fi đã lưu | Giữ | **Mất**: phải cấp Wi-Fi lại (US-08) |
| Giờ | Giữ | **Mất**: hiện `--:--` đến khi lên mạng |

---

## 7. Các mốc thời gian

| Việc | Thời gian |
|---|---|
| Chọn nút ở màn Ngăn mới / Thẻ đã đăng ký / Quản trị / Chọn ngăn / Quản lý ngăn / Cấu hình | 15 s |
| Mở cửa sau khi ngăn được mở khóa | 15 s |
| Cửa đang mở | Không giới hạn |
| Hiện thông báo; cửa phải đóng yên trong thời gian này mới khóa | 3 s |
| Nhập mã (trên tủ) | 30 s |
| Màn QR (mã mới, cấp Wi-Fi) | 180 s |
| Tự đăng xuất web khi không có lệnh | 30 s |
| Chờ sau khi nhập sai mã trên web | 5 s |
| Màn hình giảm sáng từ 50% còn 20% khi không có thao tác | 60 s |
| Chạy pin, đứng yên ở màn chính thì ngủ | 30 s |
| Ngăn đang mở lúc tủ khởi động: cửa đóng yên thì tự khóa | 3 s |
| Mất Wi-Fi: thử kết nối lại | mỗi 5 s |
| Hỏi giờ Internet | mỗi 60 s |
| Biểu tượng Wi-Fi chuyển sang dấu ? khi không lấy được giờ | sau 70 s từ lần lấy giờ gần nhất |
| Mã TOTP đổi | mỗi 30 s (tủ chấp nhận lệch ±30 s) |
| Đầu đọc quét thẻ (chỉ ở màn chính) | khoảng 0,5 s một lần |
| Các servo đổi trạng thái lần lượt | cách nhau 250 ms |

**Thời gian chờ được đếm lại từ đầu khi:**

- xoay núm;
- bất kỳ cửa nào đóng hoặc mở;
- chuyển sang màn mới.

---

## 8. Xử lý tình huống

| Hiện tượng | Nguyên nhân | Cách xử lý |
|---|---|---|
| Nhấn Quản trị nhưng ra màn QR Wi-Fi | Tủ chưa có mạng hoặc chưa có giờ. Mã TOTP cần giờ đúng nên tủ yêu cầu mạng trước. | Cấp Wi-Fi (US-08), chờ biểu tượng Wi-Fi đầy rồi nhấn Quản trị lại. |
| Mã đúng trên ứng dụng nhưng tủ báo sai | Giờ của điện thoại lệch quá 30 s, hoặc ứng dụng đang hiện mã của khóa cũ. | Bật giờ tự động trên điện thoại; dùng đúng mục TuDo mới nhất. |
| Lần đầu gửi Wi-Fi báo sai mật khẩu dù đúng | Bluetooth và Wi-Fi dùng chung ăng-ten, bắt tay Wi-Fi có thể quá giờ. | Gửi lại từ ứng dụng. |
| Tủ không nhận thẻ | Tủ không ở màn chính, đang quản trị qua web, hoặc đang ngủ. | Chờ về màn chính / đăng xuất web / nhấn núm để đánh thức. |
| Màn hình tối, chạm thẻ không phản ứng | Tủ đang ngủ do chạy pin. | Nhấn hoặc xoay núm. |
| Web báo "Tủ đang có người dùng" | Tủ không ở màn chính. | Chờ người dùng xong (tối đa khoảng 15 s nếu bỏ dở). |
| Thông báo trên tủ không tự tắt | Cửa của ngăn vừa thao tác vẫn đang mở. | Đóng cửa. Tủ khóa sau 3 s cửa đóng yên. |
| Mọi ngăn thành trống, giờ `--:--`, mã về 000000 | Tủ đã bị cắt hẳn nguồn. | Cấp lại Wi-Fi, tạo lại mã; người dùng nhận lại ngăn. |
