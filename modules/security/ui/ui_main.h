#ifndef __UI_MAIN_H__
#define __UI_MAIN_H__

#include "lvgl/lvgl.h"

/**
 * @brief 创建主界面
 * @return lv_obj_t* 主屏幕容器对象
 */
lv_obj_t* ui_main_create(void);

/**
 * @brief 加载主界面
 */
void ui_main_load(void);

/**
 * @brief 清理主界面资源(删除定时器、摄像头控件等), 返回主页前必须调用
 */
void ui_main_cleanup(void);

#endif