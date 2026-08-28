#include "ui_album.h"
#include "ui_widget.h"
#include "config.h"
#include "image.h"
#include "detect/detect.h"
#include "v4l2_camera.h"
#include "my_font.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>

#define ALBUM_DIR   "album"

/* ============ 相册状态 ============ */
static char album_files[ALBUM_MAX][128];
static int  album_count = 0;

static lv_obj_t *album_list_box = NULL;
static lv_obj_t *album_count_lbl = NULL;

/* 照片查看用 RGB565 缓冲 */
static uint16_t *view_buf = NULL;
static lv_image_dsc_t view_dsc;
static int view_w = 0, view_h = 0;
static lv_obj_t *view_mask = NULL;
static lv_obj_t *view_img = NULL;
static lv_obj_t *view_info_lbl = NULL;

/* ============ 扫描相册目录 ============ */
static int compare_name(const void *a, const void *b)
{
    return strcmp((const char *)b, (const char *)a);
}

static int album_scan(void)
{
    album_count = 0;
    DIR *dir = opendir(ALBUM_DIR);
    if (!dir) {
        mkdir(ALBUM_DIR, 0755);
        return 0;
    }
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && album_count < ALBUM_MAX) {
        if (ent->d_name[0] == '.') continue;
        size_t len = strlen(ent->d_name);
        if (len < 4) continue;
        if (strcasecmp(ent->d_name + len - 4, ".bmp") != 0) continue;
        snprintf(album_files[album_count], sizeof(album_files[0]),
                 "%s", ent->d_name);
        album_count++;
    }
    closedir(dir);
    qsort(album_files, (size_t)album_count, sizeof(album_files[0]), compare_name);
    return album_count;
}

/* ============ 点击相册项: 查看照片 ============ */
static void album_item_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    const char *name = (const char *)lv_obj_get_user_data(btn);
    if (!name) return;
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", ALBUM_DIR, name);
    ui_album_view(path);
}

/* 重建列表 */
static void rebuild_list(void)
{
    if (!album_list_box) return;
    lv_obj_clean(album_list_box);

    album_scan();
    if (album_count_lbl) {
        lv_label_set_text_fmt(album_count_lbl, "%d", album_count);
    }

    if (album_count == 0) {
        lv_obj_t *l = lv_label_create(album_list_box);
        lv_label_set_text(l, "空");
        lv_obj_set_style_text_font(l, FONT_BODY, LV_PART_MAIN);
        lv_obj_set_style_text_color(l, COLOR_GRAY_DARK, LV_PART_MAIN);
        lv_obj_center(l);
        return;
    }

    lv_obj_set_flex_flow(album_list_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(album_list_box, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(album_list_box, 4, LV_PART_MAIN);

    for (int i = 0; i < album_count; i++) {
        lv_obj_t *b = lv_button_create(album_list_box);
        lv_obj_set_size(b, LV_PCT(100), 32);
        lv_obj_set_style_bg_color(b, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_set_style_text_color(b, COLOR_TEXT_DARK, LV_PART_MAIN);
        lv_obj_set_style_radius(b, 6, LV_PART_MAIN);
        lv_obj_set_style_border_width(b, 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(b, COLOR_BORDER, LV_PART_MAIN);
        lv_obj_set_user_data(b, (void *)album_files[i]);
        lv_obj_add_event_cb(b, album_item_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, album_files[i]);
        lv_obj_set_style_text_font(l, FONT_BODY, LV_PART_MAIN);
        lv_obj_set_style_text_color(l, COLOR_TEXT_DARK, LV_PART_MAIN);
        lv_obj_set_width(l, LV_PCT(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 6, 0);
    }
}

void ui_album_refresh(void)
{
    rebuild_list();
}

/* ============ 全屏照片查看 + 二次识别 (1024x600) ============ */
static void view_close_cb(lv_event_t *e);
static void view_reco_cb(lv_event_t *e);

static void view_update_reco(void)
{
    if (!view_buf || view_w <= 0 || view_h <= 0) return;
    if (!detect_is_ready()) {
        if (view_info_lbl) lv_label_set_text(view_info_lbl, "智能识别: 关");
        return;
    }
    detect_obj_t objs[DETECT_MAX_OBJ];
    int n = detect_run(view_buf, view_w, view_h, objs, DETECT_MAX_OBJ);
    if (n > 0) detect_draw(view_buf, view_w, view_h, objs, n);
    if (view_info_lbl) {
        char s[128];
        detect_get_summary(s, sizeof(s));
        lv_label_set_text(view_info_lbl, s);
    }
    if (view_img) lv_obj_invalidate(view_img);
}

static void view_reco_cb(lv_event_t *e)
{
    (void)e;
    view_update_reco();
}

static void view_close_cb(lv_event_t *e)
{
    (void)e;
    if (view_mask) {
        lv_obj_delete(view_mask);
        view_mask = NULL;
        view_img = NULL;
        view_info_lbl = NULL;
    }
}

void ui_album_view(const char *filepath)
{
    if (!view_buf) {
        view_buf = (uint16_t *)malloc(CAM_WIDTH * CAM_HEIGHT * sizeof(uint16_t));
        if (!view_buf) return;
    }

    int w = 0, h = 0;
    if (image_load_bmp_rgb565(filepath, view_buf,
                              CAM_WIDTH * CAM_HEIGHT, &w, &h) != 0) {
        return;
    }
    view_w = w;
    view_h = h;

    memset(&view_dsc, 0, sizeof(view_dsc));
    view_dsc.header.cf     = LV_COLOR_FORMAT_RGB565;
    view_dsc.header.w      = (uint32_t)w;
    view_dsc.header.h      = (uint32_t)h;
    view_dsc.header.stride = (uint32_t)w * 2;
    view_dsc.data          = (const uint8_t *)view_buf;
    view_dsc.data_size     = (uint32_t)w * h * 2;

    /* 全屏遮罩 */
    if (view_mask) lv_obj_delete(view_mask);
    view_mask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(view_mask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(view_mask, lv_color_hex(0x0F172A), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(view_mask, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(view_mask, 0, LV_PART_MAIN);

    /* 图片 (左侧 720x520) */
    view_img = lv_image_create(view_mask);
    lv_image_set_src(view_img, &view_dsc);
    lv_obj_set_size(view_img, 720, 520);
    lv_image_set_align(view_img, LV_IMAGE_ALIGN_CENTER);
    lv_obj_align(view_img, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_set_style_radius(view_img, 12, LV_PART_MAIN);
    lv_obj_set_style_border_width(view_img, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(view_img, lv_color_hex(0x334155), LV_PART_MAIN);

    /* 右侧按钮列 */
    ui_widget_create_btn(view_mask, "智能识别", 240, 56,
        lv_color_hex(0x8B5CF6), lv_color_hex(0x6D28D9),
        LV_ALIGN_TOP_LEFT, 760, 60, 0, view_reco_cb);

    ui_widget_create_btn(view_mask, "返回", 240, 56,
        lv_color_hex(0x475569), lv_color_hex(0x334155),
        LV_ALIGN_TOP_LEFT, 760, 132, 0, view_close_cb);

    /* 信息标签 (右侧下方, 自动换行) */
    view_info_lbl = lv_label_create(view_mask);
    lv_label_set_text(view_info_lbl, "点击识别");
    lv_obj_set_style_text_font(view_info_lbl, FONT_BODY, LV_PART_MAIN);
    lv_obj_set_style_text_color(view_info_lbl, lv_color_hex(0xF1C40F), LV_PART_MAIN);
    lv_obj_set_pos(view_info_lbl, 760, 210);
    lv_obj_set_width(view_info_lbl, 240);
    lv_label_set_long_mode(view_info_lbl, LV_LABEL_LONG_WRAP);
}

/* ============ 相册面板 (适配右侧控制面板) ============ */
static void album_refresh_cb(lv_event_t *e) { (void)e; rebuild_list(); }

lv_obj_t *ui_album_create(lv_obj_t *parent)
{
    /* 相册容器: 宽254, 高230, 位于面板 y=250 处 */
    lv_obj_t *box = ui_widget_create_box(parent, 254, 230,
                                         LV_ALIGN_TOP_LEFT, 16, 250,
                                         lv_color_hex(0xFFFFFF), 0, false);
    lv_obj_set_style_radius(box, 10, LV_PART_MAIN);
    lv_obj_set_style_border_width(box, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(box, lv_color_hex(0xE2E8F0), LV_PART_MAIN);

    /* 标题 + 数量 */
    ui_widget_create_label(box, "相册",
                          LV_ALIGN_TOP_LEFT, 10, 6,
                          FONT_BODY, lv_color_hex(0x475569));

    album_count_lbl = ui_widget_create_label(box, "0",
                                             LV_ALIGN_TOP_RIGHT, -10, 8,
                                             FONT_BODY, lv_color_hex(0x94A3B8));

    /* 刷新按钮 */
    ui_widget_create_btn(box, "新", 40, 24,
        lv_color_hex(0x3B82F6), lv_color_hex(0x2563EB),
        LV_ALIGN_TOP_RIGHT, -10, 34, 0, album_refresh_cb);

    /* 滚动列表: 宽238, 高160, 垂直滚动 */
    album_list_box = ui_widget_create_box(box, 238, 160,
                                          LV_ALIGN_TOP_LEFT, 8, 64,
                                          lv_color_hex(0xF8FAFC), 0, true);
    lv_obj_set_style_radius(album_list_box, 6, LV_PART_MAIN);
    lv_obj_set_scroll_dir(album_list_box, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(album_list_box, LV_SCROLLBAR_MODE_AUTO);

    rebuild_list();
    return box;
}
