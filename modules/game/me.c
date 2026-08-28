#include "me.h"
#include "game.h"
#include "game2048.h"
#include "../integration.h"
#include <stdio.h>
#include <stdlib.h>

static lv_obj_t *main_menu_screen = NULL;

// ========== 切换到像素游戏 ==========
void switch_to_pixel_game(void)
{
    printf("Switching to Pixel Game...\n");
    reset_game();
    
    lv_obj_t *game_screen = lv_obj_create(NULL);
    lv_screen_load(game_screen);
    create_game_ui_on_screen(game_screen, 20, 6, 7);
}

// ========== 切换到2048游戏 ==========
void switch_to_2048_game(void)
{
    printf("Switching to 2048 Game...\n");
    create_game2048_ui();
}

// ========== 主菜单按钮回调 ==========
static void pixel_game_btn_cb(lv_event_t *e)
{
    (void)e;
    switch_to_pixel_game();
}

static void game2048_btn_cb(lv_event_t *e)
{
    (void)e;
    switch_to_2048_game();
}

/* 退出: 返回智能家居主页 */
static void game_exit_cb(lv_event_t *e)
{
    (void)e;
    integration_return_to_home();
}

// ========== 创建主菜单 ==========
void create_main_menu(void)
{
    if (main_menu_screen) {
        lv_obj_delete(main_menu_screen);
        main_menu_screen = NULL;
    }
    
    main_menu_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(main_menu_screen, lv_color_hex(0x1a1a2e), LV_STATE_DEFAULT);
    lv_screen_load(main_menu_screen);
    
    int screen_w = 1024;
    int screen_h = 600;
    
    // ===== 标题 =====
    lv_obj_t *title = lv_label_create(main_menu_screen);
    lv_label_set_text(title, "GAME CENTER");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 50);
    
    // ===== 副标题 =====
    lv_obj_t *subtitle = lv_label_create(main_menu_screen);
    lv_label_set_text(subtitle, "Choose your game");
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 110);
    
    // ===== 像素游戏按钮 =====
    lv_obj_t *pixel_btn = lv_btn_create(main_menu_screen);
    lv_obj_set_size(pixel_btn, 300, 180);
    lv_obj_align(pixel_btn, LV_ALIGN_CENTER, -180, 20);
    lv_obj_set_style_bg_color(pixel_btn, lv_color_hex(0x8E44AD), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(pixel_btn, lv_color_hex(0x6C3483), LV_STATE_PRESSED);
    lv_obj_set_style_radius(pixel_btn, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(pixel_btn, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(pixel_btn, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(pixel_btn, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(pixel_btn, lv_color_hex(0x9B59B6), LV_STATE_DEFAULT);
    
    lv_obj_t *pixel_icon = lv_label_create(pixel_btn);
    lv_label_set_text(pixel_icon, "");   /* 蒙塞特拉字体无emoji字形, 置空避免缺字形警告 */
    lv_obj_set_style_text_font(pixel_icon, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_align(pixel_icon, LV_ALIGN_TOP_MID, 0, 15);
    
    lv_obj_t *pixel_title = lv_label_create(pixel_btn);
    lv_label_set_text(pixel_title, "Pixel Grid Game");
    lv_obj_set_style_text_font(pixel_title, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(pixel_title, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_align(pixel_title, LV_ALIGN_CENTER, 0, 10);
    
    lv_obj_t *pixel_desc = lv_label_create(pixel_btn);
    lv_label_set_text(pixel_desc, "10x10 grid Kill enemies Survive");
    lv_obj_set_style_text_font(pixel_desc, &lv_font_montserrat_12, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(pixel_desc, lv_color_hex(0xBDC3C7), LV_STATE_DEFAULT);
    lv_obj_align(pixel_desc, LV_ALIGN_BOTTOM_MID, 0, -15);
    
    lv_obj_add_event_cb(pixel_btn, pixel_game_btn_cb, LV_EVENT_CLICKED, NULL);
    
    // ===== 2048 游戏按钮 =====
    lv_obj_t *game2048_btn = lv_btn_create(main_menu_screen);
    lv_obj_set_size(game2048_btn, 300, 180);
    lv_obj_align(game2048_btn, LV_ALIGN_CENTER, 180, 20);
    lv_obj_set_style_bg_color(game2048_btn, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(game2048_btn, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_set_style_radius(game2048_btn, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(game2048_btn, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(game2048_btn, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(game2048_btn, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(game2048_btn, lv_color_hex(0xF39C12), LV_STATE_DEFAULT);
    
    lv_obj_t *game2048_icon = lv_label_create(game2048_btn);
    lv_label_set_text(game2048_icon, "");   /* 蒙塞特拉字体无emoji字形, 置空避免缺字形警告 */
    lv_obj_set_style_text_font(game2048_icon, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_align(game2048_icon, LV_ALIGN_TOP_MID, 0, 15);
    
    lv_obj_t *game2048_title = lv_label_create(game2048_btn);
    lv_label_set_text(game2048_title, "2048");
    lv_obj_set_style_text_font(game2048_title, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(game2048_title, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_align(game2048_title, LV_ALIGN_CENTER, 0, 10);
    
    lv_obj_t *game2048_desc = lv_label_create(game2048_btn);
    lv_label_set_text(game2048_desc, "4x4 grid Merge tiles Reach 2048");
    lv_obj_set_style_text_font(game2048_desc, &lv_font_montserrat_12, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(game2048_desc, lv_color_hex(0xBDC3C7), LV_STATE_DEFAULT);
    lv_obj_align(game2048_desc, LV_ALIGN_BOTTOM_MID, 0, -15);
    
    lv_obj_add_event_cb(game2048_btn, game2048_btn_cb, LV_EVENT_CLICKED, NULL);
    
    // ===== 底部信息 =====
    lv_obj_t *footer = lv_label_create(main_menu_screen);
    lv_label_set_text(footer, "Select a game to start playing");
    lv_obj_set_style_text_font(footer, &lv_font_montserrat_14, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(footer, lv_color_hex(0x7F8C8D), LV_STATE_DEFAULT);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -95);

    // ===== 退出按钮(返回启动器) =====
    lv_obj_t *exit_btn = lv_btn_create(main_menu_screen);
    lv_obj_set_size(exit_btn, 200, 56);
    lv_obj_align(exit_btn, LV_ALIGN_BOTTOM_MID, 0, -25);
    lv_obj_set_style_bg_color(exit_btn, lv_color_hex(0x7F8C8D), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exit_btn, lv_color_hex(0x5D6D7E), LV_STATE_PRESSED);
    lv_obj_set_style_radius(exit_btn, 18, LV_STATE_DEFAULT);
    lv_obj_add_event_cb(exit_btn, game_exit_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *exit_lbl = lv_label_create(exit_btn);
    lv_label_set_text(exit_lbl, "Exit");
    lv_obj_set_style_text_font(exit_lbl, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(exit_lbl, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(exit_lbl);

    printf("=== Main Menu Created ===\n");
    printf("1. Pixel Grid Game\n");
    printf("2. 2048\n");
    printf("========================\n");
}