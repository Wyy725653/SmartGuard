#include "v4l2_camera.h"

#include <fcntl.h>
#include <linux/videodev2.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>


/* ==================== V4L 缓冲配置 ==================== */
#define V4L_BUF_COUNT 3 /* 驱动侧缓冲队列深度, 建议设为 2~3 */

/* ==================== 模块内部状态 ==================== */
static int cam_fd = -1;
static void* v4l2_mmap_ptr[V4L_BUF_COUNT] = {NULL}; /* 每个缓冲的 mmap 地址 */
static size_t v4l2_mmap_len[V4L_BUF_COUNT] = {0};   /* 每个缓冲的实际长度 */

/* 双缓冲: 采集写空闲 buf, UI 读 active buf */
static cam_pixel_t* frame_buf[2] = {NULL, NULL};
static int active_idx = 0;
static volatile bool new_frame_flag = false;
static pthread_mutex_t frame_lock = PTHREAD_MUTEX_INITIALIZER;

/* YUYV 临时缓冲 (一帧原始数据) */
static uint8_t* yuyv_buf = NULL;

/* ==================== 内部工具函数 ==================== */

static inline uint8_t clamp_u8(int v)
{
    return (uint8_t) ((v < 0) ? 0 : (v > 255) ? 255 : v);
}

/**
 * @brief YUYV → RGB565 转换, 写入 dst
 */
static void yuyv_to_rgb565(const uint8_t* yuyv, cam_pixel_t* dst)
{
    for (int i = 0; i < CAM_WIDTH * CAM_HEIGHT; i += 2)
    {
        uint8_t y0 = yuyv[0];
        uint8_t u = yuyv[1];
        uint8_t y1 = yuyv[2];
        uint8_t v = yuyv[3];
        yuyv += 4;

        int cb = u - 128;
        int cr = v - 128;

        /* 像素 0 */
        int r = y0 + (int) (1.402f * cr);
        int g = y0 - (int) (0.344f * cb) - (int) (0.714f * cr);
        int b = y0 + (int) (1.772f * cb);
        dst[0] = (uint16_t) (((clamp_u8(r) & 0xF8) << 8) | ((clamp_u8(g) & 0xFC) << 3) | (clamp_u8(b) >> 3));

        /* 像素 1 */
        r = y1 + (int) (1.402f * cr);
        g = y1 - (int) (0.344f * cb) - (int) (0.714f * cr);
        b = y1 + (int) (1.772f * cb);
        dst[1] = (uint16_t) (((clamp_u8(r) & 0xF8) << 8) | ((clamp_u8(g) & 0xFC) << 3) | (clamp_u8(b) >> 3));
        dst += 2;
    }
}

/* ==================== 公共接口实现 ==================== */
int camera_init(void)
{
    if (cam_fd >= 0)
    {
        printf("[CAM] camera_init: device already initialized\n");
        return 0;
    }

    // 1. 打开设备
    cam_fd = open(CAM_DEV_PATH, O_RDWR);
    if (cam_fd < 0)
    {
        perror("[CAM] open device failed");
        return -1;
    }

    // 2. 设置 YUYV 格式
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = CAM_WIDTH;
    fmt.fmt.pix.height = CAM_HEIGHT;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;

    if (ioctl(cam_fd, VIDIOC_S_FMT, &fmt) < 0)
    {
        perror("[CAM] set format failed");
        goto fail_close;
    }

    // 3. 请求 V4L_BUF_COUNT 个 mmap 缓冲
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = V4L_BUF_COUNT;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    if (ioctl(cam_fd, VIDIOC_REQBUFS, &req) < 0)
    {
        perror("[CAM] reqbufs failed");
        goto fail_close;
    }

    // 4. 查询每个缓冲并 mmap, 然后入队
    for (int i = 0; i < V4L_BUF_COUNT; i++)
    {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (ioctl(cam_fd, VIDIOC_QUERYBUF, &buf) < 0)
        {
            perror("[CAM] querybuf failed");
            goto fail_unmap;
        }

        v4l2_mmap_len[i] = buf.length; /* 保存每个缓冲的实际长度 */
        v4l2_mmap_ptr[i] = mmap(NULL, v4l2_mmap_len[i], PROT_READ, MAP_SHARED, cam_fd, buf.m.offset);
        if (v4l2_mmap_ptr[i] == MAP_FAILED)
        {
            perror("[CAM] mmap failed");
            v4l2_mmap_ptr[i] = NULL;
            goto fail_unmap;
        }

        if (ioctl(cam_fd, VIDIOC_QBUF, &buf) < 0)
        {
            perror("[CAM] qbuf failed");
            goto fail_unmap;
        }
    }

    // 5. 开始采集

    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(cam_fd, VIDIOC_STREAMON, &type) < 0)
    {
        perror("[CAM] streamon failed");
        goto fail_unmap;
    }

    // 6. 动态分配帧缓冲 (双缓冲 + YUYV 临时缓冲)
    frame_buf[0] = (cam_pixel_t*) malloc(CAM_FRAME_SIZE);
    frame_buf[1] = (cam_pixel_t*) malloc(CAM_FRAME_SIZE);
    yuyv_buf = (uint8_t*) malloc(CAM_WIDTH * CAM_HEIGHT * 2);

    if (!frame_buf[0] || !frame_buf[1] || !yuyv_buf)
    {
        printf("[CAM] malloc frame buffer failed\n");
        camera_deinit();
        return -1;
    }

    active_idx = 0;
    new_frame_flag = false;

    printf("[CAM] init success (%dx%d RGB565)\n", CAM_WIDTH, CAM_HEIGHT);
    return 0;

fail_unmap:
    // 释放已成功 mmap 的缓冲
    for (int i = V4L_BUF_COUNT - 1; i >= 0; i--)
    {
        if (v4l2_mmap_ptr[i])
        {
            munmap(v4l2_mmap_ptr[i], v4l2_mmap_len[i]);
            v4l2_mmap_ptr[i] = NULL;
            v4l2_mmap_len[i] = 0;
        }
    }
fail_close:
    close(cam_fd);
    cam_fd = -1;
    return -1;
}

void camera_deinit(void)
{
    // 停止采集流
    if (cam_fd >= 0)
    {
        int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ioctl(cam_fd, VIDIOC_STREAMOFF, &type);
    }
    else
    {
        printf("[CAM] camera_deinit: device not initialized\n");
        return;
    }

    // 释放 mmap (用各自保存的实际长度)
    for (int i = 0; i < V4L_BUF_COUNT; i++)
    {
        if (v4l2_mmap_ptr[i])
        {
            munmap(v4l2_mmap_ptr[i], v4l2_mmap_len[i]);
            v4l2_mmap_ptr[i] = NULL;
            v4l2_mmap_len[i] = 0;
        }
    }

    // 关闭设备
    if (cam_fd >= 0)
    {
        close(cam_fd);
        cam_fd = -1;
    }

    // 释放帧缓冲
    free(frame_buf[0]);
    frame_buf[0] = NULL;
    free(frame_buf[1]);
    frame_buf[1] = NULL;
    free(yuyv_buf);
    yuyv_buf = NULL;

    pthread_mutex_destroy(&frame_lock);
    printf("[CAM] deinit ok\n");
}

int camera_capture_frame(void)
{
    if (cam_fd < 0)
    {
        printf("[CAM] camera_capture_frame: device not initialized\n");
        return -1;
    }

    // 1. 出队: 驱动填充后返回 buf.index, 指示当前是哪个缓冲
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    if (ioctl(cam_fd, VIDIOC_DQBUF, &buf) < 0)
    {
        perror("[CAM] dqbuf failed");
        return -1;
    }

    // 2. 根据 buf.index 获取对应 mmap 地址, 拷贝 YUYV 原始数据
    memcpy(yuyv_buf, v4l2_mmap_ptr[buf.index], buf.bytesused);

    // 3. 立即重新入队, 让驱动继续采集下一帧
    if (ioctl(cam_fd, VIDIOC_QBUF, &buf) < 0)
    {
        perror("[CAM] qbuf failed");
        return -1;
    }

    // 4. 转换写入空闲缓冲 (加锁保护双缓冲切换)
    int write_idx = !active_idx;
    pthread_mutex_lock(&frame_lock);
    yuyv_to_rgb565(yuyv_buf, frame_buf[write_idx]);
    active_idx = write_idx;
    new_frame_flag = true;
    pthread_mutex_unlock(&frame_lock);

    return 0;
}

const cam_pixel_t* camera_get_active_frame(void)
{
    return frame_buf[active_idx];
}

bool camera_has_new_frame(void)
{
    return new_frame_flag;
}

void camera_clear_new_frame(void)
{
    new_frame_flag = false;
}

int camera_snapshot(cam_pixel_t* dst, int size)
{
    if (!dst || size < (int) CAM_FRAME_SIZE)
    {
        printf("[CAM] camera_snapshot: invalid dst or size\n");
        return -1;
    }

    pthread_mutex_lock(&frame_lock);
    memcpy(dst, frame_buf[active_idx], CAM_FRAME_SIZE);
    pthread_mutex_unlock(&frame_lock);

    return 0;
}