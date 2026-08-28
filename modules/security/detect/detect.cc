/*
 * detect.cc - YOLOv8 物体检测模块 (RKNN NPU)
 *
 * 纯 CPU 完成 RGB565->RGB888 转换与 letterbox(不依赖 RGA), 推理走 RKNN。
 * 复用 rknn_model_zoo 的 yolov8 后处理(postprocess.cc)。
 */
#include "yolov8.h"
#include "detect.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <pthread.h>

static rknn_app_context_t g_ctx;
static int g_inited = 0;

/* 最近一次检测的摘要(UI显示用) */
static char g_summary[160] = "";
static pthread_mutex_t g_sum_mutex = PTHREAD_MUTEX_INITIALIZER;

/* ============ 颜色转换 ============ */
static inline uint8_t r5t8(uint16_t c) { uint8_t v = (uint8_t)((c >> 11) & 0x1f); return (uint8_t)((v << 3) | (v >> 2)); }
static inline uint8_t g6t8(uint16_t c) { uint8_t v = (uint8_t)((c >> 5)  & 0x3f); return (uint8_t)((v << 2) | (v >> 4)); }
static inline uint8_t b5t8(uint16_t c) { uint8_t v = (uint8_t)(c & 0x1f);          return (uint8_t)((v << 3) | (v >> 2)); }

static void rgb565_to_rgb888(const uint16_t *src, uint8_t *dst, int w, int h)
{
    for (int i = 0; i < w * h; i++) {
        uint16_t c = src[i];
        dst[0] = r5t8(c);
        dst[1] = g6t8(c);
        dst[2] = b5t8(c);
        dst += 3;
    }
}

/* ============ letterbox (纯CPU最近邻, 与 post_process 坐标映射兼容) ============ */
static void letterbox_fill(const uint8_t *src, int sw, int sh,
                           uint8_t *dst, int dw, int dh, letterbox_t *lb)
{
    float scale = std::min((float)dw / sw, (float)dh / sh);
    int new_w = (int)(sw * scale);
    int new_h = (int)(sh * scale);
    int x_pad = (dw - new_w) / 2;
    int y_pad = (dh - new_h) / 2;

    memset(dst, 114, (size_t)dw * dh * 3);

    for (int y = 0; y < new_h; y++) {
        int sy = (int)(y / scale);
        if (sy >= sh) sy = sh - 1;
        uint8_t *drow = dst + ((y_pad + y) * dw + x_pad) * 3;
        const uint8_t *srow = src + (size_t)sy * sw * 3;
        for (int x = 0; x < new_w; x++) {
            int sx = (int)(x / scale);
            if (sx >= sw) sx = sw - 1;
            drow[x * 3 + 0] = srow[sx * 3 + 0];
            drow[x * 3 + 1] = srow[sx * 3 + 1];
            drow[x * 3 + 2] = srow[sx * 3 + 2];
        }
    }

    lb->x_pad = x_pad;
    lb->y_pad = y_pad;
    lb->scale = scale;
}

/* ============ 模型文件读取 ============ */
static int read_model_file(const char *path, char **out, int *len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc(sz > 0 ? (size_t)sz : 1);
    if (!buf) { fclose(fp); return -1; }
    if (sz > 0 && fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf); fclose(fp); return -1;
    }
    fclose(fp);
    *out = buf;
    *len = (int)sz;
    return 0;
}

/* ============ 实现 yolov8.h 声明的三个接口 ============ */
int init_yolov8_model(const char *model_path, rknn_app_context_t *app_ctx)
{
    int ret;
    char *model = NULL;
    int model_len = 0;
    rknn_context ctx = 0;

    if (read_model_file(model_path, &model, &model_len) < 0 || model == NULL) {
        printf("[DETECT] load model fail: %s\n", model_path);
        return -1;
    }

    ret = rknn_init(&ctx, model, (uint32_t)model_len, 0, NULL);
    free(model);
    if (ret < 0) {
        printf("[DETECT] rknn_init fail! ret=%d\n", ret);
        return -1;
    }

    rknn_input_output_num io_num;
    ret = rknn_query(ctx, RKNN_QUERY_IN_OUT_NUM, &io_num, sizeof(io_num));
    if (ret != RKNN_SUCC) {
        printf("[DETECT] rknn_query IN_OUT_NUM fail! ret=%d\n", ret);
        rknn_destroy(ctx);
        return -1;
    }

    /* 用 malloc 代替变长数组(VLA), 兼容严格 -std=c++17 */
    rknn_tensor_attr *input_attrs = (rknn_tensor_attr *)malloc((size_t)io_num.n_input * sizeof(rknn_tensor_attr));
    rknn_tensor_attr *output_attrs = (rknn_tensor_attr *)malloc((size_t)io_num.n_output * sizeof(rknn_tensor_attr));
    if (!input_attrs || !output_attrs) {
        printf("[DETECT] malloc attrs fail\n");
        free(input_attrs); free(output_attrs);
        rknn_destroy(ctx);
        return -1;
    }
    memset(input_attrs, 0, (size_t)io_num.n_input * sizeof(rknn_tensor_attr));
    for (int i = 0; i < io_num.n_input; i++) {
        input_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_INPUT_ATTR, &input_attrs[i], sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("[DETECT] rknn_query INPUT_ATTR fail! ret=%d\n", ret);
            free(input_attrs); free(output_attrs);
            rknn_destroy(ctx);
            return -1;
        }
    }

    memset(output_attrs, 0, (size_t)io_num.n_output * sizeof(rknn_tensor_attr));
    for (int i = 0; i < io_num.n_output; i++) {
        output_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_OUTPUT_ATTR, &output_attrs[i], sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("[DETECT] rknn_query OUTPUT_ATTR fail! ret=%d\n", ret);
            free(input_attrs); free(output_attrs);
            rknn_destroy(ctx);
            return -1;
        }
    }

    app_ctx->rknn_ctx = ctx;
    app_ctx->io_num = io_num;
    app_ctx->is_quant = (output_attrs[0].qnt_type == RKNN_TENSOR_QNT_AFFINE_ASYMMETRIC &&
                         output_attrs[0].type == RKNN_TENSOR_INT8);
    app_ctx->input_attrs = (rknn_tensor_attr *)malloc(io_num.n_input * sizeof(rknn_tensor_attr));
    app_ctx->output_attrs = (rknn_tensor_attr *)malloc(io_num.n_output * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->input_attrs, input_attrs, io_num.n_input * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->output_attrs, output_attrs, io_num.n_output * sizeof(rknn_tensor_attr));

    if (input_attrs[0].fmt == RKNN_TENSOR_NCHW) {
        app_ctx->model_channel = input_attrs[0].dims[1];
        app_ctx->model_height  = input_attrs[0].dims[2];
        app_ctx->model_width   = input_attrs[0].dims[3];
    } else {
        app_ctx->model_height  = input_attrs[0].dims[1];
        app_ctx->model_width   = input_attrs[0].dims[2];
        app_ctx->model_channel = input_attrs[0].dims[3];
    }
    printf("[DETECT] model input=%dx%dx%d, quant=%d\n",
           app_ctx->model_width, app_ctx->model_height, app_ctx->model_channel,
           app_ctx->is_quant ? 1 : 0);

    free(input_attrs);
    free(output_attrs);
    return 0;
}

int release_yolov8_model(rknn_app_context_t *app_ctx)
{
    if (!app_ctx) return 0;
    if (app_ctx->input_attrs)  { free(app_ctx->input_attrs);  app_ctx->input_attrs = NULL; }
    if (app_ctx->output_attrs) { free(app_ctx->output_attrs); app_ctx->output_attrs = NULL; }
    if (app_ctx->rknn_ctx)     { rknn_destroy(app_ctx->rknn_ctx); app_ctx->rknn_ctx = 0; }
    return 0;
}

int inference_yolov8_model(rknn_app_context_t *app_ctx, image_buffer_t *img, object_detect_result_list *od_results)
{
    int ret;
    letterbox_t letter_box;
    rknn_input inputs[1];
    /* 用 malloc 代替变长数组(VLA), 兼容严格 -std=c++17 */
    rknn_output *outputs = (rknn_output *)malloc((size_t)app_ctx->io_num.n_output * sizeof(rknn_output));

    if (!app_ctx || !img || !od_results || !img->virt_addr) {
        free(outputs);
        return -1;
    }

    memset(od_results, 0, sizeof(*od_results));
    memset(&letter_box, 0, sizeof(letter_box));
    memset(inputs, 0, sizeof(inputs));
    memset(outputs, 0, (size_t)app_ctx->io_num.n_output * sizeof(rknn_output));

    int mw = app_ctx->model_width;
    int mh = app_ctx->model_height;

    /* 复用静态缓冲, 避免每帧 malloc 大块内存造成碎片 */
    static uint8_t *s_dst = NULL;
    static size_t s_dst_sz = 0;
    size_t need = (size_t)mw * mh * 3;
    if (!s_dst || s_dst_sz < need) {
        free(s_dst);
        s_dst = (uint8_t *)malloc(need);
        if (!s_dst) {
            free(outputs);
            return -1;
        }
        s_dst_sz = need;
    }

    letterbox_fill(img->virt_addr, img->width, img->height, s_dst, mw, mh, &letter_box);

    inputs[0].index = 0;
    inputs[0].type = RKNN_TENSOR_UINT8;
    inputs[0].fmt = RKNN_TENSOR_NHWC;
    inputs[0].size = (uint32_t)(mw * mh * app_ctx->model_channel);
    inputs[0].buf = s_dst;

    ret = rknn_inputs_set(app_ctx->rknn_ctx, 1, inputs);
    if (ret < 0) {
        free(outputs);
        return -1;
    }

    ret = rknn_run(app_ctx->rknn_ctx, nullptr);
    if (ret < 0) {
        free(outputs);
        return -1;
    }

    for (int i = 0; i < app_ctx->io_num.n_output; i++) {
        outputs[i].index = i;
        outputs[i].want_float = (!app_ctx->is_quant);
    }
    ret = rknn_outputs_get(app_ctx->rknn_ctx, app_ctx->io_num.n_output, outputs, NULL);
    if (ret >= 0) {
        post_process(app_ctx, outputs, &letter_box, BOX_THRESH, NMS_THRESH, od_results);
        rknn_outputs_release(app_ctx->rknn_ctx, app_ctx->io_num.n_output, outputs);
    }
    free(outputs);
    return ret;
}

/* ============ 检测框架内的目标颜色(画框用) ============ */
static const uint16_t detect_palette[] = {
    0xF800, /* 红 */ 0x07E0, /* 绿 */ 0x001F, /* 蓝 */
    0xFFE0, /* 黄 */ 0x07FF, /* 青 */ 0xF81F, /* 品红 */
    0xFD20, /* 橙 */ 0x8410, /* 灰 */
};

/* ============ C 接口 ============ */
extern "C" int detect_init(const char *model_path)
{
    if (g_inited) return 0;
    init_post_process();   /* 加载 COCO 标签 */
    if (init_yolov8_model(model_path, &g_ctx) != 0) {
        printf("[DETECT] init_yolov8_model fail\n");
        return -1;
    }
    g_inited = 1;
    printf("[DETECT] YOLOv8 检测模块就绪\n");
    return 0;
}

extern "C" void detect_deinit(void)
{
    if (!g_inited) return;
    deinit_post_process();
    release_yolov8_model(&g_ctx);
    g_inited = 0;
}

extern "C" int detect_is_ready(void)
{
    return g_inited;
}

extern "C" int detect_run(const uint16_t *rgb565, int w, int h,
                          detect_obj_t *objs, int max_objs)
{
    if (!g_inited || !rgb565 || !objs || max_objs <= 0) return 0;

    /* 复用静态缓冲, 避免每帧 malloc */
    static uint8_t *s_rgb888 = NULL;
    static size_t s_rgb888_sz = 0;
    size_t need = (size_t)w * h * 3;
    if (!s_rgb888 || s_rgb888_sz < need) {
        free(s_rgb888);
        s_rgb888 = (uint8_t *)malloc(need);
        if (!s_rgb888) return 0;
        s_rgb888_sz = need;
    }
    rgb565_to_rgb888(rgb565, s_rgb888, w, h);

    image_buffer_t img;
    memset(&img, 0, sizeof(img));
    img.width = w;
    img.height = h;
    img.width_stride = w;
    img.height_stride = h;
    img.format = IMAGE_FORMAT_RGB888;
    img.virt_addr = s_rgb888;
    img.size = w * h * 3;

    object_detect_result_list od;
    if (inference_yolov8_model(&g_ctx, &img, &od) < 0) {
        return 0;
    }

    int n = od.count;
    if (n > max_objs) n = max_objs;
    for (int i = 0; i < n; i++) {
        objs[i].x = od.results[i].box.left;
        objs[i].y = od.results[i].box.top;
        objs[i].w = od.results[i].box.right - od.results[i].box.left;
        objs[i].h = od.results[i].box.bottom - od.results[i].box.top;
        objs[i].class_id = od.results[i].cls_id;
        objs[i].score = od.results[i].prop;
        objs[i].name = coco_cls_to_name(od.results[i].cls_id);
    }

    /* 摘要 */
    char tmp[160];
    if (n > 0) {
        int off = snprintf(tmp, sizeof(tmp), "%d: ", n);
        for (int i = 0; i < n && i < 4 && off < (int)sizeof(tmp) - 32; i++) {
            off += snprintf(tmp + off, sizeof(tmp) - off, "%s%.2f ",
                            objs[i].name ? objs[i].name : "?", objs[i].score);
        }
    } else {
        snprintf(tmp, sizeof(tmp), "无");
    }
    pthread_mutex_lock(&g_sum_mutex);
    strncpy(g_summary, tmp, sizeof(g_summary) - 1);
    pthread_mutex_unlock(&g_sum_mutex);

    return n;
}

extern "C" void detect_draw(uint16_t *rgb565, int w, int h,
                            const detect_obj_t *objs, int n)
{
    if (!rgb565 || n <= 0) return;
    for (int k = 0; k < n; k++) {
        const detect_obj_t *o = &objs[k];
        int x1 = o->x, y1 = o->y;
        int x2 = o->x + o->w - 1, y2 = o->y + o->h - 1;
        uint16_t color = detect_palette[o->class_id % (sizeof(detect_palette) / sizeof(detect_palette[0]))];

        /* 上下边框 */
        for (int x = x1; x <= x2; x++) {
            if (x < 0 || x >= w) continue;
            if (y1 >= 0 && y1 < h) rgb565[(size_t)y1 * w + x] = color;
            if (y2 >= 0 && y2 < h) rgb565[(size_t)y2 * w + x] = color;
        }
        /* 左右边框 */
        for (int y = y1; y <= y2; y++) {
            if (y < 0 || y >= h) continue;
            if (x1 >= 0 && x1 < w) rgb565[(size_t)y * w + x1] = color;
            if (x2 >= 0 && x2 < w) rgb565[(size_t)y * w + x2] = color;
        }
    }
}

extern "C" void detect_get_summary(char *buf, int buflen)
{
    if (!buf || buflen <= 0) return;
    pthread_mutex_lock(&g_sum_mutex);
    strncpy(buf, g_summary, (size_t)buflen - 1);
    buf[buflen - 1] = '\0';
    pthread_mutex_unlock(&g_sum_mutex);
}
