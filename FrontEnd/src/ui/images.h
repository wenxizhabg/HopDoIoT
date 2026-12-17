#ifndef EEZ_LVGL_UI_IMAGES_H
#define EEZ_LVGL_UI_IMAGES_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const lv_img_dsc_t img_sb_battery_android_frame_bolt;
extern const lv_img_dsc_t img_sb_battery_android_frame_full;
extern const lv_img_dsc_t img_sb_wifi;
extern const lv_img_dsc_t img_sb_wifi_off;
extern const lv_img_dsc_t img_slot_folder;
extern const lv_img_dsc_t img_slot_folder_open;
extern const lv_img_dsc_t img_slot_lock;
extern const lv_img_dsc_t img_slot_lock_open_right;
extern const lv_img_dsc_t img_sb_wifi_question;

#ifndef EXT_IMG_DESC_T
#define EXT_IMG_DESC_T
typedef struct _ext_img_desc_t {
    const char *name;
    const lv_img_dsc_t *img_dsc;
} ext_img_desc_t;
#endif

extern const ext_img_desc_t images[9];

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_IMAGES_H*/