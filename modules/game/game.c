#include "game.h"
#include "nu.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>

// 全局游戏状态
GameState game = {
    .player_x = 4,
    .player_y = 4,
    .grid_size = GRID_SIZE,
    .cell_size = 50,
    .last_direction = -1,
    .bullet_active = 0,
    .game_over = 0,
    .hp = 2,
    .max_hp = 2,
    .kill_count = 0,
    .win_count = 20,
    .enemy_shoot_interval = 6,
    .enemy_spawn_interval = 7,
    .skill_cooldown = 0,
    .skill_max_cooldown = 20,
    .enemy_bullet_count = 0,
    .enemy_stay_timer = 0,
    .paused = 0
};

// 颜色定义
#define COLOR_BG        lv_color_hex(0xF5E6D3)
#define COLOR_EMPTY     lv_color_hex(0x7BC67E)
#define COLOR_PLAYER    lv_color_hex(0x9B59B6)
#define COLOR_GRID_LINE lv_color_hex(0x8B7D6B)
#define COLOR_BULLET    lv_color_hex(0xFF0000)
#define COLOR_ENEMY     lv_color_hex(0x2C3E50)
#define COLOR_ENEMY_BULLET lv_color_hex(0xE67E22)
#define COLOR_SKILL_BULLET lv_color_hex(0xF1C40F)
#define COLOR_HP_GOOD   lv_color_hex(0x27AE60)
#define COLOR_HP_BAD    lv_color_hex(0xE74C3C)

// 样式定义
static lv_style_t style_btn;
static lv_style_t style_btn_pressed;
static lv_style_t style_label_title;
static lv_style_t style_label_info;

// 前向声明
static void shot_button_cb(lv_event_t *e);
static void skill_button_cb(lv_event_t *e);
static void reset_button_cb(lv_event_t *e);
static void pause_button_cb(lv_event_t *e);
static void menu_button_cb(lv_event_t *e);
static void back_to_menu_cb(lv_event_t *e);
static void bullet_timer_cb(lv_timer_t *timer);
static void enemy_timer_cb(lv_timer_t *timer);
static void enemy_bullet_timer_cb(lv_timer_t *timer);
static void enemy_move_timer_cb(lv_timer_t *timer);
static void skill_timer_cb(lv_timer_t *timer);
static void spawn_enemy(void);
static void check_enemy_proximity(void);
static void fire_enemy_bullets(Enemy *enemy);
static void move_enemies(void);
static void key_press_cb(lv_event_t *e);
static void key_release_cb(lv_event_t *e);
static void key_click_cb(lv_event_t *e);
static void menu_back_cb(lv_event_t *e);
static void fire_skill_bullet(void);
static void update_grid_cell(int x, int y, lv_color_t color, const char *text);
static void clear_grid_cell(int x, int y);
static void refresh_enemy_cell_for_enemy(Enemy *enemy);

// 定时器
static lv_timer_t *bullet_timer = NULL;
static lv_timer_t *enemy_timer = NULL;
static lv_timer_t *enemy_bullet_timer = NULL;
static lv_timer_t *enemy_move_timer = NULL;
static lv_timer_t *skill_timer = NULL;

// 敌人数组
static Enemy enemies[MAX_ENEMIES];
static EnemyBullet enemy_bullets[MAX_ENEMY_BULLETS];
static int enemy_count = 0;

// 游戏UI元素
static lv_obj_t *game_over_overlay = NULL;
static lv_obj_t *game_over_panel = NULL;
static lv_obj_t *skill_label = NULL;
static lv_obj_t *pause_label = NULL;
static lv_obj_t *pause_overlay = NULL;

// 方向按键按下状态
static int key_up_pressed = 0;
static int key_down_pressed = 0;
static int key_left_pressed = 0;
static int key_right_pressed = 0;

/**
 * 更新网格单元
 */
static void update_grid_cell(int x, int y, lv_color_t color, const char *text)
{
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE) return;
    lv_obj_t *cell = game.grid_cells[x][y];
    if (!cell) return;
    
    lv_obj_set_style_bg_color(cell, color, LV_STATE_DEFAULT);
    
    while (lv_obj_get_child_cnt(cell) > 0) {
        lv_obj_t *child = lv_obj_get_child(cell, 0);
        lv_obj_delete(child);
    }
    
    if (text) {
        lv_obj_t *label = lv_label_create(cell);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
        lv_obj_center(label);
    }
}

/**
 * 清除网格单元
 */
static void clear_grid_cell(int x, int y)
{
    update_grid_cell(x, y, COLOR_EMPTY, NULL);
}

/**
 * 刷新玩家格子 - 保持可见
 */
static void refresh_player_cell(void)
{
    update_grid_cell(game.player_x, game.player_y, COLOR_PLAYER, "P");
}

/**
 * 刷新敌人格子
 */
static void refresh_enemy_cell(int idx)
{
    if (idx >= 0 && idx < MAX_ENEMIES && enemies[idx].active) {
        update_grid_cell(enemies[idx].x, enemies[idx].y, COLOR_ENEMY, "E");
    }
}

/**
 * 刷新特定敌人
 */
static void refresh_enemy_cell_for_enemy(Enemy *enemy)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active && enemies[i].x == enemy->x && enemies[i].y == enemy->y) {
            update_grid_cell(enemy->x, enemy->y, COLOR_ENEMY, "E");
            break;
        }
    }
}

/**
 * 初始化样式
 */
static void init_styles(void)
{
    lv_style_init(&style_btn);
    lv_style_set_radius(&style_btn, 15);
    lv_style_set_bg_color(&style_btn, lv_color_hex(0x4A90D9));
    lv_style_set_border_width(&style_btn, 2);
    lv_style_set_border_color(&style_btn, lv_color_hex(0x2C3E50));
    
    lv_style_init(&style_btn_pressed);
    lv_style_set_bg_color(&style_btn_pressed, lv_color_hex(0xE74C3C));
    
    lv_style_init(&style_label_title);
    lv_style_set_text_color(&style_label_title, lv_color_hex(0x2C3E50));
    lv_style_set_text_font(&style_label_title, &lv_font_montserrat_20);
    
    lv_style_init(&style_label_info);
    lv_style_set_text_color(&style_label_info, lv_color_hex(0x2C3E50));
    lv_style_set_text_font(&style_label_info, &lv_font_montserrat_16);
}

/**
 * 方向按键按下回调
 */
static void key_press_cb(lv_event_t *e)
{
    if (game.paused || game.game_over) return;
    
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t *btn = lv_event_get_target(e);
    
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    
    switch (direction) {
        case 0: key_up_pressed = 1; break;
        case 1: key_down_pressed = 1; break;
        case 2: key_left_pressed = 1; break;
        case 3: key_right_pressed = 1; break;
    }
}

/**
 * 方向按键释放回调
 */
static void key_release_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x4A90D9), LV_STATE_DEFAULT);
    
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    switch (direction) {
        case 0: key_up_pressed = 0; break;
        case 1: key_down_pressed = 0; break;
        case 2: key_left_pressed = 0; break;
        case 3: key_right_pressed = 0; break;
    }
}

/**
 * 按键点击回调 - 点击一次移动一次
 */
static void key_click_cb(lv_event_t *e)
{
    if (game.paused || game.game_over) return;
    
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    int dx = 0, dy = 0;
    
    switch (direction) {
        case 0: dy = -1; break;
        case 1: dy = 1; break;
        case 2: dx = -1; break;
        case 3: dx = 1; break;
    }
    
    if (dx != 0 || dy != 0) {
        if (dx > 0) game.last_direction = 3;
        else if (dx < 0) game.last_direction = 2;
        else if (dy < 0) game.last_direction = 0;
        else if (dy > 0) game.last_direction = 1;
        update_player_position(dx, dy);
    }
}

/**
 * 发射技能子弹
 */
static void fire_skill_bullet(void)
{
    if (game.paused || game.game_over) return;
    if (game.skill_cooldown > 0) return;
    if (game.last_direction == -1) return;
    
    game.skill_cooldown = game.skill_max_cooldown;
    if (skill_label) {
        lv_label_set_text_fmt(skill_label, "Skill: %ds", game.skill_cooldown);
    }
    
    int dx[] = {0, 0, -1, 1};
    int dy[] = {-1, 1, 0, 0};
    
    for (int d = 0; d < 4; d++) {
        for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
            if (!enemy_bullets[i].active) {
                enemy_bullets[i].x = game.player_x;
                enemy_bullets[i].y = game.player_y;
                enemy_bullets[i].dx = dx[d];
                enemy_bullets[i].dy = dy[d];
                enemy_bullets[i].active = 1;
                enemy_bullets[i].is_skill = 1;
                break;
            }
        }
    }
    
    // 确保玩家保持可见
    refresh_player_cell();
    
    printf("Skill fired! Cooldown: %ds\n", game.skill_cooldown);
}

/**
 * 技能冷却定时器
 */
static void skill_timer_cb(lv_timer_t *timer)
{
    if (game.game_over) {
        lv_timer_del(timer);
        skill_timer = NULL;
        return;
    }
    if (game.paused) return;
    
    if (game.skill_cooldown > 0) {
        game.skill_cooldown--;
        if (skill_label) {
            if (game.skill_cooldown > 0) {
                lv_label_set_text_fmt(skill_label, "Skill: %ds", game.skill_cooldown);
            } else {
                lv_label_set_text(skill_label, "Skill: Ready");
                lv_obj_set_style_text_color(skill_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
            }
        }
    }
}

/**
 * 创建游戏UI
 */
void create_game_ui_on_screen(lv_obj_t *scr, int win_count, int shoot_interval, int spawn_interval)
{
    // 重置所有定时器
    if (bullet_timer) { lv_timer_del(bullet_timer); bullet_timer = NULL; }
    if (enemy_timer) { lv_timer_del(enemy_timer); enemy_timer = NULL; }
    if (enemy_bullet_timer) { lv_timer_del(enemy_bullet_timer); enemy_bullet_timer = NULL; }
    if (enemy_move_timer) { lv_timer_del(enemy_move_timer); enemy_move_timer = NULL; }
    if (skill_timer) { lv_timer_del(skill_timer); skill_timer = NULL; }
    
    game.win_count = win_count;
    game.enemy_shoot_interval = shoot_interval;
    game.enemy_spawn_interval = spawn_interval;
    game.kill_count = 0;
    game.hp = game.max_hp;
    game.game_over = 0;
    game.paused = 0;
    game.bullet_active = 0;
    game.last_direction = -1;
    game.skill_cooldown = 0;
    game.enemy_bullet_count = 0;
    game.enemy_stay_timer = 0;
    
    key_up_pressed = 0;
    key_down_pressed = 0;
    key_left_pressed = 0;
    key_right_pressed = 0;
    
    init_styles();
    srand(time(NULL));
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemies[i].active = 0;
        enemies[i].stay_timer = 0;
        enemies[i].bullet_cooldown = 0;
    }
    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        enemy_bullets[i].active = 0;
        enemy_bullets[i].is_skill = 0;
    }
    enemy_count = 0;
    
    lv_obj_set_style_bg_color(scr, COLOR_BG, LV_STATE_DEFAULT);
    
    int screen_w = 1024;
    int screen_h = 600;
    
    int left_area_w = 200;
    int right_area_w = 160;
    int grid_area_w = screen_w - left_area_w - right_area_w - 40;
    int grid_area_h = screen_h - 80;
    
    int cell_size = (grid_area_w < grid_area_h) ? grid_area_w / GRID_SIZE : grid_area_h / GRID_SIZE;
    cell_size = cell_size - 2;
    
    int grid_start_x = left_area_w + (grid_area_w - cell_size * GRID_SIZE) / 2;
    int grid_start_y = 40 + (grid_area_h - cell_size * GRID_SIZE) / 2;
    
    game.cell_size = cell_size;
    game.offset_x = grid_start_x;
    game.offset_y = grid_start_y;
    game.grid_size = GRID_SIZE;
    
    // 创建网格
    for (int y = 0; y < GRID_SIZE; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            int pos_x = grid_start_x + x * cell_size;
            int pos_y = grid_start_y + y * cell_size;
            
            lv_obj_t *cell = lv_obj_create(scr);
            lv_obj_set_size(cell, cell_size - 1, cell_size - 1);
            lv_obj_set_pos(cell, pos_x, pos_y);
            
            lv_obj_set_style_radius(cell, 2, LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(cell, 1, LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(cell, COLOR_GRID_LINE, LV_STATE_DEFAULT);
            
            lv_obj_set_style_bg_color(cell, COLOR_EMPTY, LV_STATE_DEFAULT);
            
            game.grid_cells[x][y] = cell;
        }
    }
    
    // 显示玩家
    refresh_player_cell();
    
    // 信息标签
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Grid Game");
    lv_obj_add_style(title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 10, 10);
    
    lv_obj_t *coord_label = lv_label_create(scr);
    lv_label_set_text_fmt(coord_label, "Pos: (%d, %d)", game.player_x, game.player_y);
    lv_obj_add_style(coord_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_align(coord_label, LV_ALIGN_TOP_LEFT, 10, 40);
    game.player_label = coord_label;
    
    lv_obj_t *hp_label = lv_label_create(scr);
    lv_label_set_text_fmt(hp_label, "HP: %d/%d", game.hp, game.max_hp);
    lv_obj_add_style(hp_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(hp_label, COLOR_HP_GOOD, LV_STATE_DEFAULT);
    lv_obj_align(hp_label, LV_ALIGN_TOP_LEFT, 10, 70);
    game.hp_label = hp_label;
    
    lv_obj_t *kill_label = lv_label_create(scr);
    lv_label_set_text_fmt(kill_label, "Kills: %d/%d", game.kill_count, game.win_count);
    lv_obj_add_style(kill_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_align(kill_label, LV_ALIGN_TOP_LEFT, 10, 100);
    game.kill_label = kill_label;
    
    lv_obj_t *bullet_label = lv_label_create(scr);
    lv_label_set_text(bullet_label, "Bullet: Ready");
    lv_obj_add_style(bullet_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_align(bullet_label, LV_ALIGN_TOP_LEFT, 10, 130);
    game.bullet_status_label = bullet_label;
    
    lv_obj_t *dir_label = lv_label_create(scr);
    lv_label_set_text(dir_label, "Last Dir: NONE");
    lv_obj_add_style(dir_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_align(dir_label, LV_ALIGN_TOP_LEFT, 10, 160);
    game.direction_label = dir_label;
    
    lv_obj_t *enemy_label = lv_label_create(scr);
    lv_label_set_text(enemy_label, "Enemies: 0/4");
    lv_obj_add_style(enemy_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_align(enemy_label, LV_ALIGN_TOP_LEFT, 10, 190);
    game.enemy_status_label = enemy_label;
    
    skill_label = lv_label_create(scr);
    lv_label_set_text(skill_label, "Skill: Ready");
    lv_obj_add_style(skill_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(skill_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    lv_obj_align(skill_label, LV_ALIGN_TOP_LEFT, 10, 220);
    
    pause_label = lv_label_create(scr);
    lv_label_set_text(pause_label, "");
    lv_obj_add_style(pause_label, &style_label_info, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(pause_label, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_align(pause_label, LV_ALIGN_TOP_RIGHT, -120, 40);
    
    // 暂停遮罩
    pause_overlay = lv_obj_create(scr);
    lv_obj_set_size(pause_overlay, 1024, 600);
    lv_obj_set_pos(pause_overlay, 0, 0);
    lv_obj_set_style_bg_color(pause_overlay, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(pause_overlay, LV_OPA_60, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(pause_overlay, 0, LV_STATE_DEFAULT);
    lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(pause_overlay);
    
    lv_obj_t *pause_text = lv_label_create(pause_overlay);
    lv_label_set_text(pause_text, "PAUSED");
    lv_obj_set_style_text_font(pause_text, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(pause_text, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(pause_text);
    
    // 顶部按钮
    lv_obj_t *btn_back = lv_btn_create(scr);
    lv_obj_set_size(btn_back, 70, 32);
    lv_obj_set_pos(btn_back, screen_w - 330, 10);
    lv_obj_set_style_radius(btn_back, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x2980B9), LV_STATE_PRESSED);
    lv_obj_t *l_back = lv_label_create(btn_back);
    lv_label_set_text(l_back, "BACK");
    lv_obj_set_style_text_font(l_back, &lv_font_montserrat_12, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(l_back, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(l_back);
    lv_obj_add_event_cb(btn_back, back_to_menu_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *btn_reset = lv_btn_create(scr);
    lv_obj_set_size(btn_reset, 70, 32);
    lv_obj_set_pos(btn_reset, screen_w - 90, 10);
    lv_obj_set_style_radius(btn_reset, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_reset, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_reset, lv_color_hex(0xC0392B), LV_STATE_PRESSED);
    lv_obj_t *l_reset = lv_label_create(btn_reset);
    lv_label_set_text(l_reset, "R");
    lv_obj_set_style_text_font(l_reset, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(l_reset, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(l_reset);
    lv_obj_add_event_cb(btn_reset, reset_button_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *btn_pause = lv_btn_create(scr);
    lv_obj_set_size(btn_pause, 70, 32);
    lv_obj_set_pos(btn_pause, screen_w - 170, 10);
    lv_obj_set_style_radius(btn_pause, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_pause, lv_color_hex(0xF39C12), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_pause, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_t *l_pause = lv_label_create(btn_pause);
    lv_label_set_text(l_pause, "P");
    lv_obj_set_style_text_font(l_pause, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(l_pause, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(l_pause);
    lv_obj_add_event_cb(btn_pause, pause_button_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *btn_menu = lv_btn_create(scr);
    lv_obj_set_size(btn_menu, 70, 32);
    lv_obj_set_pos(btn_menu, screen_w - 250, 10);
    lv_obj_set_style_radius(btn_menu, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_menu, lv_color_hex(0x8E44AD), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_menu, lv_color_hex(0x6C3483), LV_STATE_PRESSED);
    lv_obj_t *l_menu = lv_label_create(btn_menu);
    lv_label_set_text(l_menu, "M");
    lv_obj_set_style_text_font(l_menu, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(l_menu, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(l_menu);
    lv_obj_add_event_cb(btn_menu, menu_button_cb, LV_EVENT_CLICKED, NULL);
    
    // 方向按键
    int btn_size = 75;
    int spacing = 15;
    int center_x = left_area_w / 2;
    int center_y = screen_h / 2 + 50;
    
    lv_obj_t *btn_up = lv_btn_create(scr);
    lv_obj_set_size(btn_up, btn_size, btn_size);
    lv_obj_set_pos(btn_up, center_x - btn_size/2, center_y - btn_size - spacing);
    lv_obj_set_style_radius(btn_up, 12, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_up, lv_color_hex(0x4A90D9), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_up, lv_color_hex(0x2ECC71), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_up, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_up, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_t *label_up = lv_label_create(btn_up);
    lv_label_set_text(label_up, "UP");
    lv_obj_set_style_text_font(label_up, &lv_font_montserrat_16, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_up, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_up);
    lv_obj_add_event_cb(btn_up, key_press_cb, LV_EVENT_PRESSED, (void*)0);
    lv_obj_add_event_cb(btn_up, key_release_cb, LV_EVENT_RELEASED, (void*)0);
    lv_obj_add_event_cb(btn_up, key_click_cb, LV_EVENT_CLICKED, (void*)0);
    
    lv_obj_t *btn_down = lv_btn_create(scr);
    lv_obj_set_size(btn_down, btn_size, btn_size);
    lv_obj_set_pos(btn_down, center_x - btn_size/2, center_y + spacing);
    lv_obj_set_style_radius(btn_down, 12, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_down, lv_color_hex(0x4A90D9), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_down, lv_color_hex(0x2ECC71), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_down, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_down, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_t *label_down = lv_label_create(btn_down);
    lv_label_set_text(label_down, "DOWN");
    lv_obj_set_style_text_font(label_down, &lv_font_montserrat_16, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_down, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_down);
    lv_obj_add_event_cb(btn_down, key_press_cb, LV_EVENT_PRESSED, (void*)1);
    lv_obj_add_event_cb(btn_down, key_release_cb, LV_EVENT_RELEASED, (void*)1);
    lv_obj_add_event_cb(btn_down, key_click_cb, LV_EVENT_CLICKED, (void*)1);
    
    lv_obj_t *btn_left = lv_btn_create(scr);
    lv_obj_set_size(btn_left, btn_size, btn_size);
    lv_obj_set_pos(btn_left, center_x - btn_size - spacing, center_y - btn_size/2);
    lv_obj_set_style_radius(btn_left, 12, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_left, lv_color_hex(0x4A90D9), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_left, lv_color_hex(0x2ECC71), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_left, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_left, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_t *label_left = lv_label_create(btn_left);
    lv_label_set_text(label_left, "LEFT");
    lv_obj_set_style_text_font(label_left, &lv_font_montserrat_16, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_left, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_left);
    lv_obj_add_event_cb(btn_left, key_press_cb, LV_EVENT_PRESSED, (void*)2);
    lv_obj_add_event_cb(btn_left, key_release_cb, LV_EVENT_RELEASED, (void*)2);
    lv_obj_add_event_cb(btn_left, key_click_cb, LV_EVENT_CLICKED, (void*)2);
    
    lv_obj_t *btn_right = lv_btn_create(scr);
    lv_obj_set_size(btn_right, btn_size, btn_size);
    lv_obj_set_pos(btn_right, center_x + spacing, center_y - btn_size/2);
    lv_obj_set_style_radius(btn_right, 12, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_right, lv_color_hex(0x4A90D9), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_right, lv_color_hex(0x2ECC71), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_right, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_right, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_t *label_right = lv_label_create(btn_right);
    lv_label_set_text(label_right, "RIGHT");
    lv_obj_set_style_text_font(label_right, &lv_font_montserrat_16, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_right, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_right);
    lv_obj_add_event_cb(btn_right, key_press_cb, LV_EVENT_PRESSED, (void*)3);
    lv_obj_add_event_cb(btn_right, key_release_cb, LV_EVENT_RELEASED, (void*)3);
    lv_obj_add_event_cb(btn_right, key_click_cb, LV_EVENT_CLICKED, (void*)3);
    
    // SHOT按钮
    int shot_btn_w = 90;
    int shot_btn_h = 90;
    int shot_x = screen_w - right_area_w + (right_area_w - shot_btn_w) / 2;
    int shot_y = (screen_h - shot_btn_h) / 2 + 10;
    
    lv_obj_t *btn_shot = lv_btn_create(scr);
    lv_obj_set_size(btn_shot, shot_btn_w, shot_btn_h);
    lv_obj_set_pos(btn_shot, shot_x, shot_y);
    lv_obj_set_style_radius(btn_shot, 45, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_shot, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_shot, lv_color_hex(0xC0392B), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_shot, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_shot, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn_shot, 10, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(btn_shot, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    
    lv_obj_t *label_shot = lv_label_create(btn_shot);
    lv_label_set_text(label_shot, "FIRE");
    lv_obj_set_style_text_font(label_shot, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_shot, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(label_shot);
    lv_obj_add_event_cb(btn_shot, shot_button_cb, LV_EVENT_CLICKED, NULL);
    
    // SKILL按钮
    int skill_btn_w = 90;
    int skill_btn_h = 90;
    int skill_x = screen_w - right_area_w + (right_area_w - skill_btn_w) / 2;
    int skill_y = (screen_h - skill_btn_h) / 2 + 10 + shot_btn_h + 15;
    
    lv_obj_t *btn_skill = lv_btn_create(scr);
    lv_obj_set_size(btn_skill, skill_btn_w, skill_btn_h);
    lv_obj_set_pos(btn_skill, skill_x, skill_y);
    lv_obj_set_style_radius(btn_skill, 45, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_skill, lv_color_hex(0x8E44AD), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn_skill, lv_color_hex(0x6C3483), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn_skill, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn_skill, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn_skill, 10, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(btn_skill, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    
    lv_obj_t *label_skill = lv_label_create(btn_skill);
    lv_label_set_text(label_skill, "SKILL");
    lv_obj_set_style_text_font(label_skill, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label_skill, lv_color_hex(0xFFD700), LV_STATE_DEFAULT);
    lv_obj_center(label_skill);
    lv_obj_add_event_cb(btn_skill, skill_button_cb, LV_EVENT_CLICKED, NULL);
    
    // Game Over图片
    game.game_over_img = lv_image_create(scr);
    lv_image_set_src(game.game_over_img, "A:/home/wyy/bmp/game_over.bmp");
    lv_obj_set_size(game.game_over_img, 1024, 600);
    lv_obj_set_pos(game.game_over_img, 0, 0);
    lv_obj_add_flag(game.game_over_img, LV_OBJ_FLAG_HIDDEN);
    
    // 胜利GIF
    game.win_gif = lv_gif_create(scr);
    lv_gif_set_src(game.win_gif, "A:1.gif");
    lv_obj_set_size(game.win_gif, 1024, 600);
    lv_obj_set_pos(game.win_gif, 0, 0);
    lv_obj_add_flag(game.win_gif, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(game.win_gif);
    
    if (game_over_overlay) {
        lv_obj_delete(game_over_overlay);
        game_over_overlay = NULL;
        game_over_panel = NULL;
    }
    
    printf("=== Game UI Created ===\n");
    printf("Grid: %dx%d\n", GRID_SIZE, GRID_SIZE);
    printf("Player at: (%d, %d)\n", game.player_x, game.player_y);
    printf("HP: %d/%d, Win at: %d kills\n", game.hp, game.max_hp, game.win_count);
    printf("Enemy shoot: %ds, spawn: %ds\n", game.enemy_shoot_interval, game.enemy_spawn_interval);
    printf("========================\n");
    
    // 启动定时器
    enemy_timer = lv_timer_create(enemy_timer_cb, game.enemy_spawn_interval * 1000, NULL);
    enemy_bullet_timer = lv_timer_create(enemy_bullet_timer_cb, 900, NULL);
    enemy_move_timer = lv_timer_create(enemy_move_timer_cb, 500, NULL);
    skill_timer = lv_timer_create(skill_timer_cb, 1000, NULL);
}

/**
 * 移动敌人
 */
static void move_enemies(void)
{
    if (game.paused || game.game_over) return;
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].active) continue;
        
        if (enemies[i].stay_timer > 0) {
            enemies[i].stay_timer--;
            refresh_enemy_cell(i);
            continue;
        }
        
        int ex = enemies[i].x;
        int ey = enemies[i].y;
        int px = game.player_x;
        int py = game.player_y;
        
        int dist = abs(ex - px) + abs(ey - py);
        if (dist <= 5) {
            refresh_enemy_cell(i);
            continue;
        }
        
        int dx = 0, dy = 0;
        if (ex < px) dx = 1;
        else if (ex > px) dx = -1;
        if (ey < py) dy = 1;
        else if (ey > py) dy = -1;
        
        if (dx != 0 && dy != 0) {
            if (rand() % 2 == 0) dy = 0;
            else dx = 0;
        }
        
        int new_x = ex + dx;
        int new_y = ey + dy;
        
        if (new_x < 0 || new_x >= GRID_SIZE || new_y < 0 || new_y >= GRID_SIZE) {
            refresh_enemy_cell(i);
            continue;
        }
        
        int occupied = 0;
        for (int j = 0; j < MAX_ENEMIES; j++) {
            if (j != i && enemies[j].active && enemies[j].x == new_x && enemies[j].y == new_y) {
                occupied = 1;
                break;
            }
        }
        if (occupied) {
            refresh_enemy_cell(i);
            continue;
        }
        if (new_x == game.player_x && new_y == game.player_y) {
            refresh_enemy_cell(i);
            continue;
        }
        
        clear_grid_cell(ex, ey);
        enemies[i].x = new_x;
        enemies[i].y = new_y;
        update_grid_cell(new_x, new_y, COLOR_ENEMY, "E");
    }
}

/**
 * 敌人移动定时器
 */
static void enemy_move_timer_cb(lv_timer_t *timer)
{
    move_enemies();
    check_enemy_proximity();
}

/**
 * 更新玩家位置
 */
void update_player_position(int dx, int dy)
{
    if (game.paused || game.game_over) return;
    
    int new_x = game.player_x + dx;
    int new_y = game.player_y + dy;
    
    if (new_x < 0 || new_x >= GRID_SIZE || new_y < 0 || new_y >= GRID_SIZE) return;
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active && enemies[i].x == new_x && enemies[i].y == new_y) return;
    }
    
    int old_x = game.player_x;
    int old_y = game.player_y;
    
    game.player_x = new_x;
    game.player_y = new_y;
    
    clear_grid_cell(old_x, old_y);
    refresh_player_cell();
    
    if (game.player_label) {
        lv_label_set_text_fmt(game.player_label, "Pos: (%d, %d)", new_x, new_y);
    }
}

/**
 * 生成敌人
 */
static void spawn_enemy(void)
{
    if (game.paused || game.game_over) return;
    
    int active_count = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) active_count++;
    }
    if (active_count >= MAX_ENEMIES) return;
    
    int empty_cells[100][2];
    int empty_count = 0;
    
    for (int y = 0; y < GRID_SIZE; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            int is_occupied = 0;
            if (x == game.player_x && y == game.player_y) is_occupied = 1;
            for (int i = 0; i < MAX_ENEMIES; i++) {
                if (enemies[i].active && enemies[i].x == x && enemies[i].y == y) {
                    is_occupied = 1;
                }
            }
            if (!is_occupied) {
                empty_cells[empty_count][0] = x;
                empty_cells[empty_count][1] = y;
                empty_count++;
            }
        }
    }
    
    if (empty_count == 0) return;
    
    int idx = rand() % empty_count;
    int ex = empty_cells[idx][0];
    int ey = empty_cells[idx][1];
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].active) {
            enemies[i].x = ex;
            enemies[i].y = ey;
            enemies[i].active = 1;
            enemies[i].bullet_cooldown = 0;
            enemies[i].stay_timer = 0;
            enemy_count++;
            update_grid_cell(ex, ey, COLOR_ENEMY, "E");
            if (game.enemy_status_label) {
                lv_label_set_text_fmt(game.enemy_status_label, "Enemies: %d/4", enemy_count);
            }
            break;
        }
    }
}

/**
 * 检查敌人接近
 */
static void check_enemy_proximity(void)
{
    if (game.paused || game.game_over) return;
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].active) continue;
        
        if (enemies[i].bullet_cooldown > 0) {
            enemies[i].bullet_cooldown--;
        }
        
        int dist = abs(game.player_x - enemies[i].x) + abs(game.player_y - enemies[i].y);
        if (dist <= 5 && enemies[i].bullet_cooldown <= 0) {
            fire_enemy_bullets(&enemies[i]);
            enemies[i].bullet_cooldown = game.enemy_shoot_interval;
            enemies[i].stay_timer = 5;
            refresh_enemy_cell(i);
        }
    }
}

/**
 * 敌人发射子弹
 */
static void fire_enemy_bullets(Enemy *enemy)
{
    int dirs[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    for (int d = 0; d < 4; d++) {
        for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
            if (!enemy_bullets[i].active) {
                enemy_bullets[i].x = enemy->x;
                enemy_bullets[i].y = enemy->y;
                enemy_bullets[i].dx = dirs[d][0];
                enemy_bullets[i].dy = dirs[d][1];
                enemy_bullets[i].active = 1;
                enemy_bullets[i].is_skill = 0;
                break;
            }
        }
    }
    refresh_enemy_cell_for_enemy(enemy);
}

/**
 * 敌人子弹定时器
 */
static void enemy_bullet_timer_cb(lv_timer_t *timer)
{
    if (game.game_over) {
        for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
            if (enemy_bullets[i].active) {
                enemy_bullets[i].active = 0;
                if (game.player_x == enemy_bullets[i].x && game.player_y == enemy_bullets[i].y) {
                    refresh_player_cell();
                } else {
                    int has_enemy = 0;
                    for (int e = 0; e < MAX_ENEMIES; e++) {
                        if (enemies[e].active && enemies[e].x == enemy_bullets[i].x && 
                            enemies[e].y == enemy_bullets[i].y) {
                            has_enemy = 1;
                            refresh_enemy_cell(e);
                            break;
                        }
                    }
                    if (!has_enemy) {
                        clear_grid_cell(enemy_bullets[i].x, enemy_bullets[i].y);
                    }
                }
            }
        }
        return;
    }
    if (game.paused) return;
    
    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        if (!enemy_bullets[i].active) continue;
        
        if (enemy_bullets[i].is_skill) {
            for (int e = 0; e < MAX_ENEMIES; e++) {
                if (enemies[e].active && enemies[e].x == enemy_bullets[i].x && 
                    enemies[e].y == enemy_bullets[i].y) {
                    clear_grid_cell(enemies[e].x, enemies[e].y);
                    enemies[e].active = 0;
                    enemy_count--;
                    game.kill_count++;
                    if (game.kill_label) {
                        lv_label_set_text_fmt(game.kill_label, "Kills: %d/%d", 
                                              game.kill_count, game.win_count);
                    }
                    if (game.enemy_status_label) {
                        lv_label_set_text_fmt(game.enemy_status_label, "Enemies: %d/4", enemy_count);
                    }
                    enemy_bullets[i].active = 0;
                    if (game.kill_count >= game.win_count) {
                        show_win();
                    }
                    break;
                }
            }
            if (!enemy_bullets[i].active) continue;
        }
        
        int bx = enemy_bullets[i].x;
        int by = enemy_bullets[i].y;
        if (game.player_x == bx && game.player_y == by) {
            refresh_player_cell();
        } else {
            int has_enemy = 0;
            for (int e = 0; e < MAX_ENEMIES; e++) {
                if (enemies[e].active && enemies[e].x == bx && enemies[e].y == by) {
                    has_enemy = 1;
                    refresh_enemy_cell(e);
                    break;
                }
            }
            if (!has_enemy) {
                clear_grid_cell(bx, by);
            }
        }
        
        int next_x = enemy_bullets[i].x + enemy_bullets[i].dx;
        int next_y = enemy_bullets[i].y + enemy_bullets[i].dy;
        
        if (next_x < 0 || next_x >= GRID_SIZE || next_y < 0 || next_y >= GRID_SIZE) {
            enemy_bullets[i].active = 0;
            continue;
        }
        
        if (enemy_bullets[i].is_skill) {
            for (int e = 0; e < MAX_ENEMIES; e++) {
                if (enemies[e].active && enemies[e].x == next_x && enemies[e].y == next_y) {
                    clear_grid_cell(enemies[e].x, enemies[e].y);
                    enemies[e].active = 0;
                    enemy_count--;
                    game.kill_count++;
                    if (game.kill_label) {
                        lv_label_set_text_fmt(game.kill_label, "Kills: %d/%d", 
                                              game.kill_count, game.win_count);
                    }
                    if (game.enemy_status_label) {
                        lv_label_set_text_fmt(game.enemy_status_label, "Enemies: %d/4", enemy_count);
                    }
                    enemy_bullets[i].active = 0;
                    if (game.kill_count >= game.win_count) {
                        show_win();
                    }
                    break;
                }
            }
            if (!enemy_bullets[i].active) continue;
        }
        
        if (!enemy_bullets[i].is_skill && next_x == game.player_x && next_y == game.player_y) {
            enemy_bullets[i].active = 0;
            game.hp--;
            if (game.hp_label) {
                lv_label_set_text_fmt(game.hp_label, "HP: %d/%d", game.hp, game.max_hp);
                if (game.hp <= 0) {
                    lv_obj_set_style_text_color(game.hp_label, COLOR_HP_BAD, LV_STATE_DEFAULT);
                }
            }
            refresh_player_cell();
            if (game.hp <= 0) {
                show_game_over();
            }
            return;
        }
        
        enemy_bullets[i].x = next_x;
        enemy_bullets[i].y = next_y;
        
        int has_player = (game.player_x == next_x && game.player_y == next_y);
        int has_enemy = 0;
        for (int e = 0; e < MAX_ENEMIES; e++) {
            if (enemies[e].active && enemies[e].x == next_x && enemies[e].y == next_y) {
                has_enemy = 1;
                break;
            }
        }
        
        if (has_player) {
            update_grid_cell(next_x, next_y, 
                enemy_bullets[i].is_skill ? COLOR_SKILL_BULLET : COLOR_ENEMY_BULLET, 
                enemy_bullets[i].is_skill ? "S" : "o");
        } else if (has_enemy) {
            update_grid_cell(next_x, next_y, 
                enemy_bullets[i].is_skill ? COLOR_SKILL_BULLET : COLOR_ENEMY_BULLET, 
                enemy_bullets[i].is_skill ? "S" : "o");
        } else {
            lv_color_t color = enemy_bullets[i].is_skill ? COLOR_SKILL_BULLET : COLOR_ENEMY_BULLET;
            const char *text = enemy_bullets[i].is_skill ? "S" : "o";
            update_grid_cell(next_x, next_y, color, text);
        }
    }
}

/**
 * 敌人定时器
 */
static void enemy_timer_cb(lv_timer_t *timer)
{
    spawn_enemy();
}

/**
 * 玩家子弹定时器
 */
static void bullet_timer_cb(lv_timer_t *timer)
{
    if (game.paused || game.game_over || !game.bullet_active) {
        if (!game.bullet_active) {
            refresh_player_cell();
            lv_timer_del(timer);
            bullet_timer = NULL;
        }
        return;
    }
    
    int dx[] = {0, 0, -1, 1};
    int dy[] = {-1, 1, 0, 0};
    
    if (game.bullet_x == game.player_x && game.bullet_y == game.player_y) {
        refresh_player_cell();
    } else {
        clear_grid_cell(game.bullet_x, game.bullet_y);
    }
    
    int next_x = game.bullet_x + dx[game.bullet_direction];
    int next_y = game.bullet_y + dy[game.bullet_direction];
    
    if (next_x < 0 || next_x >= GRID_SIZE || next_y < 0 || next_y >= GRID_SIZE) {
        game.bullet_active = 0;
        if (game.bullet_status_label) {
            lv_label_set_text(game.bullet_status_label, "Bullet: Disappeared");
        }
        refresh_player_cell();
        lv_timer_del(timer);
        bullet_timer = NULL;
        return;
    }
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active && enemies[i].x == next_x && enemies[i].y == next_y) {
            clear_grid_cell(enemies[i].x, enemies[i].y);
            enemies[i].active = 0;
            enemy_count--;
            game.kill_count++;
            game.bullet_active = 0;
            
            if (game.kill_label) {
                lv_label_set_text_fmt(game.kill_label, "Kills: %d/%d", 
                                      game.kill_count, game.win_count);
            }
            if (game.enemy_status_label) {
                lv_label_set_text_fmt(game.enemy_status_label, "Enemies: %d/4", enemy_count);
            }
            if (game.bullet_status_label) {
                lv_label_set_text(game.bullet_status_label, "Bullet: Hit Enemy");
            }
            refresh_player_cell();
            if (game.kill_count >= game.win_count) {
                show_win();
            }
            lv_timer_del(timer);
            bullet_timer = NULL;
            return;
        }
    }
    
    game.bullet_x = next_x;
    game.bullet_y = next_y;
    
    update_grid_cell(next_x, next_y, COLOR_BULLET, "o");
    
    if (next_x == game.player_x && next_y == game.player_y) {
        update_grid_cell(next_x, next_y, COLOR_BULLET, "o");
    }
    
    if (game.bullet_status_label) {
        const char* dir_names[] = {"UP", "DOWN", "LEFT", "RIGHT"};
        lv_label_set_text_fmt(game.bullet_status_label, "Bullet: (%d,%d) %s", 
                              next_x, next_y, dir_names[game.bullet_direction]);
    }
}

/**
 * 发射玩家子弹
 */
void fire_bullet(void)
{
    if (game.paused || game.game_over) return;
    if (game.bullet_active) return;
    if (game.last_direction == -1) return;
    
    int dx[] = {0, 0, -1, 1};
    int dy[] = {-1, 1, 0, 0};
    int next_x = game.player_x + dx[game.last_direction];
    int next_y = game.player_y + dy[game.last_direction];
    
    if (next_x < 0 || next_x >= GRID_SIZE || next_y < 0 || next_y >= GRID_SIZE) return;
    
    game.bullet_x = game.player_x;
    game.bullet_y = game.player_y;
    game.bullet_direction = game.last_direction;
    game.bullet_active = 1;
    
    refresh_player_cell();
    update_grid_cell(game.bullet_x, game.bullet_y, COLOR_BULLET, "o");
    
    const char* dir_names[] = {"UP", "DOWN", "LEFT", "RIGHT"};
    if (game.bullet_status_label) {
        lv_label_set_text_fmt(game.bullet_status_label, "Bullet: Firing %s", 
                              dir_names[game.last_direction]);
    }
    
    if (bullet_timer) {
        lv_timer_del(bullet_timer);
    }
    bullet_timer = lv_timer_create(bullet_timer_cb, 500, NULL);
}

/**
 * SHOT按钮回调
 */
static void shot_button_cb(lv_event_t *e)
{
    if (game.paused || game.game_over) return;
    fire_bullet();
}

/**
 * SKILL按钮回调
 */
static void skill_button_cb(lv_event_t *e)
{
    if (game.paused || game.game_over) return;
    fire_skill_bullet();
}

/**
 * RESET按钮回调
 */
static void reset_button_cb(lv_event_t *e)
{
    printf("Reset button clicked!\n");
    reset_game();
}

/**
 * 暂停按钮回调
 */
static void pause_button_cb(lv_event_t *e)
{
    if (game.game_over) return;
    
    game.paused = !game.paused;
    
    if (game.paused) {
        if (pause_label) lv_label_set_text(pause_label, "PAUSED");
        if (pause_overlay) lv_obj_remove_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
        if (enemy_timer) lv_timer_pause(enemy_timer);
        if (enemy_bullet_timer) lv_timer_pause(enemy_bullet_timer);
        if (enemy_move_timer) lv_timer_pause(enemy_move_timer);
        if (skill_timer) lv_timer_pause(skill_timer);
        if (bullet_timer) lv_timer_pause(bullet_timer);
        printf("Game paused\n");
    } else {
        if (pause_label) lv_label_set_text(pause_label, "");
        if (pause_overlay) lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
        if (enemy_timer) lv_timer_resume(enemy_timer);
        if (enemy_bullet_timer) lv_timer_resume(enemy_bullet_timer);
        if (enemy_move_timer) lv_timer_resume(enemy_move_timer);
        if (skill_timer) lv_timer_resume(skill_timer);
        if (bullet_timer) lv_timer_resume(bullet_timer);
        printf("Game resumed\n");
    }
}

/**
 * 返回菜单按钮回调
 */
static void menu_button_cb(lv_event_t *e)
{
    printf("Menu button clicked!\n");
    reset_game();
    if (pause_overlay) lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
    if (game_over_overlay) {
        lv_obj_delete(game_over_overlay);
        game_over_overlay = NULL;
        game_over_panel = NULL;
    }
    create_menu_ui();
}

/**
 * 返回主菜单回调
 */
static void back_to_menu_cb(lv_event_t *e)
{
    (void)e;
    printf("Back to main menu...\n");
    extern void create_main_menu(void);
    reset_game();
    if (pause_overlay) lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
    if (game_over_overlay) {
        lv_obj_delete(game_over_overlay);
        game_over_overlay = NULL;
        game_over_panel = NULL;
    }
    create_main_menu();
}

/**
 * 返回菜单回调
 */
static void menu_back_cb(lv_event_t *e)
{
    printf("Returning to menu\n");
    reset_game();
    if (pause_overlay) lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
    if (game_over_overlay) {
        lv_obj_delete(game_over_overlay);
        game_over_overlay = NULL;
        game_over_panel = NULL;
    }
    create_menu_ui();
}

/**
 * 显示游戏结束
 */
void show_game_over(void)
{
    if (game.game_over) return;
    
    game.game_over = 1;
    printf("=== GAME OVER ===\n");
    printf("Score: %d\n", game.kill_count);
    
    if (bullet_timer) { lv_timer_del(bullet_timer); bullet_timer = NULL; }
    if (enemy_timer) { lv_timer_del(enemy_timer); enemy_timer = NULL; }
    if (enemy_bullet_timer) { lv_timer_del(enemy_bullet_timer); enemy_bullet_timer = NULL; }
    if (enemy_move_timer) { lv_timer_del(enemy_move_timer); enemy_move_timer = NULL; }
    if (skill_timer) { lv_timer_del(skill_timer); skill_timer = NULL; }
    
    if (game.bullet_status_label) {
        lv_label_set_text(game.bullet_status_label, "GAME OVER");
    }
    
    lv_obj_t *scr = lv_screen_active();
    
    game_over_overlay = lv_obj_create(scr);
    lv_obj_set_size(game_over_overlay, 1024, 600);
    lv_obj_set_pos(game_over_overlay, 0, 0);
    lv_obj_set_style_bg_color(game_over_overlay, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(game_over_overlay, LV_OPA_60, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(game_over_overlay, 0, LV_STATE_DEFAULT);
    lv_obj_move_foreground(game_over_overlay);
    
    game_over_panel = lv_obj_create(game_over_overlay);
    lv_obj_set_size(game_over_panel, 400, 300);
    lv_obj_center(game_over_panel);
    lv_obj_set_style_bg_color(game_over_panel, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(game_over_panel, 3, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(game_over_panel, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(game_over_panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(game_over_panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(game_over_panel, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_move_foreground(game_over_panel);
    
    lv_obj_t *title = lv_label_create(game_over_panel);
    lv_label_set_text(title, "GAME OVER");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);
    
    lv_obj_t *score_label = lv_label_create(game_over_panel);
    lv_label_set_text_fmt(score_label, "Score: %d", game.kill_count);
    lv_obj_set_style_text_font(score_label, &lv_font_montserrat_24, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(score_label, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(score_label, LV_ALIGN_CENTER, 0, -20);
    
    lv_obj_t *back_btn = lv_btn_create(game_over_panel);
    lv_obj_set_size(back_btn, 160, 50);
    lv_obj_align(back_btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_set_style_radius(back_btn, 10, LV_STATE_DEFAULT);
    
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "MENU");
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(back_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(back_label);
    lv_obj_add_event_cb(back_btn, menu_back_cb, LV_EVENT_CLICKED, NULL);
}

/**
 * 显示胜利画面
 */
void show_win(void)
{
    if (game.game_over) return;
    
    game.game_over = 1;
    printf("=== YOU WIN ===\n");
    printf("Score: %d\n", game.kill_count);
    
    update_high_score(game.kill_count);
    
    if (bullet_timer) { lv_timer_del(bullet_timer); bullet_timer = NULL; }
    if (enemy_timer) { lv_timer_del(enemy_timer); enemy_timer = NULL; }
    if (enemy_bullet_timer) { lv_timer_del(enemy_bullet_timer); enemy_bullet_timer = NULL; }
    if (enemy_move_timer) { lv_timer_del(enemy_move_timer); enemy_move_timer = NULL; }
    if (skill_timer) { lv_timer_del(skill_timer); skill_timer = NULL; }
    
    if (game.bullet_status_label) {
        lv_label_set_text(game.bullet_status_label, "YOU WIN");
    }
    
    if (game.win_gif) {
        lv_obj_remove_flag(game.win_gif, LV_OBJ_FLAG_HIDDEN);
        lv_gif_set_src(game.win_gif, "A:1.gif");
        lv_obj_move_foreground(game.win_gif);
        printf("Win GIF displayed\n");
    }
    
    lv_obj_t *scr = lv_screen_active();
    lv_obj_t *win_text = lv_label_create(scr);
    lv_label_set_text(win_text, "YOU WIN");
    lv_obj_set_style_text_font(win_text, &lv_font_montserrat_40, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(win_text, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_align(win_text, LV_ALIGN_CENTER, 0, -200);
    lv_obj_move_foreground(win_text);
    
    lv_obj_t *back_btn = lv_btn_create(scr);
    lv_obj_set_size(back_btn, 160, 50);
    lv_obj_align(back_btn, LV_ALIGN_CENTER, 0, 200);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x27AE60), LV_STATE_PRESSED);
    lv_obj_set_style_radius(back_btn, 10, LV_STATE_DEFAULT);
    lv_obj_move_foreground(back_btn);
    
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "MENU");
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(back_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(back_label);
    lv_obj_add_event_cb(back_btn, menu_back_cb, LV_EVENT_CLICKED, NULL);
}

/**
 * 重置游戏
 */
void reset_game(void)
{
    if (bullet_timer) { lv_timer_del(bullet_timer); bullet_timer = NULL; }
    if (enemy_timer) { lv_timer_del(enemy_timer); enemy_timer = NULL; }
    if (enemy_bullet_timer) { lv_timer_del(enemy_bullet_timer); enemy_bullet_timer = NULL; }
    if (enemy_move_timer) { lv_timer_del(enemy_move_timer); enemy_move_timer = NULL; }
    if (skill_timer) { lv_timer_del(skill_timer); skill_timer = NULL; }
    
    game.bullet_active = 0;
    game.game_over = 0;
    game.paused = 0;
    game.last_direction = -1;
    game.hp = game.max_hp;
    game.kill_count = 0;
    enemy_count = 0;
    game.skill_cooldown = 0;
    game.enemy_bullet_count = 0;
    game.enemy_stay_timer = 0;
    
    key_up_pressed = 0;
    key_down_pressed = 0;
    key_left_pressed = 0;
    key_right_pressed = 0;
    
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemies[i].active = 0;
        enemies[i].stay_timer = 0;
        enemies[i].bullet_cooldown = 0;
    }
    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        enemy_bullets[i].active = 0;
        enemy_bullets[i].is_skill = 0;
    }
    
    for (int y = 0; y < GRID_SIZE; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            clear_grid_cell(x, y);
        }
    }
    
    game.player_x = 4;
    game.player_y = 4;
    refresh_player_cell();
    
    if (game.game_over_img) {
        lv_obj_add_flag(game.game_over_img, LV_OBJ_FLAG_HIDDEN);
    }
    if (game.win_gif) {
        lv_obj_add_flag(game.win_gif, LV_OBJ_FLAG_HIDDEN);
    }
    if (pause_overlay) {
        lv_obj_add_flag(pause_overlay, LV_OBJ_FLAG_HIDDEN);
    }
    if (pause_label) {
        lv_label_set_text(pause_label, "");
    }
    
    if (game.player_label) {
        lv_label_set_text_fmt(game.player_label, "Pos: (4, 4)");
    }
    if (game.hp_label) {
        lv_label_set_text_fmt(game.hp_label, "HP: %d/%d", game.hp, game.max_hp);
        lv_obj_set_style_text_color(game.hp_label, COLOR_HP_GOOD, LV_STATE_DEFAULT);
    }
    if (game.kill_label) {
        lv_label_set_text_fmt(game.kill_label, "Kills: %d/%d", game.kill_count, game.win_count);
    }
    if (game.bullet_status_label) {
        lv_label_set_text(game.bullet_status_label, "Bullet: Ready");
    }
    if (game.direction_label) {
        lv_label_set_text(game.direction_label, "Last Dir: NONE");
    }
    if (game.enemy_status_label) {
        lv_label_set_text(game.enemy_status_label, "Enemies: 0/4");
    }
    if (skill_label) {
        lv_label_set_text(skill_label, "Skill: Ready");
        lv_obj_set_style_text_color(skill_label, lv_color_hex(0xF1C40F), LV_STATE_DEFAULT);
    }
    
    if (game_over_overlay) {
        lv_obj_delete(game_over_overlay);
        game_over_overlay = NULL;
        game_over_panel = NULL;
    }
    
    printf("Game reset. Player at (%d,%d)\n", game.player_x, game.player_y);
    
    enemy_timer = lv_timer_create(enemy_timer_cb, game.enemy_spawn_interval * 1000, NULL);
    enemy_bullet_timer = lv_timer_create(enemy_bullet_timer_cb, 900, NULL);
    enemy_move_timer = lv_timer_create(enemy_move_timer_cb, 500, NULL);
    skill_timer = lv_timer_create(skill_timer_cb, 1000, NULL);
}