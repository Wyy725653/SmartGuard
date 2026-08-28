#ifndef GAME2048_H
#define GAME2048_H

#include "lvgl/lvgl.h"

#define GRID_SIZE_2048 4
#define MAX_TILES 16

typedef struct {
    int grid[GRID_SIZE_2048][GRID_SIZE_2048];
    int score;
    int high_score;
    int move_count;
    int game_over;
    int win;
    int paused;
    
    lv_obj_t *grid_cells[GRID_SIZE_2048][GRID_SIZE_2048];
    lv_obj_t *score_label;
    lv_obj_t *high_score_label;
    lv_obj_t *move_label;
    lv_obj_t *game_over_overlay;
} Game2048State;

void create_game2048_ui(void);
Game2048State* get_game2048_state(void);
void game2048_reset(Game2048State *state);

#endif