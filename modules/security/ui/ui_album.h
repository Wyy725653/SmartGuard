#ifndef UI_ALBUM_H
#define UI_ALBUM_H

#include "lvgl/lvgl.h"

/* 相册最大张数 */
#define ALBUM_MAX     128

/**
 * @brief 创建相册面板(标题 + 滚动列表 + 刷新/查看按钮)
 * @param parent 父容器(右侧控制面板)
 * @return 相册面板容器
 */
lv_obj_t *ui_album_create(lv_obj_t *parent);

/**
 * @brief 刷新相册列表(扫描相册目录, 重新构建列表项)
 */
void ui_album_refresh(void);

/**
 * @brief 全屏查看照片(加载BMP -> 显示大图 + 识别按钮 + 返回按钮)
 * @param filepath 照片完整路径
 */
void ui_album_view(const char *filepath);

#endif /* UI_ALBUM_H */
