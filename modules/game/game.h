#ifndef GAME_H
#define GAME_H

#include "lvgl/lvgl.h"

#define MAX_ENEMIES 4
#define MAX_ENEMY_BULLETS 30
#define GRID_SIZE 10

typedef struct {
    int x;
    int y;
    int active;
    int bullet_cooldown;
    int hp;
    int stay_timer;
} Enemy;

typedef struct {
    int x;
    int y;
    int dx;
    int dy;
    int active;
    int is_skill;
} EnemyBullet;

typedef struct {
    int player_x;
    int player_y;
    int grid_size;
    int cell_size;
    int offset_x;
    int offset_y;
    int last_direction;
    lv_obj_t *grid_cells[GRID_SIZE][GRID_SIZE];
    lv_obj_t *player_label;
    lv_obj_t *bullet_status_label;
    lv_obj_t *direction_label;
    lv_obj_t *enemy_status_label;
    lv_obj_t *game_over_img;
    lv_obj_t *reset_btn;
    lv_obj_t *hp_label;
    lv_obj_t *kill_label;
    lv_obj_t *win_gif;
    
    int bullet_active;
    int bullet_x;
    int bullet_y;
    int bullet_direction;
    
    int game_over;
    int paused;
    int hp;
    int max_hp;
    int kill_count;
    int win_count;
    
    int enemy_shoot_interval;
    int enemy_spawn_interval;
    
    int skill_cooldown;
    int skill_max_cooldown;
    
    int enemy_bullet_count;
    int enemy_stay_timer;
} GameState;

extern GameState game;

void create_game_ui_on_screen(lv_obj_t *scr, int win_count, int shoot_interval, int spawn_interval);
void update_player_position(int dx, int dy);
void fire_bullet(void);
void reset_game(void);
void show_game_over(void);
void show_win(void);

#endif