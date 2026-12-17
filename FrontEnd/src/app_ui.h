#pragma once
/*
 * app_ui.h - Lớp "hiển thị" của ESP phụ: biến TrangThaiHeThong thành hình trên màn.
 *
 * ESP phụ KHÔNG tự quyết định gì: ESP chính chạy FSM và gửi trạng thái 250 ms/gói,
 * file này chỉ vẽ đúng cái nhận được (UI = f(trạng thái)). Mất một gói cũng không
 * sao, gói sau vẽ lại đầy đủ.
 *
 * Cây widget do EEZ Studio sinh ra trong src/ui (KHÔNG sửa tay thư mục đó; sửa
 * trong ui_tu_khoa/ui_tu_khoa.eez-project rồi Build lại):
 *   status_bar : img_power, lbl_datetime, img_wifi
 *   body
 *     row_mid
 *       cont_info : cont_text (lbl_title, lbl_desc, cont_code = 6 ô mã) + lbl_hint
 *       cont_slots: slot_1..3 (lbl_slot_i, img_door_i, img_lock_i)
 *     row_btn   : btn_l, btn_m, btn_r (mỗi nút 1 label chứa 1 icon font ICON_32)
 */
#include <stdint.h>
#include "states_transfer.h"

// Màn hình (TrangThaiHeThong.manHinh). PHẢI khớp enum ManHinh trong BackEnd/main/fsm/fsm.c
enum ManHinh : uint8_t {
    MAN_KHOI_DONG,      MAN_CHINH,      MAN_NGAN_MOI,   MAN_CHO_MO_CUA,
    MAN_CUA_DANG_MO,    MAN_THONG_BAO,  MAN_THE_DA_DK,
    MAN_NHAP_MA,        MAN_QUAN_TRI,   MAN_CHON_NGAN,  MAN_QUAN_LY_NGAN,
    MAN_WIFI_QR,        MAN_MA_MOI_QR,  MAN_MA_MOI_NHAP,
    MAN_WEB,            MAN_CAU_HINH,
    SO_MAN_HINH
};

// Trường hợp của màn THÔNG BÁO (TrangThaiHeThong.thongBao). PHẢI khớp enum ThongBao trong fsm.c
enum ThongBao : uint8_t {
    TB_TU_DAY, TB_DA_GUI, TB_MO_TAM, TB_DA_TRA, TB_HET_GIO,
    TB_SAI_MA, TB_QUAN_TRI_DA_KHOA, TB_DA_THU_HOI,
    TB_DA_KET_NOI_WIFI, TB_DA_LUU_MA,
    SO_THONG_BAO
};

// Gọi 1 lần sau ui_init() của EEZ: gom con trỏ widget, gắn hiệu ứng chuyển màu.
void uiKhoiTao();

// Vẽ lại màn hình theo trạng thái mới. Chỉ widget nào thực sự đổi mới bị vẽ lại.
void uiApDungTrangThai(const TrangThaiHeThong &tt);

// Chuỗi QR cấp Wi-Fi (gói LOAI_GOI_QR). Chỉ vẽ lại khi chuỗi đổi.
void uiApDungQR(const char *chuoi);

// Màn do ESP phụ tự vẽ khi chưa nhận gói nào ("Đang khởi động").
// Gói trạng thái hợp lệ kế tiếp sẽ vẽ đè lên.
void uiHienThongBao(const char *tieuDe, const char *moTa);
