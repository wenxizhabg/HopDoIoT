#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_MAIN = 1,
    _SCREEN_ID_LAST = 1
};

typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *status_bar;
    lv_obj_t *img_power;
    lv_obj_t *lbl_datetime;
    lv_obj_t *img_wifi;
    lv_obj_t *body;
    lv_obj_t *row_mid;
    lv_obj_t *cont_info;
    lv_obj_t *cont_text;
    lv_obj_t *lbl_title;
    lv_obj_t *lbl_desc;
    lv_obj_t *cont_code;
    lv_obj_t *btn_d1;
    lv_obj_t *lbl_d1;
    lv_obj_t *btn_d2;
    lv_obj_t *lbl_d2;
    lv_obj_t *btn_d3;
    lv_obj_t *lbl_d3;
    lv_obj_t *btn_d4;
    lv_obj_t *lbl_d4;
    lv_obj_t *btn_d5;
    lv_obj_t *lbl_d5;
    lv_obj_t *btn_d6;
    lv_obj_t *lbl_d6;
    lv_obj_t *qr_main;
    lv_obj_t *lbl_hint;
    lv_obj_t *cont_slots;
    lv_obj_t *slot_1;
    lv_obj_t *lbl_slot_1;
    lv_obj_t *img_door_1;
    lv_obj_t *img_lock_1;
    lv_obj_t *slot_2;
    lv_obj_t *lbl_slot_2;
    lv_obj_t *img_door_2;
    lv_obj_t *img_lock_2;
    lv_obj_t *slot_3;
    lv_obj_t *lbl_slot_3;
    lv_obj_t *img_door_3;
    lv_obj_t *img_lock_3;
    lv_obj_t *row_btn;
    lv_obj_t *btn_l;
    lv_obj_t *lbl_btn_l;
    lv_obj_t *btn_m;
    lv_obj_t *lbl_btn_m;
    lv_obj_t *btn_r;
    lv_obj_t *lbl_btn_r;
} objects_t;

extern objects_t objects;

void create_screen_main();
void tick_screen_main();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/