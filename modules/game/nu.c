#include "nu.h"
#include "game.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// 菜单状态
static MenuState menu_state = {
    .high_score = 0,
    .current_difficulty = DIFFICULTY_NORMAL,
    .enemy_shoot_interval = 6,
    .enemy_spawn_interval = 7
};

// 菜单UI元素
static lv_obj_t *menu_screen = NULL;
static lv_obj_t *title_label = NULL;
static lv_obj_t *start_btn = NULL;
static lv_obj_t *high_score_label = NULL;
static lv_obj_t *difficulty_btn_easy = NULL;
static lv_obj_t *difficulty_btn_normal = NULL;
static lv_obj_t *difficulty_btn_hard = NULL;

// 前向声明
static void start_btn_cb(lv_event_t *e);
static void difficulty_btn_cb(lv_event_t *e);
static void menu_back_cb(lv_event_t *e);

/**
 * 从文件读取最高分
 */
static int load_high_score(void)
{
    FILE *fp = fopen("./highscore.txt", "r");
    if (fp == NULL) {
        return 0;
    }
    int score;
    fscanf(fp, "%d", &score);
    fclose(fp);
    return score;
}

/**
 * 保存最高分到文件
 */
static void save_high_score(int score)
{
    FILE *fp = fopen("./highscore.txt", "w");
    if (fp == NULL) {
        return;
    }
    fprintf(fp, "%d", score);
    fclose(fp);
}

/**
 * 更新最高分
 */
void update_high_score(int score)
{
    if (score > menu_state.high_score) {
        menu_state.high_score = score;
        save_high_score(score);
        if (high_score_label) {
            lv_label_set_text_fmt(high_score_label, "Best: %d", menu_state.high_score);
        }
        printf("New high score: %d\n", score);
    }
}

/**
 * 设置难度
 */
void set_difficulty(Difficulty diff)
{
    menu_state.current_difficulty = diff;
    
    switch (diff) {
        case DIFFICULTY_EASY:
            menu_state.enemy_shoot_interval = 8;
            menu_state.enemy_spawn_interval = 8;
            printf("Difficulty: Easy (kill %d, shoot %ds, spawn %ds)\n", 
                   diff, menu_state.enemy_shoot_interval, menu_state.enemy_spawn_interval);
            break;
        case DIFFICULTY_NORMAL:
            menu_state.enemy_shoot_interval = 6;
            menu_state.enemy_spawn_interval = 7;
            printf("Difficulty: Normal (kill %d, shoot %ds, spawn %ds)\n", 
                   diff, menu_state.enemy_shoot_interval, menu_state.enemy_spawn_interval);
            break;
        case DIFFICULTY_HARD:
            menu_state.enemy_shoot_interval = 4;
            menu_state.enemy_spawn_interval = 5;
            printf("Difficulty: Hard (kill %d, shoot %ds, spawn %ds)\n", 
                   diff, menu_state.enemy_shoot_interval, menu_state.enemy_spawn_interval);
            break;
    }
}

/**
 * 开始游戏
 */
void start_game(void)
{
    printf("Starting game with difficulty: %d\n", menu_state.current_difficulty);
    
    lv_obj_t *game_screen = lv_obj_create(NULL);
    lv_screen_load(game_screen);
    
    if (menu_screen) {
        lv_obj_delete(menu_screen);
        menu_screen = NULL;
    }
    
    create_game_ui_on_screen(game_screen, 
                             menu_state.current_difficulty, 
                             menu_state.enemy_shoot_interval,
                             menu_state.enemy_spawn_interval);
}

/**
 * 开始按钮回调
 */
static void start_btn_cb(lv_event_t *e)
{
    printf("Start button clicked!\n");
    start_game();
}

/**
 * 难度按钮回调
 */
static void difficulty_btn_cb(lv_event_t *e)
{
    Difficulty diff = (Difficulty)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t *btn = lv_event_get_target(e);
    
    if (difficulty_btn_easy) {
        lv_obj_set_style_bg_color(difficulty_btn_easy, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    }
    if (difficulty_btn_normal) {
        lv_obj_set_style_bg_color(difficulty_btn_normal, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    }
    if (difficulty_btn_hard) {
        lv_obj_set_style_bg_color(difficulty_btn_hard, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    }
    
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    
    set_difficulty(diff);
}

/**
 * 返回菜单回调
 */
static void menu_back_cb(lv_event_t *e)
{
    printf("Returning to menu\n");
    reset_game();
    create_menu_ui();
}

/**
 * 游戏结束菜单
 */
void show_game_over_menu(void)
{
    printf("Showing game over menu\n");
    
    lv_obj_t *scr = lv_screen_active();
    
    lv_obj_t *overlay = lv_obj_create(scr);
    lv_obj_set_size(overlay, 1024, 600);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(overlay, 0, LV_STATE_DEFAULT);
    lv_obj_move_foreground(overlay);
    
    lv_obj_t *panel = lv_obj_create(overlay);
    lv_obj_set_size(panel, 400, 300);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 3, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(panel, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_move_foreground(panel);
    
    lv_obj_t *title = lv_label_create(panel);
    lv_label_set_text(title, "GAME OVER");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);
    
    extern GameState game;
    lv_obj_t *score_label = lv_label_create(panel);
    lv_label_set_text_fmt(score_label, "Score: %d", game.kill_count);
    lv_obj_set_style_text_font(score_label, &lv_font_montserrat_24, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(score_label, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(score_label, LV_ALIGN_CENTER, 0, -20);
    
    lv_obj_t *best_label = lv_label_create(panel);
    lv_label_set_text_fmt(best_label, "Best: %d", menu_state.high_score);
    lv_obj_set_style_text_font(best_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(best_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    lv_obj_align(best_label, LV_ALIGN_CENTER, 0, 20);
    
    lv_obj_t *back_btn = lv_btn_create(panel);
    lv_obj_set_size(back_btn, 160, 50);
    lv_obj_align(back_btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_set_style_radius(back_btn, 10, LV_STATE_DEFAULT);
    
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "Menu");
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(back_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(back_label);
    lv_obj_add_event_cb(back_btn, menu_back_cb, LV_EVENT_CLICKED, NULL);
}

/**
 * 胜利菜单
 */
void show_win_menu(void)
{
    printf("Showing win menu\n");
    
    lv_obj_t *scr = lv_screen_active();
    
    lv_obj_t *overlay = lv_obj_create(scr);
    lv_obj_set_size(overlay, 1024, 600);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(overlay, 0, LV_STATE_DEFAULT);
    lv_obj_move_foreground(overlay);
    
    lv_obj_t *panel = lv_obj_create(overlay);
    lv_obj_set_size(panel, 400, 300);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 3, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(panel, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_move_foreground(panel);
    
    lv_obj_t *title = lv_label_create(panel);
    lv_label_set_text(title, "YOU WIN!");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);
    
    extern GameState game;
    lv_obj_t *score_label = lv_label_create(panel);
    lv_label_set_text_fmt(score_label, "Score: %d", game.kill_count);
    lv_obj_set_style_text_font(score_label, &lv_font_montserrat_24, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(score_label, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(score_label, LV_ALIGN_CENTER, 0, -20);
    
    lv_obj_t *best_label = lv_label_create(panel);
    lv_label_set_text_fmt(best_label, "Best: %d", menu_state.high_score);
    lv_obj_set_style_text_font(best_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(best_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    lv_obj_align(best_label, LV_ALIGN_CENTER, 0, 20);
    
    lv_obj_t *back_btn = lv_btn_create(panel);
    lv_obj_set_size(back_btn, 160, 50);
    lv_obj_align(back_btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x27AE60), LV_STATE_PRESSED);
    lv_obj_set_style_radius(back_btn, 10, LV_STATE_DEFAULT);
    
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "Menu");
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(back_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(back_label);
    lv_obj_add_event_cb(back_btn, menu_back_cb, LV_EVENT_CLICKED, NULL);
}

/**
 * 创建主菜单UI
 */
void create_menu_ui(void)
{
    menu_state.high_score = load_high_score();
    
    if (menu_screen) {
        lv_obj_delete(menu_screen);
        menu_screen = NULL;
    }
    
    menu_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(menu_screen, lv_color_hex(0x1a1a2e), LV_STATE_DEFAULT);
    lv_screen_load(menu_screen);
    
    // 标题
    title_label = lv_label_create(menu_screen);
    lv_label_set_text(title_label, "10x10 GRID GAME");
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 60);
    
    // 副标题
    lv_obj_t *subtitle = lv_label_create(menu_screen);
    lv_label_set_text(subtitle, "Kill enemies to survive!");
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 120);
    
    // 最高分
    high_score_label = lv_label_create(menu_screen);
    lv_label_set_text_fmt(high_score_label, "Best Score: %d", menu_state.high_score);
    lv_obj_set_style_text_font(high_score_label, &lv_font_montserrat_22, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(high_score_label, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    lv_obj_align(high_score_label, LV_ALIGN_TOP_MID, 0, 170);
    
    // 难度选择
    lv_obj_t *diff_label = lv_label_create(menu_screen);
    lv_label_set_text(diff_label, "Difficulty:");
    lv_obj_set_style_text_font(diff_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(diff_label, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(diff_label, LV_ALIGN_CENTER, -200, -60);
    
    // Easy按钮
    difficulty_btn_easy = lv_btn_create(menu_screen);
    lv_obj_set_size(difficulty_btn_easy, 100, 50);
    lv_obj_align(difficulty_btn_easy, LV_ALIGN_CENTER, -100, -10);
    lv_obj_set_style_bg_color(difficulty_btn_easy, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(difficulty_btn_easy, lv_color_hex(0x2980B9), LV_STATE_PRESSED);
    lv_obj_set_style_radius(difficulty_btn_easy, 10, LV_STATE_DEFAULT);
    lv_obj_t *label_easy = lv_label_create(difficulty_btn_easy);
    lv_label_set_text(label_easy, "Easy");
    lv_obj_set_style_text_font(label_easy, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_easy, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_easy);
    lv_obj_add_event_cb(difficulty_btn_easy, difficulty_btn_cb, LV_EVENT_CLICKED, (void*)DIFFICULTY_EASY);
    
    // Normal按钮（默认选中）
    difficulty_btn_normal = lv_btn_create(menu_screen);
    lv_obj_set_size(difficulty_btn_normal, 100, 50);
    lv_obj_align(difficulty_btn_normal, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_style_bg_color(difficulty_btn_normal, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(difficulty_btn_normal, lv_color_hex(0x27AE60), LV_STATE_PRESSED);
    lv_obj_set_style_radius(difficulty_btn_normal, 10, LV_STATE_DEFAULT);
    lv_obj_t *label_normal = lv_label_create(difficulty_btn_normal);
    lv_label_set_text(label_normal, "Normal");
    lv_obj_set_style_text_font(label_normal, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_normal, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_normal);
    lv_obj_add_event_cb(difficulty_btn_normal, difficulty_btn_cb, LV_EVENT_CLICKED, (void*)DIFFICULTY_NORMAL);
    
    // Hard按钮
    difficulty_btn_hard = lv_btn_create(menu_screen);
    lv_obj_set_size(difficulty_btn_hard, 100, 50);
    lv_obj_align(difficulty_btn_hard, LV_ALIGN_CENTER, 100, -10);
    lv_obj_set_style_bg_color(difficulty_btn_hard, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(difficulty_btn_hard, lv_color_hex(0x2980B9), LV_STATE_PRESSED);
    lv_obj_set_style_radius(difficulty_btn_hard, 10, LV_STATE_DEFAULT);
    lv_obj_t *label_hard = lv_label_create(difficulty_btn_hard);
    lv_label_set_text(label_hard, "Hard");
    lv_obj_set_style_text_font(label_hard, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_hard, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_hard);
    lv_obj_add_event_cb(difficulty_btn_hard, difficulty_btn_cb, LV_EVENT_CLICKED, (void*)DIFFICULTY_HARD);
    
    set_difficulty(DIFFICULTY_NORMAL);
    
    // 开始按钮
    start_btn = lv_btn_create(menu_screen);
    lv_obj_set_size(start_btn, 200, 60);
    lv_obj_align(start_btn, LV_ALIGN_CENTER, 0, 80);
    lv_obj_set_style_bg_color(start_btn, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(start_btn, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_set_style_radius(start_btn, 15, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(start_btn, 15, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(start_btn, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    
    lv_obj_t *start_label = lv_label_create(start_btn);
    lv_label_set_text(start_label, "START");
    lv_obj_set_style_text_font(start_label, &lv_font_montserrat_28, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(start_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(start_label);
    lv_obj_add_event_cb(start_btn, start_btn_cb, LV_EVENT_CLICKED, NULL);
    
    // 底部信息
    lv_obj_t *footer = lv_label_create(menu_screen);
    lv_label_set_text(footer, "Use arrow keys to move | FIRE to shoot");
    lv_obj_set_style_text_font(footer, &lv_font_montserrat_14, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(footer, lv_color_hex(0x7F8C8D), LV_STATE_DEFAULT);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -20);
    
    printf("Menu UI created\n");
}