PN532: FRAME LỆNH VÀ CÁCH QUÉT
==============================
Code: pn532.c, pn532.h. Giao tiếp I2C 100 kHz, địa chỉ 0x24, SDA IO2, SCL IO3.

Tài liệu gốc: NXP UM0701-02 PN532 User Manual (PN532_Datasheet.pdf, cùng thư mục này).
Số mục và số trang ghi trong ngoặc là của tài liệu này.


1. FRAME THÔNG TIN (§6.2.1.1, tr. 28)
-------------------------------------

Mọi lệnh gửi tới PN532 và mọi phản hồi của nó đều có cùng một khung:

    00 | 00 FF | LEN | LCS | TFI | PD0 PD1 ... PDn | DCS | 00

    Byte       Tên               Ý nghĩa                       Cách tính
    ---------  ----------------  ----------------------------  ------------------------------------------
    00         Preamble          mở đầu                        cố định
    00 FF      Start code        đánh dấu bắt đầu frame        cố định
    LEN        Length            số byte từ TFI tới hết PDn    đếm
    LCS        Length checksum   kiểm tra LEN                  byte thấp của (LEN + LCS) = 00
                                                               => LCS = 0x100 - LEN
    TFI        Frame identifier  hướng truyền                  D4: ESP -> PN532, D5: PN532 -> ESP
    PD0        Command code      mã lệnh                       phản hồi dùng mã (lệnh + 1)
    PD1..PDn   Packet data       tham số / dữ liệu trả về
    DCS        Data checksum     kiểm tra TFI..PDn             byte thấp của (TFI + PD0 + ... + PDn + DCS) = 00
                                                               => DCS = 0x100 - (byte thấp của tổng)
    00         Postamble         kết thúc                      cố định

ACK frame (§6.2.1.3, tr. 30): 00 00 FF 00 FF 00
PN532 gửi về để báo đã nhận lệnh.


2. QUA I2C (§6.2.4, tr. 42)
---------------------------

- Địa chỉ PN532: 0x24 (7 bit). Tài liệu ghi 0x48 là dạng đã dịch trái kèm bit ghi.
- Mỗi lần ĐỌC, PN532 gửi trước 1 byte trạng thái:
      bit 0 (RDY) = 1: đã có frame để đọc
      bit 0 (RDY) = 0: chưa có
- Một lệnh gồm 3 giao dịch I2C:
      1. GHI frame lệnh
      2. ĐỌC byte trạng thái + ACK frame
      3. ĐỌC byte trạng thái + frame phản hồi


3. CÁC LỆNH DÙNG TRONG DỰ ÁN
----------------------------

Với mỗi lệnh cấu hình: ghi trạng thái MẶC ĐỊNH của PN532 trước, rồi tới phần dự án
CẦN ĐỔI.


3.1. SAMConfiguration 14 (§7.2.10, tr. 89)

Mặc định:
    Sau khi cấp nguồn (hoặc reset), PN532 ở chế độ LowVbat (§3.1.3.3, tr. 13).
    Ở chế độ này PN532 chưa làm được việc khác, kể cả dò thẻ.
    (Câu "Normal mode ... this is the default mode" ở §7.2.10 là nói giá trị mặc định
    của tham số Mode trong lệnh, không phải PN532 đã ở sẵn chế độ Normal.)

Cần đổi:
    Chuyển sang chế độ Normal (không dùng SAM) -> chỉ gửi tham số Mode = 01.
    Timeout và IRQ là tham số tùy chọn khi Mode khác Virtual Card nên bỏ đi
    (IRQ khi bỏ mặc định là 01; dự án không nối chân P70_IRQ nên không ảnh hưởng).

    Dữ liệu:   D4 14 01           -> LEN = 3, LCS = 0x100 - 0x03 = FD
    Tổng:      D4 + 14 + 01 = E9  -> DCS = 0x100 - 0xE9 = 17
    Frame:     00 00 FF 03 FD D4 14 01 17 00
    Phản hồi:  00 00 FF 02 FE D5 15 16 00


3.2. RFConfiguration 32, mục 05 MaxRetries (§7.3.1, tr. 103)

Mục 05 gồm 3 byte. Mỗi byte là SỐ LẦN THỬ LẠI của PN532 cho một quá trình.
Quy ước chung cho cả 3 byte:
    FF     : thử mãi mãi
    00     : chỉ thử 1 lần, không thử lại
    n khác : thử lại n lần (tổng cộng n + 1 lần)

Mặc định:

  - MxRtyATR = FF (thử mãi)
      Số lần gửi lại ATR_REQ khi không nhận được ATR_RES đúng (hoặc hết thời gian chờ).
      ATR_REQ chỉ dùng khi kết nối NFC ngang hàng (NFCIP-1), chế độ active.
      Ở chế độ passive (đọc thẻ), giá trị này luôn bị thay bằng 02.
      -> Không liên quan tới việc đọc UID.

  - MxRtyPSL = 01 (thử lại 1 lần, tức gửi tối đa 2 lần)
      Số lần gửi lại:
        + PSL_REQ khi không nhận được PSL_RES đúng (giao thức NFCIP-1),
        + PPS request khi không nhận được PPS response đúng (giao thức ISO14443-4).
      Đây là các yêu cầu ĐỔI TỐC ĐỘ truyền với thẻ.
      -> Không liên quan: dự án luôn đọc ở 106 kbps, không đổi tốc độ.

  - MxRtyPassiveActivation = FF (thử mãi)
      Số lần PN532 thử kích hoạt thẻ trong lệnh InListPassiveTarget (4A).
      -> Đây là byte quyết định chuyện gì xảy ra khi quét. Với FF, khi KHÔNG có thẻ:
           ESP gửi 4A -> PN532 trả ACK -> PN532 dò mãi, không trả phản hồi
           -> byte trạng thái đọc về luôn RDY = 0, ESP chờ tới khi có người chạm thẻ;
           trong lúc đó PN532 bận, không nhận lệnh khác (muốn dừng phải gửi ACK frame).

Cần đổi:

  - Chỉ đổi MxRtyPassiveActivation = 00: mỗi lệnh 4A chỉ dò đúng 1 lần.
    Có thẻ thì trả UID, không có thì trả ngay NbTg = 00. ESP tự gửi lại 4A theo chu kỳ.
  - Mục 05 luôn cần đủ 3 byte, nên MxRtyATR và MxRtyPSL vẫn gửi đúng giá trị mặc định
    (FF, 01).

    Dữ liệu:   D4 32 05 FF 01 00                  -> LEN = 6, LCS = FA
    Tổng:      D4 + 32 + 05 + FF + 01 + 00 = 20B  -> byte thấp 0B, DCS = 0x100 - 0x0B = F5
    Frame:     00 00 FF 06 FA D4 32 05 FF 01 00 F5 00
    Phản hồi:  00 00 FF 02 FE D5 33 F8 00


3.3. InListPassiveTarget 4A (§7.3.5, tr. 115-116)

Đây không phải lệnh cấu hình mà là lệnh thực hiện: dò thẻ và lấy UID. Gửi lặp lại.

    Tham số   Giá trị   Ý nghĩa
    --------  --------  ----------------------------------------------------------------
    MaxTg     01        dò tối đa 1 thẻ
    BrTy      00        106 kbps type A (ISO14443A: MIFARE, NTAG, phần lớn thẻ ngân hàng)

    Dữ liệu:   D4 4A 01 00             -> LEN = 4, LCS = FC
    Tổng:      D4 + 4A + 01 + 00 = 11F -> byte thấp 1F, DCS = 0x100 - 0x1F = E1
    Frame:     00 00 FF 04 FC D4 4A 01 00 E1 00

Phản hồi: D5 4B NbTg Tg SENS_RES(2) SEL_RES NFCIDLength NFCID1[...]

    Trường              Ý nghĩa
    ------------------  --------------------------------------
    NbTg                số thẻ tìm được: 00 = không có thẻ
    Tg                  số thứ tự thẻ
    SENS_RES, SEL_RES   loại thẻ
    NFCIDLength         độ dài UID: 4, 7 hoặc 10 byte
    NFCID1              UID


3.4. PowerDown 16 (§7.2.11, tr. 98)

    Tham số        Giá trị   Ý nghĩa
    -------------  --------  ------------------------------------------------
    WakeUpEnable   80        bit 7 = I2C: gói I2C tới địa chỉ PN532 đánh thức nó

    Dữ liệu:   D4 16 80               -> LEN = 3, LCS = FD
    Tổng:      D4 + 16 + 80 = 16A     -> byte thấp 6A, DCS = 0x100 - 0x6A = 96
    Frame:     00 00 FF 03 FD D4 16 80 96 00
    Phản hồi:  D5 17 Status

    Đánh thức qua I2C (§7.2.11, tr. 99): PN532 nhận ra địa chỉ của nó thì kéo giữ SCL
    tới khi thạch anh chạy ổn định, rồi nhận lệnh như bình thường.


4. CÁCH QUÉT TRONG DỰ ÁN
------------------------
khoiTaoPN532():
  - Tạo bus I2C (kéo lên trong), thêm thiết bị 0x24.
  - i2c_master_probe mỗi 1 s tới khi PN532 trả lời (đồng thời đánh thức PN532 sau deep sleep).
  - Gửi SAMConfiguration, RFConfiguration (mục 3.1, 3.2), tạo task quetThe (ưu tiên 4).

Mỗi lệnh (guiLenh): ghi frame -> chờ RDY (đọc byte trạng thái mỗi 10 ms) -> đọc ACK
  -> chờ RDY -> đọc phản hồi.

taskQuetThe:
  coQuetThe = true  (màn chính)   đang PowerDown thì probe + chờ 5 ms; gửi 4A;
                                  UID 4 byte khác 0 -> gửi SU_KIEN_THE; chờ 500 ms.
                                  Thẻ UID 7 / 10 byte: bỏ qua.
  coQuetThe = false (màn khác)    gửi PowerDown 1 lần; kiểm tra lại cờ mỗi 100 ms.

datQuetThe(coQuet): FSM gọi trong chuyenMan() với coQuet = (màn mới là MÀN CHÍNH).

nguPN532() (trước deep sleep): dừng taskQuetThe, gửi PowerDown.
