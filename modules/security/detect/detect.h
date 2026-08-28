#ifndef DETECT_H
#define DETECT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DETECT_MAX_OBJ 32

/* 检测结果(坐标为原图像素) */
typedef struct {
    int x, y, w, h;       /* 物体框 */
    int class_id;         /* COCO类别id */
    float score;          /* 置信度 0~1 */
    const char *name;     /* 类别名(指向内部静态表) */
} detect_obj_t;

/* 初始化: model_path 为 yolov8.rknn 路径; 返回 0 成功 */
int detect_init(const char *model_path);

/* 释放 */
void detect_deinit(void);

/* 是否已初始化 */
int detect_is_ready(void);

/* 对一帧 RGB565(w x h) 做检测, 结果写入 objs, 返回检测到几个(<=max_objs) */
int detect_run(const uint16_t *rgb565, int w, int h, detect_obj_t *objs, int max_objs);

/* 在 RGB565 帧上画检测框 */
void detect_draw(uint16_t *rgb565, int w, int h, const detect_obj_t *objs, int n);

/* 最近一次检测的摘要文本(供UI显示, 如 "物体2个: person 0.95"), 线程安全 */
void detect_get_summary(char *buf, int buflen);

#ifdef __cplusplus
}
#endif

#endif /* DETECT_H */
