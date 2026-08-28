#ifndef NU_H
#define NU_H

#include "lvgl/lvgl.h"

// 难度等级
typedef enum {
    DIFFICULTY_EASY = 15,
    DIFFICULTY_NORMAL = 20,
    DIFFICULTY_HARD = 25
} Difficulty;

// 菜单状态
typedef struct {
    int high_score;
    Difficulty current_difficulty;
    int enemy_shoot_interval;
    int enemy_spawn_interval;
} MenuState;

// 函数声明
void create_menu_ui(void);
void start_game(void);
void update_high_score(int score);
void set_difficulty(Difficulty diff);
void show_game_over_menu(void);
void show_win_menu(void);

#endif /* MENU_H */