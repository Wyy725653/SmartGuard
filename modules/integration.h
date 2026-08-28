#ifndef __INTEGRATION_H__
#define __INTEGRATION_H__

#include "lvgl/lvgl.h"
#include <stdbool.h>

/* ============================================================
 *  模块整合层
 *  将智能安保系统(摄像头+物体检测+人体红外+抓拍相册)
 *  整合到智能家居主程序中。
 *
 *  主页(main.c) 通过 integration_enter_security() 进入安保;
 *  安保模块通过 integration_return_to_home() 返回主页。
 * ============================================================ */

/* ---- 主页屏幕引用 (在 main.c 中定义) ---- */
extern lv_obj_t *integration_home_screen;

/* ---- 智能安保系统 ---- */

/**
 * @brief 进入智能安保系统
 *        启动摄像头线程, 创建安保界面(实时画面/抓拍/物体检测/相册/人体红外)
 */
void integration_enter_security(void);

/**
 * @brief 安保系统是否已初始化(摄像头线程等)
 */
bool integration_security_is_active(void);

/* ---- 通用返回 ---- */

/**
 * @brief 从任意子模块返回智能家居主页
 *        自动停止安保系统的摄像头/检测/PIR线程, 加载主页屏幕
 */
void integration_return_to_home(void);

/* ---- PIR 人体红外状态查询 (供安保UI显示) ---- */

/**
 * @brief PIR 是否检测到人体
 */
bool integration_pir_detected(void);

/**
 * @brief 获取 PIR 累计检测次数
 */
int integration_pir_count(void);

#endif /* __INTEGRATION_H__ */
