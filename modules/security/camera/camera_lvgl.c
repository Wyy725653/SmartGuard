#include "camera_lvgl.h"
#include "ui_widget.h"
#include "../detect/detect.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

/* LVGL 显示用的 RGB565 缓冲 */
static cam_pixel_t *lvgl_frame_buf = NULL;

/* LVGL 图像描述符 */
static lv_image_dsc_t img_dsc;

/* 物体检测开关 */
int g_detect_enabled = 0;

/* 识别结果状态标签 */
static lv_obj_t *detect_status_label = NULL;

/* ============ 检测后台线程 ============
 * rknn 推理较慢(100~300ms), 原来放在 UI 主循环每 2 帧跑一次,
 * 会把整界面卡住(摄像头预览都停顿)。这里移到独立线程:
 *  UI 线程只"请求检测 + 取回带框结果", 不做推理。 */
static pthread_t detect_thread_id;
static volatile int detect_thread_run = 0;
static volatile int detect_req = 0;            /* UI -> worker: 有帧要检测 */
static pthread_mutex_t detect_mutex = PTHREAD_MUTEX_INITIALIZER;
static cam_pixel_t *detect_work = NULL;        /* worker 私有: 输入帧+画框输出 */
static cam_pixel_t *detect_publish = NULL;     /* 已完成的带框帧(UI 读取) */
static volatile int detect_result_ready = 0;

static void *detect_worker_fn(void *arg)
{
    (void)arg;
    detect_obj_t objs[DETECT_MAX_OBJ];

    while (detect_thread_run) {
        if (!detect_req) { usleep(20000); continue; }
        detect_req = 0;

        if (!g_detect_enabled || !detect_is_ready() || !camera_has_new_frame())
            continue;

        /* 推理放这里, 不阻塞 UI 主循环 */
        if (camera_snapshot(detect_work, CAM_FRAME_SIZE) == 0) {
            int n = detect_run(detect_work, CAM_WIDTH, CAM_HEIGHT, objs, DETECT_MAX_OBJ);
            if (n > 0) detect_draw(detect_work, CAM_WIDTH, CAM_HEIGHT, objs, n);

            pthread_mutex_lock(&detect_mutex);
            memcpy(detect_publish, detect_work, CAM_FRAME_SIZE);
            detect_result_ready = 1;
            pthread_mutex_unlock(&detect_mutex);
        }
    }
    return NULL;
}

int camera_lvgl_detect_thread_start(void)
{
    if (detect_thread_run) return 0;

    detect_work = (cam_pixel_t *)malloc(CAM_FRAME_SIZE);
    detect_publish = (cam_pixel_t *)malloc(CAM_FRAME_SIZE);
    if (!detect_work || !detect_publish) {
        free(detect_work);
        free(detect_publish);
        detect_work = detect_publish = NULL;
        return -1;
    }
    memset(detect_work, 0, CAM_FRAME_SIZE);
    memset(detect_publish, 0, CAM_FRAME_SIZE);
    detect_result_ready = 0;
    detect_req = 0;
    detect_thread_run = 1;

    if (pthread_create(&detect_thread_id, NULL, detect_worker_fn, NULL) != 0) {
        detect_thread_run = 0;
        free(detect_work);
        free(detect_publish);
        detect_work = detect_publish = NULL;
        return -1;
    }
    printf("[CAMERA] 检测后台线程已启动\n");
    return 0;
}

void camera_lvgl_detect_thread_stop(void)
{
    if (!detect_thread_run) return;
    detect_thread_run = 0;
    pthread_join(detect_thread_id, NULL);
    detect_thread_id = 0;
    free(detect_work);
    free(detect_publish);
    detect_work = detect_publish = NULL;
    detect_result_ready = 0;
    printf("[CAMERA] 检测后台线程已停止\n");
}

void camera_lvgl_set_status_label(lv_obj_t *lbl)
{
    detect_status_label = lbl;
}

void camera_lvgl_set_detect(int on)
{
    g_detect_enabled = on ? 1 : 0;
    if (detect_status_label) {
        lv_label_set_text(detect_status_label, on ? "检测: 开" : "检测: 关");
    }
    printf("[CAMERA] detect %s\n", on ? "on" : "off");
}

const uint16_t *camera_lvgl_get_display_frame(void)
{
    return lvgl_frame_buf;
}

lv_obj_t* camera_lvgl_create(lv_obj_t *parent, int32_t disp_w, int32_t disp_h,
                             lv_align_t align, int32_t x_ofs, int32_t y_ofs)
{
    if (!lvgl_frame_buf)
    {
        lvgl_frame_buf = (cam_pixel_t *)malloc(CAM_FRAME_SIZE);
        if (!lvgl_frame_buf) return NULL;
    }
    memset(lvgl_frame_buf, 0, CAM_FRAME_SIZE);

    memset(&img_dsc, 0, sizeof(img_dsc));
    img_dsc.header.cf     = LV_COLOR_FORMAT_RGB565;
    img_dsc.header.w      = CAM_WIDTH;
    img_dsc.header.h      = CAM_HEIGHT;
    img_dsc.header.stride  = CAM_WIDTH * CAM_BPP;
    img_dsc.data           = (const uint8_t *)lvgl_frame_buf;
    img_dsc.data_size      = CAM_FRAME_SIZE;

    // 使用传入的自定义宽高，对齐由外部控制
    lv_obj_t *img = ui_widget_create_img_buffer(parent, &img_dsc,
                                                disp_w, disp_h,
                                                LV_IMAGE_ALIGN_STRETCH, // 同比例填满不变形
                                                align,
                                                x_ofs, y_ofs);
    return img;
}

void camera_lvgl_update(lv_obj_t *img)
{
    if (!img || !lvgl_frame_buf) return;
    if (!camera_has_new_frame()) return;

    // 使用 camera_snapshot() 加锁拷贝，避免数据竞争
    camera_snapshot(lvgl_frame_buf, CAM_FRAME_SIZE);
    camera_clear_new_frame();

    // 物体检测: 推理已移到后台线程, 这里只请求检测并取回带框结果
    if (g_detect_enabled && detect_is_ready()) {
        detect_req = 1;   /* 请求后台线程检测最新帧 */
        pthread_mutex_lock(&detect_mutex);
        if (detect_result_ready) {
            memcpy(lvgl_frame_buf, detect_publish, CAM_FRAME_SIZE);
            detect_result_ready = 0;
        }
        pthread_mutex_unlock(&detect_mutex);
        if (detect_status_label) {
            char s[128];
            detect_get_summary(s, sizeof(s));
            lv_label_set_text(detect_status_label, s);
        }
    }

    // 通知 LVGL 重绘此控件
    lv_obj_invalidate(img);
}

void camera_lvgl_deinit(void)
{
    free(lvgl_frame_buf);
    lvgl_frame_buf = NULL;
}
