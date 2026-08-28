#ifndef __CAMERA_LVGL_H__
#define __CAMERA_LVGL_H__

#include "lvgl/lvgl.h"
#include "v4l2_camera.h"

/**
 * @brief 创建摄像头预览控件
 * @param parent 父容器
 * @param disp_w 界面显示宽度
 * @param disp_h 界面显示高度
 * @param align 整体对齐方式（居中填 LV_ALIGN_CENTER）
 * @param x_ofs x偏移
 * @param y_ofs y偏移
 * @return lv_image控件
 */
lv_obj_t* camera_lvgl_create(lv_obj_t *parent, int32_t disp_w, int32_t disp_h,
                             lv_align_t align, int32_t x_ofs, int32_t y_ofs);

/**
 * @brief 刷新摄像头画面到 lv_image (在 lv_timer 回调中调用)
 *        内部检查新帧标志, 有新帧时拷贝数据并触发重绘
 * @param img  camera_lvgl_create 返回的 lv_image 控件
 */
void camera_lvgl_update(lv_obj_t *img);

/**
 * @brief 释放适配层内部缓冲 (camera_deinit 前调用)
 */
void camera_lvgl_deinit(void);

/* 物体检测开关(0=关, 1=开), 由UI/启动参数控制 */
extern int g_detect_enabled;

/* 设置"识别结果"状态标签(供UI显示), 传NULL取消 */
void camera_lvgl_set_status_label(lv_obj_t *lbl);

/* 开关物体检测(同时更新状态标签文字) */
void camera_lvgl_set_detect(int on);

/* 获取当前显示帧(可能已画检测框), 用于快照 */
const uint16_t *camera_lvgl_get_display_frame(void);

/**
 * @brief 启动物体检测后台线程
 *        rknn 推理较慢(100~300ms), 放后台线程跑, 避免阻塞 UI 主循环导致卡顿
 * @return 0 成功, -1 失败
 */
int  camera_lvgl_detect_thread_start(void);

/**
 * @brief 停止并回收检测后台线程 (detect_deinit 前调用)
 */
void camera_lvgl_detect_thread_stop(void);

#endif
