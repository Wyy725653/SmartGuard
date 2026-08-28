#include "game2048.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ========== 颜色定义 ==========
#define COLOR_BG        lv_color_hex(0xFAF8EF)
#define COLOR_BOARD     lv_color_hex(0xBBADA0)
#define COLOR_EMPTY     lv_color_hex(0xCDC1B4)

#define COLOR_2         lv_color_hex(0xEEE4DA)
#define COLOR_4         lv_color_hex(0xEDE0C8)
#define COLOR_8         lv_color_hex(0xF2B179)
#define COLOR_16        lv_color_hex(0xF59563)
#define COLOR_32        lv_color_hex(0xF67C5F)
#define COLOR_64        lv_color_hex(0xF65E3B)
#define COLOR_128       lv_color_hex(0xEDCF72)
#define COLOR_256       lv_color_hex(0xEDCC61)
#define COLOR_512       lv_color_hex(0xEDC850)
#define COLOR_1024      lv_color_hex(0xEDC53F)
#define COLOR_2048      lv_color_hex(0xEDC22E)
#define COLOR_SUPER     lv_color_hex(0x3C3A32)

#define COLOR_TEXT_DARK  lv_color_hex(0x776E65)
#define COLOR_TEXT_LIGHT lv_color_hex(0xF9F6F2)

// ========== 全局游戏状态 ==========
static Game2048State g_game;

// ========== 前向声明 ==========
static void show_game_over_2048(Game2048State *state);
static void update_all_cells(Game2048State *state);
static void update_info(Game2048State *state);
static void add_random_tile(Game2048State *state);
static void back_to_menu_2048_cb(lv_event_t *e);

// ========== 获取格子颜色 ==========
static lv_color_t get_tile_color(int value)
{
    switch(value) {
        case 0:     return COLOR_EMPTY;
        case 2:     return COLOR_2;
        case 4:     return COLOR_4;
        case 8:     return COLOR_8;
        case 16:    return COLOR_16;
        case 32:    return COLOR_32;
        case 64:    return COLOR_64;
        case 128:   return COLOR_128;
        case 256:   return COLOR_256;
        case 512:   return COLOR_512;
        case 1024:  return COLOR_1024;
        case 2048:  return COLOR_2048;
        default:    return COLOR_SUPER;
    }
}

static int get_text_color_index(int value)
{
    return (value <= 4) ? 0 : 1;
}

// ========== 更新单个格子 ==========
static void update_cell(Game2048State *state, int row, int col)
{
    int value = state->grid[row][col];
    lv_obj_t *cell = state->grid_cells[row][col];
    if (!cell) return;
    
    while (lv_obj_get_child_cnt(cell) > 0) {
        lv_obj_delete(lv_obj_get_child(cell, 0));
    }
    
    lv_obj_set_style_bg_color(cell, get_tile_color(value), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(cell, 6, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(cell, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(cell, 0, LV_STATE_DEFAULT);
    
    if (value > 0) {
        char text[16];
        sprintf(text, "%d", value);
        
        lv_obj_t *label = lv_label_create(cell);
        lv_label_set_text(label, text);
        lv_obj_center(label);
        
        if (value < 100) {
            lv_obj_set_style_text_font(label, &lv_font_montserrat_28, LV_STATE_DEFAULT);
        } else if (value < 1000) {
            lv_obj_set_style_text_font(label, &lv_font_montserrat_24, LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(label, &lv_font_montserrat_20, LV_STATE_DEFAULT);
        }
        
        if (get_text_color_index(value) == 0) {
            lv_obj_set_style_text_color(label, COLOR_TEXT_DARK, LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_color(label, COLOR_TEXT_LIGHT, LV_STATE_DEFAULT);
        }
    }
}

// ========== 更新所有格子 ==========
static void update_all_cells(Game2048State *state)
{
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            update_cell(state, row, col);
        }
    }
}

// ========== 更新信息面板 ==========
static void update_info(Game2048State *state)
{
    /* 高分实时更新(超过历史最高才写) */
    if (state->score > state->high_score) {
        state->high_score = state->score;
    }

    if (state->score_label) {
        char text[32];
        sprintf(text, "%d", state->score);
        lv_label_set_text(state->score_label, text);
    }

    if (state->high_score_label) {
        char text[32];
        sprintf(text, "%d", state->high_score);
        lv_label_set_text(state->high_score_label, text);
    }

    if (state->move_label) {
        char text[32];
        sprintf(text, "%d", state->move_count);
        lv_label_set_text(state->move_label, text);
    }
}

// ========== 添加随机方块 ==========
static void add_random_tile(Game2048State *state)
{
    int empty[MAX_TILES][2];
    int count = 0;
    
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            if (state->grid[row][col] == 0) {
                empty[count][0] = row;
                empty[count][1] = col;
                count++;
            }
        }
    }
    
    if (count == 0) return;
    
    int idx = rand() % count;
    int row = empty[idx][0];
    int col = empty[idx][1];
    state->grid[row][col] = (rand() % 10 < 9) ? 2 : 4;
}

// ========== 检查能否移动 ==========
static int can_move(Game2048State *state)
{
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            if (state->grid[row][col] == 0) return 1;
            if (col < GRID_SIZE_2048 - 1 && state->grid[row][col] == state->grid[row][col + 1]) return 1;
            if (row < GRID_SIZE_2048 - 1 && state->grid[row][col] == state->grid[row + 1][col]) return 1;
        }
    }
    return 0;
}

// ========== 移动核心逻辑 ==========
static int move_row_left(int row[GRID_SIZE_2048])
{
    int write = 0;
    int changed = 0;
    int merged[GRID_SIZE_2048] = {0};
    
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        if (row[i] == 0) continue;
        
        if (write > 0 && row[write - 1] == row[i] && !merged[write - 1]) {
            row[write - 1] *= 2;
            g_game.score += row[write - 1];
            merged[write - 1] = 1;
            row[i] = 0;
            changed = 1;
        } else {
            if (i != write) {
                row[write] = row[i];
                row[i] = 0;
                changed = 1;
            }
            write++;
        }
    }
    return changed;
}

static int move_row_right(int row[GRID_SIZE_2048])
{
    int write = GRID_SIZE_2048 - 1;
    int changed = 0;
    int merged[GRID_SIZE_2048] = {0};
    
    for (int i = GRID_SIZE_2048 - 1; i >= 0; i--) {
        if (row[i] == 0) continue;
        
        if (write < GRID_SIZE_2048 - 1 && row[write + 1] == row[i] && !merged[write + 1]) {
            row[write + 1] *= 2;
            g_game.score += row[write + 1];
            merged[write + 1] = 1;
            row[i] = 0;
            changed = 1;
        } else {
            if (i != write) {
                row[write] = row[i];
                row[i] = 0;
                changed = 1;
            }
            write--;
        }
    }
    return changed;
}

static void transpose(int grid[GRID_SIZE_2048][GRID_SIZE_2048])
{
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        for (int j = i + 1; j < GRID_SIZE_2048; j++) {
            int temp = grid[i][j];
            grid[i][j] = grid[j][i];
            grid[j][i] = temp;
        }
    }
}

// ========== 移动函数 ==========
static void move_left(Game2048State *state)
{
    if (state->game_over || state->paused) return;
    
    int changed = 0;
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        if (move_row_left(state->grid[i])) changed = 1;
    }
    
    if (changed) {
        state->move_count++;
        add_random_tile(state);
        update_all_cells(state);
        update_info(state);
        
        for (int row = 0; row < GRID_SIZE_2048; row++) {
            for (int col = 0; col < GRID_SIZE_2048; col++) {
                if (state->grid[row][col] == 2048) {
                    state->win = 1;
                    state->game_over = 1;
                    printf("You Win! Score: %d\n", state->score);
                    show_game_over_2048(state);
                    return;
                }
            }
        }
        
        if (!can_move(state)) {
            state->game_over = 1;
            printf("Game Over! Score: %d\n", state->score);
            show_game_over_2048(state);
        }
    }
}

static void move_right(Game2048State *state)
{
    if (state->game_over || state->paused) return;
    
    int changed = 0;
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        if (move_row_right(state->grid[i])) changed = 1;
    }
    
    if (changed) {
        state->move_count++;
        add_random_tile(state);
        update_all_cells(state);
        update_info(state);
        
        for (int row = 0; row < GRID_SIZE_2048; row++) {
            for (int col = 0; col < GRID_SIZE_2048; col++) {
                if (state->grid[row][col] == 2048) {
                    state->win = 1;
                    state->game_over = 1;
                    printf("You Win! Score: %d\n", state->score);
                    show_game_over_2048(state);
                    return;
                }
            }
        }
        
        if (!can_move(state)) {
            state->game_over = 1;
            printf("Game Over! Score: %d\n", state->score);
            show_game_over_2048(state);
        }
    }
}

static void move_up(Game2048State *state)
{
    if (state->game_over || state->paused) return;
    
    transpose(state->grid);
    int changed = 0;
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        if (move_row_left(state->grid[i])) changed = 1;
    }
    transpose(state->grid);
    
    if (changed) {
        state->move_count++;
        add_random_tile(state);
        update_all_cells(state);
        update_info(state);
        
        for (int row = 0; row < GRID_SIZE_2048; row++) {
            for (int col = 0; col < GRID_SIZE_2048; col++) {
                if (state->grid[row][col] == 2048) {
                    state->win = 1;
                    state->game_over = 1;
                    printf("You Win! Score: %d\n", state->score);
                    show_game_over_2048(state);
                    return;
                }
            }
        }
        
        if (!can_move(state)) {
            state->game_over = 1;
            printf("Game Over! Score: %d\n", state->score);
            show_game_over_2048(state);
        }
    }
}

static void move_down(Game2048State *state)
{
    if (state->game_over || state->paused) return;
    
    transpose(state->grid);
    int changed = 0;
    for (int i = 0; i < GRID_SIZE_2048; i++) {
        if (move_row_right(state->grid[i])) changed = 1;
    }
    transpose(state->grid);
    
    if (changed) {
        state->move_count++;
        add_random_tile(state);
        update_all_cells(state);
        update_info(state);
        
        for (int row = 0; row < GRID_SIZE_2048; row++) {
            for (int col = 0; col < GRID_SIZE_2048; col++) {
                if (state->grid[row][col] == 2048) {
                    state->win = 1;
                    state->game_over = 1;
                    printf("You Win! Score: %d\n", state->score);
                    show_game_over_2048(state);
                    return;
                }
            }
        }
        
        if (!can_move(state)) {
            state->game_over = 1;
            printf("Game Over! Score: %d\n", state->score);
            show_game_over_2048(state);
        }
    }
}

// ========== 键盘事件回调 ==========
static void keyboard_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_event_get_indev(e);
    uint32_t key = lv_indev_get_key(indev);
    
    if (code == LV_EVENT_KEY) {
        switch (key) {
            case LV_KEY_LEFT:  move_left(&g_game); break;
            case LV_KEY_RIGHT: move_right(&g_game); break;
            case LV_KEY_UP:    move_up(&g_game); break;
            case LV_KEY_DOWN:  move_down(&g_game); break;
            default: break;
        }
    }
}

// ========== 触摸滑动检测 ==========
static lv_obj_t *touch_layer = NULL;

static void touch_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    static lv_point_t start_point = {0, 0};
    static int pressed = 0;
    static int moved = 0;
    
    if (code == LV_EVENT_PRESSED) {
        lv_indev_t *indev = lv_event_get_indev(e);
        if (indev) {
            lv_indev_get_point(indev, &start_point);
            pressed = 1;
            moved = 0;
        }
    }
    
    if (code == LV_EVENT_PRESSING) {
        if (!pressed || moved) return;
        
        lv_indev_t *indev = lv_event_get_indev(e);
        if (!indev) return;
        
        lv_point_t point;
        lv_indev_get_point(indev, &point);
        
        int dx = point.x - start_point.x;
        int dy = point.y - start_point.y;
        int threshold = 30;
        
        if (abs(dx) > threshold || abs(dy) > threshold) {
            if (abs(dx) > abs(dy)) {
                if (dx > 0) move_right(&g_game);
                else move_left(&g_game);
            } else {
                if (dy > 0) move_down(&g_game);
                else move_up(&g_game);
            }
            moved = 1;
        }
    }
    
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        pressed = 0;
        moved = 0;
    }
}

// ========== 重置游戏回调 ==========
static void reset_cb(lv_event_t *e)
{
    (void)e;
    game2048_reset(&g_game);
}

// ========== 菜单按钮回调 ==========
static void menu_cb(lv_event_t *e)
{
    (void)e;
    printf("Returning to menu...\n");
    extern void create_main_menu(void);
    if (g_game.game_over_overlay) {
        lv_obj_delete(g_game.game_over_overlay);
        g_game.game_over_overlay = NULL;
    }
    create_main_menu();
}

// ========== 返回主菜单回调 ==========
static void back_to_menu_2048_cb(lv_event_t *e)
{
    (void)e;
    printf("Back to menu...\n");
    extern void create_main_menu(void);
    if (g_game.game_over_overlay) {
        lv_obj_delete(g_game.game_over_overlay);
        g_game.game_over_overlay = NULL;
    }
    create_main_menu();
}

// ========== 显示游戏结束 ==========
static void show_game_over_2048(Game2048State *state)
{
    if (state->game_over_overlay) return;
    
    lv_obj_t *parent = lv_screen_active();
    
    state->game_over_overlay = lv_obj_create(parent);
    lv_obj_set_size(state->game_over_overlay, 1024, 600);
    lv_obj_set_pos(state->game_over_overlay, 0, 0);
    lv_obj_set_style_bg_color(state->game_over_overlay, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(state->game_over_overlay, LV_OPA_60, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(state->game_over_overlay, 0, LV_STATE_DEFAULT);
    lv_obj_move_foreground(state->game_over_overlay);
    
    lv_obj_t *panel = lv_obj_create(state->game_over_overlay);
    lv_obj_set_size(panel, 380, 260);
    lv_obj_center(panel);
    lv_obj_set_style_radius(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 3, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 20, LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(panel, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    
    if (state->win) {
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x1a3a2a), LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panel, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
        lv_obj_t *title = lv_label_create(panel);
        lv_label_set_text(title, "YOU WIN!");
        lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(title, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 25);
    } else {
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x3a1a1a), LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panel, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
        lv_obj_t *title = lv_label_create(panel);
        lv_label_set_text(title, "GAME OVER");
        lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(title, lv_color_hex(0xE74C3C), LV_STATE_DEFAULT);
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 25);
    }
    
    char score_text[64];
    sprintf(score_text, "Score: %d", state->score);
    lv_obj_t *score_lbl = lv_label_create(panel);
    lv_label_set_text(score_lbl, score_text);
    lv_obj_set_style_text_font(score_lbl, &lv_font_montserrat_22, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(score_lbl, lv_color_hex(0xECF0F1), LV_STATE_DEFAULT);
    lv_obj_align(score_lbl, LV_ALIGN_CENTER, 0, -10);
    
    char move_text[64];
    sprintf(move_text, "Moves: %d", state->move_count);
    lv_obj_t *move_lbl = lv_label_create(panel);
    lv_label_set_text(move_lbl, move_text);
    lv_obj_set_style_text_font(move_lbl, &lv_font_montserrat_18, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(move_lbl, lv_color_hex(0xBDC3C7), LV_STATE_DEFAULT);
    lv_obj_align(move_lbl, LV_ALIGN_CENTER, 0, 25);
    
    lv_obj_t *btn_container = lv_obj_create(panel);
    lv_obj_set_size(btn_container, 280, 50);
    lv_obj_align(btn_container, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(btn_container, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_0, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn_container, 0, LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(btn_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(btn_container, 20, LV_STATE_DEFAULT);
    
    lv_obj_t *restart_btn = lv_btn_create(btn_container);
    lv_obj_set_size(restart_btn, 120, 40);
    lv_obj_set_style_bg_color(restart_btn, lv_color_hex(0x2ECC71), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(restart_btn, lv_color_hex(0x27AE60), LV_STATE_PRESSED);
    lv_obj_set_style_radius(restart_btn, 10, LV_STATE_DEFAULT);
    
    lv_obj_t *restart_lbl = lv_label_create(restart_btn);
    lv_label_set_text(restart_lbl, "Retry");
    lv_obj_set_style_text_color(restart_lbl, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(restart_lbl);
    lv_obj_add_event_cb(restart_btn, reset_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *menu_btn = lv_btn_create(btn_container);
    lv_obj_set_size(menu_btn, 120, 40);
    lv_obj_set_style_bg_color(menu_btn, lv_color_hex(0xE67E22), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(menu_btn, lv_color_hex(0xD35400), LV_STATE_PRESSED);
    lv_obj_set_style_radius(menu_btn, 10, LV_STATE_DEFAULT);
    
    lv_obj_t *menu_lbl = lv_label_create(menu_btn);
    lv_label_set_text(menu_lbl, "Menu");
    lv_obj_set_style_text_color(menu_lbl, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(menu_lbl);
    lv_obj_add_event_cb(menu_btn, menu_cb, LV_EVENT_CLICKED, NULL);
}

// ========== 重置游戏 ==========
void game2048_reset(Game2048State *state)
{
    state->score = 0;
    state->move_count = 0;
    state->game_over = 0;
    state->win = 0;
    state->paused = 0;
    
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            state->grid[row][col] = 0;
        }
    }
    
    add_random_tile(state);
    add_random_tile(state);
    
    if (state->game_over_overlay) {
        lv_obj_delete(state->game_over_overlay);
        state->game_over_overlay = NULL;
    }
    
    update_all_cells(state);
    update_info(state);
}

// ========== 初始化游戏 ==========
static void init_game(Game2048State *state)
{
    srand(time(NULL));
    
    state->score = 0;
    state->high_score = 0;
    state->move_count = 0;
    state->game_over = 0;
    state->win = 0;
    state->paused = 0;
    state->game_over_overlay = NULL;
    
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            state->grid[row][col] = 0;
            state->grid_cells[row][col] = NULL;
        }
    }
    
    state->score_label = NULL;
    state->high_score_label = NULL;
    state->move_label = NULL;
    
    add_random_tile(state);
    add_random_tile(state);
}

// ========== 创建游戏UI ==========
void create_game2048_ui(void)
{
    init_game(&g_game);
    
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_screen_load(scr);
    lv_obj_set_style_bg_color(scr, COLOR_BG, LV_STATE_DEFAULT);
    
    int screen_w = 1024;
    int screen_h = 600;
    
    // ===== 标题 =====
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "2048");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_48, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0x776E65), LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 30, 20);

    // ===== 返回按钮 =====
    lv_obj_t *back_btn = lv_btn_create(scr);
    lv_obj_set_size(back_btn, 80, 40);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 170, 25);
    lv_obj_set_style_radius(back_btn, 8, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x3498DB), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x2980B9), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(back_btn, 1, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(back_btn, lv_color_hex(0x2C3E50), LV_STATE_DEFAULT);

    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "BACK");
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_14, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(back_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_center(back_label);

    lv_obj_add_event_cb(back_btn, back_to_menu_2048_cb, LV_EVENT_CLICKED, NULL);
    
    // ===== 分数面板 =====
    // SCORE 面板
    lv_obj_t *score_panel = lv_obj_create(scr);
    lv_obj_set_size(score_panel, 100, 70);
    lv_obj_align(score_panel, LV_ALIGN_TOP_RIGHT, -160, 20);
    lv_obj_set_style_bg_color(score_panel, lv_color_hex(0xBBADA0), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(score_panel, 6, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(score_panel, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(score_panel, lv_color_hex(0x8B7D6B), LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(score_panel, 0, LV_STATE_DEFAULT);

    lv_obj_t *score_title = lv_label_create(score_panel);
    lv_label_set_text(score_title, "SCORE");
    lv_obj_align(score_title, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_set_style_text_color(score_title, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(score_title, &lv_font_montserrat_12, LV_STATE_DEFAULT);

    g_game.score_label = lv_label_create(score_panel);
    lv_label_set_text(g_game.score_label, "0");
    lv_obj_align(g_game.score_label, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_text_color(g_game.score_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(g_game.score_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);

    // BEST 面板
    lv_obj_t *best_panel = lv_obj_create(scr);
    lv_obj_set_size(best_panel, 100, 70);
    lv_obj_align(best_panel, LV_ALIGN_TOP_RIGHT, -40, 20);
    lv_obj_set_style_bg_color(best_panel, lv_color_hex(0xBBADA0), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(best_panel, 6, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(best_panel, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(best_panel, lv_color_hex(0x8B7D6B), LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(best_panel, 0, LV_STATE_DEFAULT);

    lv_obj_t *best_title = lv_label_create(best_panel);
    lv_label_set_text(best_title, "BEST");
    lv_obj_align(best_title, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_set_style_text_color(best_title, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(best_title, &lv_font_montserrat_12, LV_STATE_DEFAULT);

    g_game.high_score_label = lv_label_create(best_panel);
    lv_label_set_text(g_game.high_score_label, "0");
    lv_obj_align(g_game.high_score_label, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_text_color(g_game.high_score_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(g_game.high_score_label, &lv_font_montserrat_20, LV_STATE_DEFAULT);

    // MOVES 面板
    lv_obj_t *move_panel = lv_obj_create(scr);
    lv_obj_set_size(move_panel, 80, 45);
    lv_obj_align(move_panel, LV_ALIGN_TOP_RIGHT, -160, 100);
    lv_obj_set_style_bg_color(move_panel, lv_color_hex(0xCDC1B4), LV_STATE_DEFAULT);
    lv_obj_set_style_radius(move_panel, 6, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(move_panel, 2, LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(move_panel, lv_color_hex(0x8B7D6B), LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(move_panel, 0, LV_STATE_DEFAULT);

    lv_obj_t *move_title = lv_label_create(move_panel);
    lv_label_set_text(move_title, "MOVES");
    lv_obj_align(move_title, LV_ALIGN_TOP_MID, 0, 3);
    lv_obj_set_style_text_color(move_title, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(move_title, &lv_font_montserrat_12, LV_STATE_DEFAULT);

    g_game.move_label = lv_label_create(move_panel);
    lv_label_set_text(g_game.move_label, "0");
    lv_obj_align(g_game.move_label, LV_ALIGN_BOTTOM_MID, 0, -3);
    lv_obj_set_style_text_color(g_game.move_label, lv_color_hex(0xFFFFFF), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(g_game.move_label, &lv_font_montserrat_16, LV_STATE_DEFAULT);
    
    // ===== 棋盘 =====
    int board_size = 400;
    int board_x = (screen_w - board_size) / 2;
    int board_y = 150;
    
    lv_obj_t *board = lv_obj_create(scr);
    lv_obj_set_size(board, board_size, board_size);
    lv_obj_set_pos(board, board_x, board_y);
    lv_obj_set_style_bg_color(board, COLOR_BOARD, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(board, 12, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(board, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(board, 15, LV_STATE_DEFAULT);
    
    // ===== 触摸透明层 =====
    touch_layer = lv_obj_create(scr);
    lv_obj_set_size(touch_layer, 500, 500);
    lv_obj_set_pos(touch_layer, board_x - 50, board_y - 50);
    lv_obj_set_style_bg_color(touch_layer, lv_color_hex(0x000000), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touch_layer, LV_OPA_0, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touch_layer, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(touch_layer, 20, LV_STATE_DEFAULT);
    lv_obj_add_event_cb(touch_layer, touch_event_cb, LV_EVENT_ALL, NULL);
    
    // 键盘事件
    lv_obj_add_event_cb(scr, keyboard_event_cb, LV_EVENT_KEY, NULL);
    
    // ===== 格子 =====
    int cell_size = (board_size - 15 * 2 - (GRID_SIZE_2048 - 1) * 10) / GRID_SIZE_2048;
    int gap = 10;
    int start_x = 15;
    int start_y = 15;
    
    for (int row = 0; row < GRID_SIZE_2048; row++) {
        for (int col = 0; col < GRID_SIZE_2048; col++) {
            int x = start_x + col * (cell_size + gap);
            int y = start_y + row * (cell_size + gap);
            
            lv_obj_t *cell = lv_obj_create(board);
            lv_obj_set_size(cell, cell_size, cell_size);
            lv_obj_set_pos(cell, x, y);
            lv_obj_set_style_bg_color(cell, COLOR_EMPTY, LV_STATE_DEFAULT);
            lv_obj_set_style_radius(cell, 6, LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(cell, 0, LV_STATE_DEFAULT);
            lv_obj_set_style_pad_all(cell, 0, LV_STATE_DEFAULT);
            
            g_game.grid_cells[row][col] = cell;
        }
    }
    
    update_all_cells(&g_game);
    update_info(&g_game);
    
    printf("=== 2048 Game UI Created ===\n");
    printf("Board: %dx%d, Cell: %dpx\n", GRID_SIZE_2048, GRID_SIZE_2048, cell_size);
    printf("Swipe or use arrow keys to move!\n");
    printf("============================\n");
}

// ========== 获取游戏状态 ==========
Game2048State* get_game2048_state(void)
{
    return &g_game;
}