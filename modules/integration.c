#include "integration.h"
#include "ui_main.h"
#include "ui_widget.h"
#include "thread.h"
#include "camera_lvgl.h"
#include "pir_sensor.h"
#include "security/detect/detect.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* 尝试多个模型路径, 返回成功的路径索引, 失败返回-1 */
static int try_init_model(void)
{
    const char *paths[] = {
        "model/yolov8.rknn",
        "./model/yolov8.rknn",
        "/root/wyy/anbao/model/yolov8.rknn",
        "/home/china/wyy/anbao/model/yolov8.rknn",
        "yolov8.rknn",
        "./yolov8.rknn",
    };
    int n = sizeof(paths) / sizeof(paths[0]);
    for (int i = 0; i < n; i++) {
        printf("[INTEGRATION] 尝试加载模型: %s\n", paths[i]);
        if (access(paths[i], R_OK) == 0) {
            if (detect_init(paths[i]) == 0) {
                printf("[INTEGRATION] 模型加载成功: %s\n", paths[i]);
                return i;
            }
        } else {
            printf("[INTEGRATION] 模型文件不存在: %s\n", paths[i]);
        }
    }
    printf("[INTEGRATION] ERROR: 所有模型路径均失败! 请将 yolov8.rknn 放到程序运行目录的 model/ 下\n");
    return -1;
}

/* ============================================================
 *  模块整合层实现
 * ============================================================ */

/* 主页屏幕指针, 由 main.c 在创建 home_screen 后设置 */
lv_obj_t *integration_home_screen = NULL;

/* 安保系统活动状态 */
static bool g_security_active = false;

/* ============================================================
 *  智能安保系统
 * ============================================================ */

void integration_enter_security(void)
{
    printf("[INTEGRATION] 进入智能安保系统\n");

    /* 1. 初始化全局UI控件样式 */
    ui_widget_style_init();

    /* 2. 初始化 PIR 人体红外传感器 (导出GPIO, 不自动启动检测线程)
     *    检测线程由UI的"人体检测"开关按钮控制启停 */
    if (pir_init() != 0) {
        printf("[INTEGRATION] WARNING: PIR 初始化失败 (需要 root 权限访问 GPIO)\n");
    }

    /* 3. 初始化 YOLOv8 物体检测模型 (尝试多个路径) */
    try_init_model();

    /* 3.5 启动物体检测后台线程 (推理在后台运行, 不阻塞UI) */
    camera_lvgl_detect_thread_start();

    /* 4. 创建安保主界面 (内部启动摄像头线程 + 定时器) */
    ui_main_create();
    ui_main_load();

    g_security_active = true;
    printf("[INTEGRATION] 智能安保系统已启动\n");
}

bool integration_security_is_active(void)
{
    return g_security_active;
}

/* ============================================================
 *  返回主页
 * ============================================================ */

void integration_return_to_home(void)
{
    printf("[INTEGRATION] 返回智能家居主页\n");

    /* 停止安保系统资源 */
    if (g_security_active) {
        /* 先清理UI定时器和摄像头控件(必须在停止线程之前, 避免竞态) */
        ui_main_cleanup();
        /* 停止物体检测 */
        camera_lvgl_set_detect(0);
        camera_lvgl_detect_thread_stop();
        /* 停止摄像头采集线程 */
        cam_thread_stop();
        /* 停止并释放 PIR */
        pir_stop();
        pir_deinit();
        /* 释放 YOLOv8 检测模型 */
        detect_deinit();
        /* 释放摄像头适配层缓冲 */
        camera_lvgl_deinit();

        g_security_active = false;
        printf("[INTEGRATION] 安保系统资源已释放\n");
    }

    /* 加载主页屏幕 */
    if (integration_home_screen != NULL) {
        if (lv_screen_active() != integration_home_screen) {
            lv_screen_load_anim(integration_home_screen,
                                 LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
        }
    } else {
        printf("[INTEGRATION] ERROR: 主页屏幕未设置, 无法返回\n");
    }
}

/* ============================================================
 *  PIR 状态查询
 * ============================================================ */

bool integration_pir_detected(void)
{
    return pir_is_detected();
}

int integration_pir_count(void)
{
    return pir_get_motion_count();
}
