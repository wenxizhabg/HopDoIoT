#include "mang.h"
#include "su_kien.h"
#include "log_web/log_web.h"
#include "esp_attr.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "network_provisioning/manager.h"
#include "network_provisioning/scheme_ble.h"
#include "protocomm_ble.h"
#include "protocomm_security.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// =====================================================================
// 1. HẰNG SỐ VÀ DỮ LIỆU
// =====================================================================
#define KET_NOI_LAI_US      (5 * 1000000)       // mất Wi-Fi: 5 s sau thử kết nối lại
#define CHU_KY_SNTP_MS      60000               // hỏi giờ mỗi 1 phút
// Quá 1 chu kỳ mà chưa lấy được giờ = mất giờ. Cộng thêm 10 s vì lần trả lời kế tiếp
// luôn về muộn hơn đúng 60 s một chút (thời gian gửi + chờ máy chủ), không thì icon nháy.
#define HAN_MAT_GIO_MS      (CHU_KY_SNTP_MS + 10000)
// Wi-Fi mới đã có IP: chờ app đọc kết quả rồi tự ngắt BLE mới báo xong; app không ngắt thì chờ tối đa 15 s
#define CHO_APP_DOC_US      (15 * 1000000)

static QueueHandle_t hangDoiSuKien;

// Wi-Fi đã lưu trong RTC RAM: giữ qua deep sleep, mất nguồn thì mất
static RTC_DATA_ATTR wifi_config_t wifiDaLuu;

static volatile bool coCauHinh;                 // đang có Wi-Fi để kết nối
static volatile bool coIP;
static volatile uint32_t diaChiIP;               // IP router cấp (0 = chưa có)
static volatile TickType_t thoiDiemCoGio;       // lần lấy được giờ gần nhất (0 = chưa lần nào)
static esp_timer_handle_t henKetNoiLai;

// Cấp Wi-Fi qua BLE
typedef enum { LENH_BAT, LENH_TAT } LenhCapWifi;
static QueueHandle_t hangDoiLenh;
static bool dangCapPhat;
static char tenBLE [16];                        // PROV_xxxxxx
static char maPop [12];
static char chuoiQR [128];
static volatile bool dtDangKetNoi;             // điện thoại đang nối BLE
static volatile bool daVaoWifi;                // Wi-Fi mới có IP, chưa báo FSM
static esp_timer_handle_t henBaoXong;

static void guiSuKien (SuKien suKien) {
    xQueueSend(hangDoiSuKien, &suKien, 0);
}

static void baoTrangThaiCap (uint8_t trangThai) {
    guiSuKien((SuKien){ .loaiSuKien = SU_KIEN_CAP_WIFI_TRANG_THAI, .trangThaiCap = trangThai });
}

// Báo FSM "đã kết nối Wi-Fi" đúng 1 lần: khi app ngắt BLE (đã đọc kết quả) hoặc hết 15 s chờ
static void baoCapXong (void*) {
    if (!daVaoWifi) return;
    daVaoWifi = false;
    esp_timer_stop(henBaoXong);
    guiSuKien((SuKien){ .loaiSuKien = SU_KIEN_CAP_WIFI_XONG });
}

// =====================================================================
// 2. GIỜ SNTP
// =====================================================================
// SNTP gọi hàm này mỗi lần lấy được giờ (đồng hồ hệ thống đã được chỉnh sẵn).
// Wi-Fi đang dùng đã đi tới được SNTP -> lưu nó lại.
static void khiCoGio (struct timeval* tv) {
    thoiDiemCoGio = xTaskGetTickCount();
    esp_wifi_get_config(WIFI_IF_STA, &wifiDaLuu);          // đọc Wi-Fi driver đang dùng
    inLog("Mang: co gio, luu Wi-Fi \"%s\"\n", (char*)wifiDaLuu.sta.ssid);
}

// =====================================================================
// 3. SỰ KIỆN WI-FI / IP / CẤP WI-FI
// =====================================================================
static void khiDenHenKetNoiLai (void*) {
    if (!dangCapPhat && coCauHinh) esp_wifi_connect();      // thử kết nối Wi-Fi đã đặt
}

static void xuLySuKienMang (void*, esp_event_base_t nguon, int32_t ma, void* duLieu) {
    if (nguon == PROTOCOMM_TRANSPORT_BLE_EVENT && ma == PROTOCOMM_TRANSPORT_BLE_CONNECTED) {    // điện thoại nối BLE
        dtDangKetNoi = true;
        inLog("Mang: dien thoai ket noi BLE\n");
        baoTrangThaiCap(CAP_DA_KET_NOI);

    } else if (nguon == PROTOCOMM_TRANSPORT_BLE_EVENT && ma == PROTOCOMM_TRANSPORT_BLE_DISCONNECTED) {  // điện thoại ngắt BLE
        dtDangKetNoi = false;
        inLog("Mang: dien thoai ngat BLE\n");
        if (daVaoWifi) baoCapXong(NULL);                    // app đọc xong kết quả rồi mới ngắt
        else baoTrangThaiCap(CAP_DA_NGAT);                  // BLE vẫn phát lại, quét QR là nối lại được

    } else if (nguon == PROTOCOMM_SECURITY_SESSION_EVENT && ma == PROTOCOMM_SECURITY_SESSION_CREDENTIALS_MISMATCH) {  // sai pop
        inLog("Mang: sai ma pop\n");
        baoTrangThaiCap(CAP_SAI_POP);

    } else if (nguon == NETWORK_PROV_EVENT && ma == NETWORK_PROV_WIFI_CRED_RECV) {  // nhận tên + mật khẩu Wi-Fi
        wifi_sta_config_t* wifiMoi = duLieu;
        inLog("Mang: nhan Wi-Fi \"%s\", dang ket noi\n", (char*)wifiMoi->ssid);
        baoTrangThaiCap(CAP_DANG_VAO_WIFI);

    } else if (nguon == WIFI_EVENT && ma == WIFI_EVENT_STA_START) {            // driver đã chạy
        if (coCauHinh) esp_wifi_connect();

    } else if (nguon == WIFI_EVENT && ma == WIFI_EVENT_STA_DISCONNECTED) {  // mất / không vào được Wi-Fi
        coIP = false;
        diaChiIP = 0;
        if (!dangCapPhat && coCauHinh) esp_timer_start_once(henKetNoiLai, KET_NOI_LAI_US);

    } else if (nguon == IP_EVENT && ma == IP_EVENT_STA_GOT_IP) {        // router đã cấp IP
        ip_event_got_ip_t* suKienIP = duLieu;
        coIP = true;
        diaChiIP = suKienIP->ip_info.ip.addr;
        inLog("Mang: co IP " IPSTR "\n", IP2STR(&suKienIP->ip_info.ip));
        esp_sntp_restart();                                 // hỏi giờ ngay, không chờ hết 1 phút

    } else if (nguon == NETWORK_PROV_EVENT && ma == NETWORK_PROV_WIFI_CRED_FAIL) {  // Wi-Fi điện thoại gửi không vào được
        network_prov_wifi_sta_fail_reason_t* lyDo = duLieu;
        network_prov_mgr_reset_wifi_sm_state_on_failure();  // cho điện thoại gửi Wi-Fi lại lần nữa
        baoTrangThaiCap(*lyDo == NETWORK_PROV_WIFI_STA_AUTH_ERROR ? CAP_SAI_MAT_KHAU : CAP_KHONG_THAY_MANG);

    } else if (nguon == NETWORK_PROV_EVENT && ma == NETWORK_PROV_WIFI_CRED_SUCCESS) {  // Wi-Fi mới đã có IP
        coCauHinh = true;
        daVaoWifi = true;
        if (!dtDangKetNoi) {                                // điện thoại đã ngắt từ trước: báo luôn
            baoCapXong(NULL);
        } else {                                            // chờ app đọc kết quả rồi ngắt
            baoTrangThaiCap(CAP_DA_VAO_WIFI);
            esp_timer_start_once(henBaoXong, CHO_APP_DOC_US);
        }
    }
}

// =====================================================================
// 4. TASK BẬT / TẮT CẤP WI-FI
// =====================================================================
// Bật / tắt BLE mất ~1 s: làm ở task riêng để FSM (màn hình) không đứng hình.
static void taskCapWifi (void*) {
    uint8_t lenh;
    while (1) {
        xQueueReceive(hangDoiLenh, &lenh, portMAX_DELAY);

        if (lenh == LENH_BAT && !dangCapPhat) {
            network_prov_mgr_config_t cauHinh = {
                .scheme = network_prov_scheme_ble,                          // cấp qua BLE
                .scheme_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE,    // giữ bộ nhớ BT -> lần sau bật lại được
                // thử kết nối 3 lần mới báo lỗi: BLE chiếm ăng-ten nên lần đầu hay quá giờ bắt tay dù đúng mật khẩu
                .network_prov_wifi_conn_cfg = { .wifi_conn_attempts = 3 },
            };
            network_prov_mgr_init(cauHinh);                 // chuẩn bị bộ cấp Wi-Fi
            network_prov_mgr_disable_auto_stop(1000);       // không tự dừng sau khi cấp xong: chỉ FSM ra lệnh tắt
            dangCapPhat = true;
            dtDangKetNoi = false;
            daVaoWifi = false;
            network_prov_mgr_start_provisioning(NETWORK_PROV_SECURITY_1, maPop, tenBLE, NULL);  // phát BLE tên tenBLE, cần mã pop
            inLog("Mang: bat BLE %s, pop %s\n", tenBLE, maPop);

        } else if (lenh == LENH_TAT && dangCapPhat) {
            network_prov_mgr_deinit();                      // tắt BLE, dọn bộ cấp Wi-Fi
            dangCapPhat = false;
            daVaoWifi = false;                              // không báo xong sau khi đã rời màn
            esp_timer_stop(henBaoXong);
            inLog("Mang: tat BLE\n");
            if (!coIP) {                                    // cấp hỏng / bỏ dở: quay về Wi-Fi cũ
                esp_wifi_disconnect();
                coCauHinh = wifiDaLuu.sta.ssid[0] != '\0';
                esp_wifi_set_config(WIFI_IF_STA, &wifiDaLuu);
                if (coCauHinh) esp_wifi_connect();
            }
        }
    }
}

// =====================================================================
// 5. HÀM CHO FSM GỌI
// =====================================================================
TrangThaiMang layTrangThaiMang () {
    if (!coIP) return MANG_MAT;
    if (thoiDiemCoGio != 0 && xTaskGetTickCount() - thoiDiemCoGio < pdMS_TO_TICKS(HAN_MAT_GIO_MS)) return MANG_DU;
    return MANG_CHUA_GIO;
}

// Sinh mã pop + QR ngay (màn hình có QR liền), BLE bật sau trong taskCapWifi
void batDauCapWifi () {
    snprintf(maPop, sizeof(maPop), "%08lx", (unsigned long)esp_random());      // số ngẫu nhiên phần cứng
    snprintf(chuoiQR, sizeof(chuoiQR),
             "{\"ver\":\"v1\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"ble\"}", tenBLE, maPop);
    uint8_t lenh = LENH_BAT;
    xQueueSend(hangDoiLenh, &lenh, 0);
}

void dungCapWifi () {
    uint8_t lenh = LENH_TAT;
    xQueueSend(hangDoiLenh, &lenh, 0);
}

const char* layChuoiQR () {
    return chuoiQR;
}

uint32_t layIP () {
    return diaChiIP;
}

// =====================================================================
// 6. KHỞI TẠO
// =====================================================================
void khoiTaoMang (QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    hangDoiLenh = xQueueCreate(4, sizeof(uint8_t));
    setenv("TZ", "ICT-7", 1);                       // múi giờ Việt Nam UTC+7 cho localtime
    tzset();

    // Wi-Fi driver
    nvs_flash_init();                               // driver cần NVS để lưu hiệu chuẩn RF
    esp_netif_init();                               // bật lớp mạng TCP/IP (lwIP)
    esp_event_loop_create_default();                // task phát sự kiện Wi-Fi / IP / cấp Wi-Fi
    esp_netif_create_default_wifi_sta();            // giao diện mạng STA, tự xin IP bằng DHCP
    wifi_init_config_t cauHinhDriver = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cauHinhDriver);                  // khởi tạo driver Wi-Fi

    // Nghe sự kiện: mọi nguồn cùng vào xuLySuKienMang
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, xuLySuKienMang, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, xuLySuKienMang, NULL);
    esp_event_handler_register(NETWORK_PROV_EVENT, ESP_EVENT_ANY_ID, xuLySuKienMang, NULL);
    esp_event_handler_register(PROTOCOMM_TRANSPORT_BLE_EVENT, ESP_EVENT_ANY_ID, xuLySuKienMang, NULL);     // điện thoại nối / ngắt BLE
    esp_event_handler_register(PROTOCOMM_SECURITY_SESSION_EVENT, ESP_EVENT_ANY_ID, xuLySuKienMang, NULL);  // đúng / sai pop
    const esp_timer_create_args_t hen = { .callback = khiDenHenKetNoiLai };
    esp_timer_create(&hen, &henKetNoiLai);          // hẹn giờ chạy 1 lần, dùng để kết nối lại
    const esp_timer_create_args_t henXong = { .callback = baoCapXong };
    esp_timer_create(&henXong, &henBaoXong);        // chờ app đọc kết quả tối đa 15 s

    // Nạp Wi-Fi đã lưu rồi chạy
    esp_wifi_restore();                             // xóa Wi-Fi cũ driver tự lưu trong flash (nếu có)
    esp_wifi_set_storage(WIFI_STORAGE_RAM);         // từ nay driver chỉ giữ Wi-Fi trong RAM
    esp_wifi_set_mode(WIFI_MODE_STA);               // chế độ trạm: đi kết nối vào router
    coCauHinh = wifiDaLuu.sta.ssid[0] != '\0';
    esp_wifi_set_config(WIFI_IF_STA, &wifiDaLuu);   // đặt tên + mật khẩu Wi-Fi
    esp_wifi_start();                               // chạy driver -> sự kiện STA_START

    // SNTP: tự hỏi giờ mỗi 1 phút, lấy được thì gọi khiCoGio
    esp_sntp_set_sync_interval(CHU_KY_SNTP_MS);
    esp_sntp_config_t cauHinhSNTP = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(3,
        ESP_SNTP_SERVER_LIST("vn.pool.ntp.org", "time.google.com", "pool.ntp.org"));
    cauHinhSNTP.sync_cb = khiCoGio;
    esp_netif_sntp_init(&cauHinhSNTP);

    
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(tenBLE, sizeof(tenBLE), "Tu Do IoT");
    xTaskCreate(taskCapWifi, "taskCapWifi", 4096, NULL, 3, NULL);
}
