#ifndef __IMAGE_H__
#define __IMAGE_H__

#include <stdint.h>
#include <stdbool.h>

/* BMP 文件格式配置 */
#define IMG_BMP_BPP     24      /* 24位真彩色 */
#define IMG_BMP_HEADER  54      /* BMP 文件头 + 信息头共 54 字节 */

/**
 * @brief 抓拍并保存为 BMP 文件 (24位 RGB, 无压缩)
 *        自动生成带时间戳的文件名
 * @param dir_path 存储目录 (如 "/mnt/sdcard" 或 "/tmp")
 * @param out_path 输出缓冲, 写入实际保存的完整路径 (至少 128 字节)
 * @return 0 成功, -1 失败
 */
int image_snapshot_bmp(const char *dir_path, char *out_path);

/**
 * @brief 直接抓拍并保存为指定文件名的 BMP 文件
 * @param filepath 完整文件路径 (如 "/mnt/sdcard/snap_001.bmp")
 * @return 0 成功, -1 失败
 */
int image_save_bmp(const char *filepath);

/**
 * @brief 把指定的 RGB565 帧缓冲保存为 BMP 文件 (用于保存带检测框的显示帧)
 * @param filepath 完整文件路径
 * @param frame RGB565 帧数据 (CAM_WIDTH x CAM_HEIGHT)
 * @return 0 成功, -1 失败
 */
int image_save_bmp_buffer(const char *filepath, const uint16_t *frame);

/**
 * @brief 抓拍保存到相册目录, 带时间戳文件名 (相册用)
 * @param album_dir 相册目录 (如 "album")
 * @param out_path  输出缓冲, 写入实际保存的完整路径
 * @return 0 成功, -1 失败
 */
int image_snapshot_album(const char *album_dir, char *out_path);

/**
 * @brief 从 BMP 文件加载为 RGB565 帧 (供相册回看 + 二次识别)
 * @param filepath   BMP 完整路径
 * @param out        输出 RGB565 缓冲 (至少 max_pixels 个元素)
 * @param max_pixels 缓冲可容纳像素数
 * @param out_w      输出宽
 * @param out_h      输出高
 * @return 0 成功, -1 失败
 */
int image_load_bmp_rgb565(const char *filepath, uint16_t *out, int max_pixels,
                          int *out_w, int *out_h);

#endif
