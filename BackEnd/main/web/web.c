#include "web.h"
#include "fsm/fsm.h"
#include "log_web/log_web.h"
#include "su_kien.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

// Đường dẫn:
//   GET  /quantri              trang quản trị (quantri.html)
//   GET  /quantri/trang-thai   JSON trạng thái tủ (trang hỏi mỗi 0,5 s)
//   POST /quantri/dang-nhap    thân: 6 số
//   POST /quantri/quay-lai     màn WEB: đăng xuất; đang chờ mở cửa: hủy, khóa lại
//   POST /quantri/mo-ngan      thân: số ngăn 1..3
//   POST /quantri/thu-hoi      thân: số ngăn 1..3
//   GET  /log                  trang xem log
//   GET  /log/moi              log mới từ lần lấy trước
// Web chỉ chuyển lệnh thành sự kiện cho FSM; làm được hay không là do bảng điều hướng.
// Lệnh POST chờ FSM xử lý xong rồi trả về JSON trạng thái mới -> trang đổi ngay sau khi bấm.
// Lỗi thì trả mã HTTP lỗi + chữ để trang hiện.

#define KHOA_SAU_SAI_MS 5000        // nhập sai: 5 s sau mới cho thử tiếp (chống dò mã)
#define CHO_FSM_MS      100         // FSM nhận sự kiện từ hàng đợi gần như ngay, 100 ms là dư

extern const char trangQuanTri[] asm("_binary_quantri_html_start");

static const char trangLog[] =
    "<!DOCTYPE html><meta charset='utf-8'><title>Log tủ đồ</title>"
    "<pre id='log' style='white-space:pre-wrap'></pre><script>"
    "setInterval(async()=>{const t=await(await fetch('/log/moi')).text();"
    "if(t){log.textContent+=t;scrollTo(0,document.body.scrollHeight);}},500);</script>";

static QueueHandle_t hangDoiSuKien;
static char phien[33];              // mã phiên (cookie) của lần đăng nhập gần nhất
static TickType_t hetKhoaLuc;       // nhập sai: tới lúc này mới cho thử lại

static void guiSuKienWeb (LoaiSuKien loai, uint8_t soNgan) {
    SuKien suKien = { .loaiSuKien = loai, .soNgan = soNgan };
    xQueueSend(hangDoiSuKien, &suKien, 0);
    vTaskDelay(pdMS_TO_TICKS(CHO_FSM_MS));          // chờ FSM xử lý để trả về trạng thái mới
}

static esp_err_t traLoi (httpd_req_t* req, const char* maHTTP, const char* noiDung) {
    httpd_resp_set_status(req, maHTTP);
    return httpd_resp_sendstr(req, noiDung);
}

// Đọc thân request vào buf (thêm '\0'), trả về số byte
static int docThan (httpd_req_t* req, char* buf, size_t kichThuoc) {
    if (req->content_len >= kichThuoc) return 0;
    int n = httpd_req_recv(req, buf, req->content_len);
    if (n < 0) n = 0;
    buf[n] = '\0';
    return n;
}

// Cookie phiên đúng và FSM vẫn đang ở chế độ quản trị web
static bool daDangNhap (httpd_req_t* req) {
    ThongTinWeb tt;
    layThongTinWeb(&tt);
    char cookie[40];
    size_t doDai = sizeof(cookie);
    if (!tt.dangQuanTriWeb || phien[0] == '\0') return false;
    if (httpd_req_get_cookie_val(req, "phien", cookie, &doDai) != ESP_OK) return false;
    return strcmp(cookie, phien) == 0;
}

// JSON trạng thái. Giờ, tủ rảnh không thì ai cũng xem được; ngăn và UID chỉ khi đã đăng nhập.
static esp_err_t guiTrangThai (httpd_req_t* req, bool dangNhap) {
    ThongTinWeb tt;
    layThongTinWeb(&tt);
    time_t bayGio = time(NULL);
    char json[512];
    int n = snprintf(json, sizeof(json), "{\"coAdapter\":%d,\"gio\":%lld,\"ranh\":%d,\"dangNhap\":%d",
                     tt.coNguonAdapter, bayGio > 1700000000 ? (long long)bayGio : 0LL,
                     tt.dangRanh, dangNhap);
    if (dangNhap) {
        n += snprintf(json + n, sizeof(json) - n, ",\"man\":%d,\"k\":%d,\"conGiay\":%d,\"ngan\":[",
                      tt.manHinh, tt.nganDangThaoTac, tt.soGiayConLai);
        for (int i = 0; i < 3; i++) {
            const uint8_t* u = tt.UID[i];
            char uid[9] = "";               // ngăn trống: ""
            if (u[0] | u[1] | u[2] | u[3]) snprintf(uid, sizeof(uid), "%02X%02X%02X%02X", u[0], u[1], u[2], u[3]);
            n += snprintf(json + n, sizeof(json) - n, "%s{\"uid\":\"%s\",\"lienKet\":%lld,\"cuaMo\":%d,\"khoa\":%d}",
                          i ? "," : "", uid, (long long)tt.thoiDiemLienKet[i], tt.nganDangMo[i], tt.nganDangKhoa[i]);
        }
        n += snprintf(json + n, sizeof(json) - n, "]");
    }
    snprintf(json + n, sizeof(json) - n, "}");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, json);
}

static esp_err_t xuLyTrangThai (httpd_req_t* req) {
    return guiTrangThai(req, daDangNhap(req));
}

static esp_err_t xuLyTrang (httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, trangQuanTri);
}

static esp_err_t xuLyDangNhap (httpd_req_t* req) {
    if ((int32_t)(hetKhoaLuc - xTaskGetTickCount()) > 0) return traLoi(req, "429 Too Many Requests", "Vừa nhập sai, chờ 5 giây");
    ThongTinWeb tt;
    layThongTinWeb(&tt);
    if (!tt.dangRanh) return traLoi(req, "409 Conflict", "Tủ đang có người dùng");

    char than[8];
    uint8_t ma[6];
    if (docThan(req, than, sizeof(than)) != 6) return traLoi(req, "400 Bad Request", "Mã gồm 6 số");
    for (int i = 0; i < 6; i++) ma[i] = than[i] - '0';
    if (!kiemTraMaQuanTri(ma)) {
        hetKhoaLuc = xTaskGetTickCount() + pdMS_TO_TICKS(KHOA_SAU_SAI_MS);
        return traLoi(req, "401 Unauthorized", "Sai mã quản trị");
    }

    uint8_t ngauNhien[16];
    esp_fill_random(ngauNhien, sizeof(ngauNhien));      // mã phiên ngẫu nhiên
    for (int i = 0; i < 16; i++) sprintf(&phien[i * 2], "%02x", ngauNhien[i]);
    char cookie[80];
    snprintf(cookie, sizeof(cookie), "phien=%s; Path=/; HttpOnly", phien);
    httpd_resp_set_hdr(req, "Set-Cookie", cookie);
    guiSuKienWeb(SU_KIEN_WEB_DANG_NHAP, 0);             // FSM chuyển sang màn WEB
    layThongTinWeb(&tt);
    return guiTrangThai(req, tt.dangQuanTriWeb);        // request này chưa có cookie mới
}

// Quay lại: FSM tự làm theo màn đang hiện. Chỉ xóa phiên khi FSM đã thật sự thoát chế độ web.
static esp_err_t xuLyQuayLai (httpd_req_t* req) {
    if (!daDangNhap(req)) return traLoi(req, "401 Unauthorized", "Đã đăng xuất");
    guiSuKienWeb(SU_KIEN_WEB_QUAY_LAI, 0);
    ThongTinWeb tt;
    layThongTinWeb(&tt);
    if (!tt.dangQuanTriWeb) phien[0] = '\0';
    return guiTrangThai(req, tt.dangQuanTriWeb);
}

// Mở ngăn / thu hồi: FSM chỉ làm khi đang ở màn WEB (mở ngăn còn cần có adapter)
static esp_err_t xuLyLenhNgan (httpd_req_t* req) {
    if (!daDangNhap(req)) return traLoi(req, "401 Unauthorized", "Đã đăng xuất");
    char than[4];
    docThan(req, than, sizeof(than));
    uint8_t soNgan = than[0] - '0';
    if (soNgan < 1 || soNgan > 3) return traLoi(req, "400 Bad Request", "Sai số ngăn");
    bool laMoNgan = strcmp(req->uri, "/quantri/mo-ngan") == 0;
    guiSuKienWeb(laMoNgan ? SU_KIEN_WEB_MO_NGAN : SU_KIEN_WEB_THU_HOI, soNgan);
    return guiTrangThai(req, true);
}

static esp_err_t xuLyTrangLog (httpd_req_t* req) {
    return httpd_resp_sendstr(req, trangLog);
}

static esp_err_t xuLyLogMoi (httpd_req_t* req) {
    static char buf[2048];                  // chỉ task web dùng
    size_t doDai = layLogMoi(buf, sizeof(buf));
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_send(req, buf, doDai);
}

void khoiTaoWeb (QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    httpd_config_t cauHinh = HTTPD_DEFAULT_CONFIG();
    cauHinh.stack_size = 6144;              // kiểm tra TOTP (HMAC-SHA1) chạy trong task này
    cauHinh.max_uri_handlers = 8;
    cauHinh.lru_purge_enable = true;        // hết chỗ kết nối thì đóng kết nối cũ nhất

    httpd_handle_t mayChu = NULL;
    httpd_start(&mayChu, &cauHinh);         // chạy server cổng 80 (task riêng)
    const httpd_uri_t dsDuongDan[] = {
        { .uri = "/quantri",            .method = HTTP_GET,  .handler = xuLyTrang },
        { .uri = "/quantri/trang-thai", .method = HTTP_GET,  .handler = xuLyTrangThai },
        { .uri = "/quantri/dang-nhap",  .method = HTTP_POST, .handler = xuLyDangNhap },
        { .uri = "/quantri/quay-lai",   .method = HTTP_POST, .handler = xuLyQuayLai },
        { .uri = "/quantri/mo-ngan",    .method = HTTP_POST, .handler = xuLyLenhNgan },
        { .uri = "/quantri/thu-hoi",    .method = HTTP_POST, .handler = xuLyLenhNgan },
        { .uri = "/log",                .method = HTTP_GET,  .handler = xuLyTrangLog },
        { .uri = "/log/moi",            .method = HTTP_GET,  .handler = xuLyLogMoi },
    };
    for (int i = 0; i < sizeof(dsDuongDan) / sizeof(dsDuongDan[0]); i++) {
        httpd_register_uri_handler(mayChu, &dsDuongDan[i]);     // gắn hàm xử lý cho từng đường dẫn
    }
}
