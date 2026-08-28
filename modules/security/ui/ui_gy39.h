#ifndef __UI_GY39_H__
#define __UI_GY39_H__

#include "lvgl/lvgl.h"
#include "config.h"

#if ENABLE_GY39_SENSOR

typedef struct
{
    lv_obj_t *gy39_box;       // 容器
    lv_obj_t *label_lux;     // 光照数据 label
    lv_obj_t *label_env;     // 环境数据 label (温度/气压/湿度/海拔)
    lv_timer_t *timer;       // 刷新定时器
} ui_gy39_ctx_t;

/**
 * @brief 创建 GY39 传感器UI控件，只创建GUI，不初始化硬件，硬件由外部提前初始化完成
 * @param parent 父控件
 * @param align 对齐方式
 * @param x_ofs x偏移
 * @param y_ofs y偏移
 * @param width 容器宽
 * @param height 容器高
 * @return ctx 返回上下文，失败返回NULL
 */
ui_gy39_ctx_t* ui_gy39_create(lv_obj_t* parent,
                               lv_align_t align,
                               int32_t x_ofs, int32_t y_ofs,
                               int32_t width, int32_t height
                            );

/**
 * @brief 销毁 GY39 UI控件，删除定时器、GUI对象；不操作硬件
 * @param ctx ui_gy39_create返回的上下文
 */
void ui_gy39_delete(ui_gy39_ctx_t* ctx);

#else

/* GY39 未启用时的空类型定义 */
typedef void* ui_gy39_ctx_t;

static inline ui_gy39_ctx_t* ui_gy39_create(lv_obj_t* parent, lv_align_t align,
                                            int32_t x_ofs, int32_t y_ofs,
                                            int32_t width, int32_t height)
{
    (void)parent; (void)align; (void)x_ofs; (void)y_ofs;
    (void)width; (void)height;
    return NULL;
}

static inline void ui_gy39_delete(ui_gy39_ctx_t* ctx)
{
    (void)ctx;
}

#endif

#endif