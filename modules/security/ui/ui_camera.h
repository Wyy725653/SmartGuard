#ifndef __UI_CAMERA_H__
#define __UI_CAMERA_H__

#include "lvgl/lvgl.h"

typedef struct
{
    lv_obj_t *cam_box;
    lv_obj_t *cam_img;
    lv_timer_t *timer;
} ui_camera_ctx_t;

/**
 * @brief 创建摄像头UI控件，只创建GUI，不初始化硬件，硬件由外部提前初始化完成
 * @param parent 父控件
 * @param align 对齐方式
 * @param x_ofs x偏移
 * @param y_ofs y偏移
 * @param width 容器宽
 * @param height 容器高
 * @return ctx 返回上下文，失败返回NULL
 */
ui_camera_ctx_t* ui_camera_create(lv_obj_t* parent,
                                   lv_align_t align,
                                   int32_t x_ofs, int32_t y_ofs,
                                   int32_t width,int32_t height
                                );

/**
 * @brief 销毁摄像头UI控件，删除定时器、GUI对象；不操作摄像头硬件
 * @param ctx ui_camera_create返回的上下文
 */
void ui_camera_delete(ui_camera_ctx_t* ctx);

#endif