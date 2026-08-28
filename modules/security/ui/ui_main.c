#include "ui_main.h"
#include "config.h"
#include "lvgl/lvgl.h"
#include "thread.h"
#include "ui_camera.h"
#include "ui_widget.h"
#include "ui_album.h"
#include "camera_lvgl.h"
#include "my_font.h"
#include "image.h"
#include "../../pir/pir_sensor.h"
#include "../../integration.h"
#include <stdio.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>

/* ============ 全局状态 ============ */
static bool g_detect_on = false;
static bool g_pir_on = false;

/* ============ UI控件引用 ============ */
static lv_obj_t *main_scr = NULL;
static lv_obj_t *btn_detect = NULL;
static lv_obj_t *btn_pir = NULL;
static lv_obj_t *lbl_time = NULL;
static lv_obj_t *lbl_det_status = NULL;
static lv_obj_t *lbl_pir_status = NULL;
static lv_timer_t *g_sec_timer = NULL;
static ui_camera_ctx_t *g_cam_ctx = NULL;

/* ============ 按钮样式更新 ============ */
static void update_detect_btn(void)
{
    if (!btn_detect) return;
    lv_obj_t *l = lv_obj_get_child(btn_detect, 0);
    if (g_detect_on) {
        lv_obj_set_style_bg_color(btn_detect, lv_color_hex(0x10B981), LV_PART_MAIN);
        lv_obj_set_style_bg_color(btn_detect, lv_color_hex(0x059669), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(btn_detect, lv_color_hex(0x059669), LV_PART_MAIN);
        if (l) lv_label_set_text(l, "智能识别  开");
    } else {
        lv_obj_set_style_bg_color(btn_detect, lv_color_hex(0x4B5563), LV_PART_MAIN);
        lv_obj_set_style_bg_color(btn_detect, lv_color_hex(0x374151), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(btn_detect, lv_color_hex(0x374151), LV_PART_MAIN);
        if (l) lv_label_set_text(l, "智能识别  关");
    }
}

static void update_pir_btn(void)
{
    if (!btn_pir) return;
    lv_obj_t *l = lv_obj_get_child(btn_pir, 0);
    if (g_pir_on) {
        if (pir_is_detected()) {
            /* 报警触发: 红色 */
            lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0xEF4444), LV_PART_MAIN);
            lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0xDC2626), LV_STATE_PRESSED);
            lv_obj_set_style_border_color(btn_pir, lv_color_hex(0xDC2626), LV_PART_MAIN);
            if (l) lv_label_set_text(l, "安全报警  开");
        } else {
            /* 报警中: 蓝色 */
            lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0x3B82F6), LV_PART_MAIN);
            lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
            lv_obj_set_style_border_color(btn_pir, lv_color_hex(0x2563EB), LV_PART_MAIN);
            if (l) lv_label_set_text(l, "安全报警  开");
        }
    } else {
        lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0x4B5563), LV_PART_MAIN);
        lv_obj_set_style_bg_color(btn_pir, lv_color_hex(0x374151), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(btn_pir, lv_color_hex(0x374151), LV_PART_MAIN);
        if (l) lv_label_set_text(l, "安全报警  关");
    }
}

/* ============ 定时器: 时间 + PIR状态 ============ */
static void sec_timer_cb(lv_timer_t *t)
{
    (void)t;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d   %H:%M:%S", tm_info);
    if (lbl_time) lv_label_set_text(lbl_time, buf);

    if (g_pir_on) {
        update_pir_btn();
        if (lbl_pir_status) {
            if (pir_is_detected()) {
                lv_label_set_text(lbl_pir_status, "安全报警: 开");
                lv_obj_set_style_text_color(lbl_pir_status, lv_color_hex(0xEF4444), LV_PART_MAIN);
            } else {
                lv_label_set_text(lbl_pir_status, "安全报警: 开");
                lv_obj_set_style_text_color(lbl_pir_status, lv_color_hex(0x9CA3AF), LV_PART_MAIN);
            }
        }
    }
}

/* ============ 事件回调 ============ */
static void sec_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    uintptr_t tag = (uintptr_t)lv_event_get_user_data(e);

    switch (tag) {
    case 1: /* 保存画面 */
        {
            char out[256];
            if (g_detect_on) {
                char filepath[160];
                time_t now = time(NULL);
                struct tm *tm_info = localtime(&now);
                mkdir("album", 0755);
                strftime(filepath, sizeof(filepath),
                         "album/photo_%Y%m%d_%H%M%S.bmp", tm_info);
                image_save_bmp_buffer(filepath, camera_lvgl_get_display_frame());
                snprintf(out, sizeof(out), "%s", filepath);
            } else {
                image_snapshot_album("album", out);
            }
            printf("[安保] 保存: %s\n", out);
            ui_album_refresh();
        }
        break;

    case 2: /* 返回 */
        printf("[安保] 返回\n");
        integration_return_to_home();
        break;

    case 3: /* 智能识别开关 */
        g_detect_on = !g_detect_on;
        camera_lvgl_set_detect(g_detect_on);
        update_detect_btn();
        if (lbl_det_status) {
            lv_label_set_text(lbl_det_status,
                g_detect_on ? "智能识别: 开" : "智能识别: 关");
            lv_obj_set_style_text_color(lbl_det_status,
                g_detect_on ? lv_color_hex(0x10B981) : lv_color_hex(0x9CA3AF),
                LV_PART_MAIN);
        }
        break;

    case 4: /* 安全报警开关 */
        g_pir_on = !g_pir_on;
        if (g_pir_on) {
            pir_start(NULL);
            printf("[安保] 安全报警开\n");
        } else {
            pir_stop();
            printf("[安保] 安全报警关\n");
        }
        update_pir_btn();
        if (lbl_pir_status) {
            if (!g_pir_on) {
                lv_label_set_text(lbl_pir_status, "安全报警: 关");
                lv_obj_set_style_text_color(lbl_pir_status,
                    lv_color_hex(0x9CA3AF), LV_PART_MAIN);
            }
        }
        break;
    }
}

/* ============ 创建主界面 (1024x600) ============ */
lv_obj_t* ui_main_create(void)
{
    main_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(main_scr, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_pad_all(main_scr, 0, 0);
    lv_obj_set_style_border_width(main_scr, 0, 0);

    /* ===== 顶部导航栏 (高60) ===== */
    lv_obj_t *topbar = ui_widget_create_box(
        main_scr, 1024, 60, LV_ALIGN_TOP_LEFT, 0, 0,
        lv_color_hex(0x1E293B), 0, false);
    lv_obj_set_style_radius(topbar, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(topbar, 0, LV_PART_MAIN);

    /* 标题 */
    ui_widget_create_label(topbar, "智能安保系统",
        LV_ALIGN_TOP_LEFT, 28, 14, FONT_TITLE, lv_color_hex(0xF8FAFC));

    /* 时间显示 (居中) */
    lbl_time = ui_widget_create_label(topbar, "----/--/--  --:--:--",
        LV_ALIGN_TOP_MID, 0, 20, FONT_BODY, lv_color_hex(0x94A3B8));

    /* 返回按钮 */
    ui_widget_create_btn(topbar, "返回", 100, 38,
        lv_color_hex(0x475569), lv_color_hex(0x334155),
        LV_ALIGN_TOP_RIGHT, -24, 11, 2, sec_event_cb);

    /* ===== 左侧: 摄像头区域 ===== */
    lv_obj_t *cam_container = ui_widget_create_box(
        main_scr, 690, 508, LV_ALIGN_TOP_LEFT, 16, 76,
        lv_color_hex(0x1E293B), 8, false);
    lv_obj_set_style_border_width(cam_container, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(cam_container, lv_color_hex(0x334155), LV_PART_MAIN);
    lv_obj_set_style_radius(cam_container, 14, LV_PART_MAIN);

    /* 摄像头画面 */
    g_cam_ctx = ui_camera_create(cam_container, LV_ALIGN_TOP_LEFT, 8, 8, 674, 420);

    /* 底部状态栏 */
    lv_obj_t *status_bar = ui_widget_create_box(
        cam_container, 674, 56, LV_ALIGN_BOTTOM_LEFT, 8, 8,
        lv_color_hex(0x0F172A), 0, false);
    lv_obj_set_style_radius(status_bar, 8, LV_PART_MAIN);
    lv_obj_set_style_border_width(status_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(status_bar, 0, LV_PART_MAIN);

    lbl_det_status = ui_widget_create_label(status_bar, "智能识别: 关",
        LV_ALIGN_LEFT_MID, 16, 0, FONT_BODY, lv_color_hex(0x9CA3AF));

    lbl_pir_status = ui_widget_create_label(status_bar, "安全报警: 关",
        LV_ALIGN_RIGHT_MID, -16, 0, FONT_BODY, lv_color_hex(0x9CA3AF));

    /* ===== 右侧: 控制面板 ===== */
    lv_obj_t *panel = ui_widget_create_box(
        main_scr, 286, 508, LV_ALIGN_TOP_LEFT, 722, 76,
        lv_color_hex(0xF1F5F9), 12, false);
    lv_obj_set_style_radius(panel, 14, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN);

    /* --- 智能控制区域 --- */
    ui_widget_create_label(panel, "智能控制",
        LV_ALIGN_TOP_LEFT, 16, 14, FONT_SUBTITLE, lv_color_hex(0x1E293B));

    btn_detect = ui_widget_create_btn(panel, "智能识别  关",
        254, 46, lv_color_hex(0x4B5563), lv_color_hex(0x374151),
        LV_ALIGN_TOP_LEFT, 16, 44, 3, sec_event_cb);
    lv_obj_set_style_border_width(btn_detect, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn_detect, lv_color_hex(0x374151), LV_PART_MAIN);
    lv_obj_set_style_text_color(btn_detect, lv_color_hex(0xFFFFFF), LV_PART_MAIN);

    btn_pir = ui_widget_create_btn(panel, "安全报警  关",
        254, 46, lv_color_hex(0x4B5563), lv_color_hex(0x374151),
        LV_ALIGN_TOP_LEFT, 16, 98, 4, sec_event_cb);
    lv_obj_set_style_border_width(btn_pir, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn_pir, lv_color_hex(0x374151), LV_PART_MAIN);
    lv_obj_set_style_text_color(btn_pir, lv_color_hex(0xFFFFFF), LV_PART_MAIN);

    /* --- 保存区域 --- */
    ui_widget_create_label(panel, "保存",
        LV_ALIGN_TOP_LEFT, 16, 162, FONT_SUBTITLE, lv_color_hex(0x1E293B));

    lv_obj_t *btn_snap = ui_widget_create_btn(panel, "保存",
        254, 52, lv_color_hex(0xF59E0B), lv_color_hex(0xD97706),
        LV_ALIGN_TOP_LEFT, 16, 192, 1, sec_event_cb);
    lv_obj_set_style_text_color(btn_snap, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_text_font(btn_snap, FONT_SUBTITLE, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn_snap, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(btn_snap, lv_color_hex(0xF59E0B), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(btn_snap, LV_OPA_40, LV_PART_MAIN);

    /* --- 相册区域 (框内自带标题, 不再重复) --- */
    ui_album_create(panel);

    /* ===== 启动摄像头线程 ===== */
    if (cam_thread_start() != 0) {
        printf("[UI MAIN] 摄像头线程启动失败 (检查 /dev/video9)\n");
    }

    /* ===== 启动定时器 ===== */
    g_sec_timer = lv_timer_create(sec_timer_cb, 500, NULL);

    return main_scr;
}

/* 加载主界面 */
void ui_main_load(void)
{
    lv_screen_load(main_scr);
}

/* 清理主界面资源: 返回主页前必须调用 */
void ui_main_cleanup(void)
{
    if (g_sec_timer) {
        lv_timer_delete(g_sec_timer);
        g_sec_timer = NULL;
    }
    if (g_cam_ctx) {
        ui_camera_delete(g_cam_ctx);
        g_cam_ctx = NULL;
    }
    main_scr = NULL;
    btn_detect = NULL;
    btn_pir = NULL;
    lbl_time = NULL;
    lbl_det_status = NULL;
    lbl_pir_status = NULL;
    g_detect_on = false;
    g_pir_on = false;
}
