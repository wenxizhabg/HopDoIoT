#pragma once

void servoBatDau();                             // gọi trong setup()
void servoDatTrangThai(const bool dangKhoa[3]); // theo nganDangKhoa; servoXuLy() áp dụng dần
void servoNhaTatCa();                           // nhả cả 3 ngay (mất liên kết)
void servoXuLy();                               // gọi mỗi vòng loop()
