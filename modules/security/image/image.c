#include "image.h"
#include "v4l2_camera.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>   // open/O_xxx 系统IO头文件

/* ==================== BMP 文件头结构体 ==================== */
#pragma pack(1)
typedef struct {
    uint16_t bfType;        /* 文件类型, "BM" */
    uint32_t bfSize;        /* 文件总大小 */
    uint16_t bfReserved1;   /* 保留, 设为 0 */
    uint16_t bfReserved2;   /* 保留, 设为 0 */
    uint32_t bfOffBits;     /* 像素数据偏移量 (54) */
} bmp_file_header_t;

typedef struct {
    uint32_t biSize;          /* 信息头大小, 40 */
    int32_t  biWidth;         /* 图像宽度 */
    int32_t  biHeight;        /* 图像高度 (正数=倒序存储, 适合我们) */
    uint16_t biPlanes;        /* 颜色平面数, 设为 1 */
    uint16_t biBitCount;      /* 每像素位数, 24 */
    uint32_t biCompression;   /* 压缩方式, 0=无压缩 */
    uint32_t biSizeImage;     /* 像素数据大小 */
    int32_t  biXPelsPerMeter; /* 水平分辨率 */
    int32_t  biYPelsPerMeter; /* 垂直分辨率 */
    uint32_t biClrUsed;       /* 使用的颜色数, 0=全色 */
    uint32_t biClrImportant;  /* 重要颜色数, 0=全重要 */
} bmp_info_header_t;
#pragma pack()

/* ==================== 系统IO辅助：确保完整写入 ==================== */
static ssize_t sys_write_full(int fd, const void *buf, size_t len)
{
    const uint8_t *ptr = (const uint8_t *)buf;
    size_t remain = len;
    while (remain > 0)
    {
        ssize_t w = write(fd, ptr, remain);
        if (w < 0)
        {
            perror("write failed");
            return -1;
        }
        remain -= w;
        ptr += w;
    }
    return (ssize_t)len;
}

/* ==================== 内部函数 ==================== */
/**
 * @brief RGB565 像素转换为 BGR24 (BMP 使用 BGR 顺序)
 */
static inline void rgb565_to_bgr24(cam_pixel_t rgb565, uint8_t *bgr)
{
    uint8_t r = (rgb565 >> 11) & 0x1F;
    uint8_t g = (rgb565 >> 5) & 0x3F;
    uint8_t b = rgb565 & 0x1F;

    /* 扩展到 8 位 */
    bgr[0] = (b << 3) | (b >> 2);  /* B */
    bgr[1] = (g << 2) | (g >> 4);  /* G */
    bgr[2] = (r << 3) | (r >> 2);  /* R */
}

/**
 * @brief 写入 BMP 文件头
 */
static int write_bmp_headers(int fd, int32_t width, int32_t height, uint32_t pixel_data_size)
{
    bmp_file_header_t fh;
    bmp_info_header_t ih;

    /* 文件头 */
    fh.bfType = 0x4D42;  /* "BM" */
    fh.bfSize = IMG_BMP_HEADER + pixel_data_size;
    fh.bfReserved1 = 0;
    fh.bfReserved2 = 0;
    fh.bfOffBits = IMG_BMP_HEADER;

    if (sys_write_full(fd, &fh, sizeof(fh)) < 0)
        return -1;

    /* 信息头 */
    ih.biSize = sizeof(ih);
    ih.biWidth = width;
    ih.biHeight = height;  /* 正数: 从下到上存储 */
    ih.biPlanes = 1;
    ih.biBitCount = IMG_BMP_BPP;
    ih.biCompression = 0;
    ih.biSizeImage = pixel_data_size;
    ih.biXPelsPerMeter = 2835;  /* 72 DPI */
    ih.biYPelsPerMeter = 2835;
    ih.biClrUsed = 0;
    ih.biClrImportant = 0;

    if (sys_write_full(fd, &ih, sizeof(ih)) < 0)
        return -1;
    return 0;
}

int image_save_bmp_buffer(const char *filepath, const uint16_t *frame)
{
    if (filepath == NULL || frame == NULL)
    {
        printf("[IMAGE] invalid param\n");
        return -1;
    }

    int32_t w = CAM_WIDTH;
    int32_t h = CAM_HEIGHT;
    int32_t bpp = IMG_BMP_BPP;

    /* BMP 每行按 4 字节对齐, 像素数据大小 */
    uint32_t row_size = (w * bpp / 8 + 3) & ~3;
    uint32_t pixel_data_size = row_size * h;

    /* 打开文件：O_WRONLY|O_CREAT|O_TRUNC，权限0644 */
    int fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
    {
        perror("[IMAGE] open file failed");
        return -1;
    }

    /* 写入 BMP 头 */
    if (write_bmp_headers(fd, w, h, pixel_data_size) != 0)
    {
        close(fd);
        return -1;
    }

    /* 写入像素数据 (BMP 从下到上存储, 每行 BGR24) */
    uint8_t *row_buf = (uint8_t *)malloc(row_size);
    if (row_buf == NULL)
    {
        close(fd);
        return -1;
    }

    for (int32_t y = h - 1; y >= 0; y--)
    {
        memset(row_buf, 0, row_size);
        for (int32_t x = 0; x < w; x++)
        {
            uint8_t *bgr = &row_buf[x * 3];
            rgb565_to_bgr24(frame[y * w + x], bgr);
        }
        if (sys_write_full(fd, row_buf, row_size) < 0)
        {
            printf("[IMAGE] write row data error\n");
            free(row_buf);
            close(fd);
            return -1;
        }
    }

    close(fd);
    free(row_buf);

    printf("[IMAGE] BMP saved: %s (%dx%d, %u bytes)\n",
           filepath, w, h, IMG_BMP_HEADER + pixel_data_size);
    return 0;
}

int image_save_bmp(const char *filepath)
{
    if (filepath == NULL)
    {
        printf("[IMAGE] filepath is NULL\n");
        return -1;
    }

    cam_pixel_t *frame = (cam_pixel_t *)malloc(CAM_FRAME_SIZE);
    if (frame == NULL)
    {
        printf("[IMAGE] malloc frame failed\n");
        return -1;
    }

    if (camera_snapshot(frame, CAM_FRAME_SIZE) != 0)
    {
        printf("[IMAGE] camera_snapshot failed\n");
        free(frame);
        return -1;
    }

    int ret = image_save_bmp_buffer(filepath, frame);
    free(frame);
    return ret;
}

int image_snapshot_bmp(const char *dir_path, char *out_path)
{
    if (dir_path == NULL || out_path == NULL)
    {
        printf("[IMAGE] invalid param\n");
        return -1;
    }

    /* 1. 确保目录存在（mkdir本身是系统调用无需替换） */
    mkdir(dir_path, 0755);

    /* 2. 生成时间戳文件名 */
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);

    char filename[128];
    strftime(filename, sizeof(filename), "/snap_%Y%m%d_%H%M%S.bmp", tm_info);

    /* 3. 拼接完整路径 */
    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s%s", dir_path, filename);

    /* 4. 保存 */
    int ret = image_save_bmp(filepath);

    /* 5. 输出实际路径 */
    strcpy(out_path, filepath);

    return ret;
}

int image_snapshot_album(const char *album_dir, char *out_path)
{
    if (album_dir == NULL || out_path == NULL)
    {
        printf("[IMAGE] invalid param\n");
        return -1;
    }

    /* 确保相册目录存在 */
    mkdir(album_dir, 0755);

    /* 时间戳文件名: 相册/photo_YYYYmmdd_HHMMSS.bmp */
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char filename[128];
    strftime(filename, sizeof(filename), "/photo_%Y%m%d_%H%M%S.bmp", tm_info);

    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s%s", album_dir, filename);

    int ret = image_save_bmp(filepath);
    if (out_path) strcpy(out_path, filepath);
    return ret;
}

int image_load_bmp_rgb565(const char *filepath, uint16_t *out, int max_pixels,
                          int *out_w, int *out_h)
{
    if (!filepath || !out || !out_w || !out_h)
    {
        printf("[IMAGE] invalid param\n");
        return -1;
    }

    int fd = open(filepath, O_RDONLY);
    if (fd < 0)
    {
        perror("[IMAGE] open bmp failed");
        return -1;
    }

    /* 读文件头 */
    bmp_file_header_t fh;
    bmp_info_header_t ih;
    if (read(fd, &fh, sizeof(fh)) != (ssize_t)sizeof(fh) ||
        read(fd, &ih, sizeof(ih)) != (ssize_t)sizeof(ih))
    {
        printf("[IMAGE] read bmp header failed\n");
        close(fd);
        return -1;
    }

    if (ih.biCompression != 0 || ih.biBitCount != 24)
    {
        printf("[IMAGE] only support 24bit BMP\n");
        close(fd);
        return -1;
    }

    int32_t w = ih.biWidth;
    int32_t h = (ih.biHeight < 0) ? -ih.biHeight : ih.biHeight;
    if (w <= 0 || h <= 0 || w * h > max_pixels)
    {
        printf("[IMAGE] bmp size out of buffer (%dx%d)\n", w, h);
        close(fd);
        return -1;
    }

    /* 像素区偏移 */
    lseek(fd, fh.bfOffBits, SEEK_SET);

    uint32_t row_size = (w * 3 + 3) & ~3;
    uint8_t *row_buf = (uint8_t *)malloc(row_size);
    if (!row_buf)
    {
        close(fd);
        return -1;
    }

    /* BMP 像素从下到上存储 */
    int32_t bottom_up = (ih.biHeight > 0);
    for (int32_t yy = 0; yy < h; yy++)
    {
        int32_t src_y = bottom_up ? (h - 1 - yy) : yy;
        if (read(fd, row_buf, row_size) != (ssize_t)row_size)
        {
            printf("[IMAGE] read bmp row failed\n");
            free(row_buf);
            close(fd);
            return -1;
        }
        for (int32_t x = 0; x < w; x++)
        {
            uint8_t b = row_buf[x * 3 + 0];
            uint8_t g = row_buf[x * 3 + 1];
            uint8_t r = row_buf[x * 3 + 2];
            uint16_t r5 = (uint16_t)((r >> 3) & 0x1F);
            uint16_t g6 = (uint16_t)((g >> 2) & 0x3F);
            uint16_t b5 = (uint16_t)((b >> 3) & 0x1F);
            out[src_y * w + x] = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
        }
    }

    free(row_buf);
    close(fd);

    *out_w = w;
    *out_h = h;
    printf("[IMAGE] BMP loaded: %s (%dx%d)\n", filepath, w, h);
    return 0;
}