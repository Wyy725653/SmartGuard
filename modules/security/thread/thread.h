#ifndef __THREAD_H__
#define __THREAD_H__

#include <pthread.h>
#include <stdbool.h>
#include "config.h"

#if ENABLE_GY39_SENSOR
#include "GY39.h"
#endif

/* ==================== 摄像头线程接口 ==================== */

/**
 * @brief 启动摄像头采集线程
 * @return 0 成功, -1 失败
 */
int cam_thread_start(void);

/**
 * @brief 停止摄像头采集线程 (阻塞等待线程退出)
 */
void cam_thread_stop(void);

/**
 * @brief 查询摄像头线程是否正在运行
 */
bool cam_thread_is_running(void);

/* ==================== GY39 传感器线程接口 ==================== */

#if ENABLE_GY39_SENSOR

/**
 * @brief 启动 GY39 读取线程 (打开串口 + 配置自动上报)
 * @return 0 成功, -1 失败
 */
int gy39_thread_start(void);

/**
 * @brief 停止 GY39 读取线程 (阻塞等待线程退出, 关闭串口)
 */
void gy39_thread_stop(void);

/**
 * @brief 查询 GY39 线程是否正在运行
 */
bool gy39_thread_is_running(void);

/**
 * @brief 获取最新光照数据 (线程安全)
 * @param out 输出结构体指针
 * @return 0 成功, -1 失败
 */
int gy39_get_lux_data(Gy39LuxData *out);

/**
 * @brief 获取最新环境数据 (线程安全)
 * @param out 输出结构体指针
 * @return 0 成功, -1 失败
 */
int gy39_get_env_data(Gy39EnvData *out);

#else

/* GY39 未启用时的空实现 */
static inline int gy39_thread_start(void) { return 0; }
static inline void gy39_thread_stop(void) {}
static inline bool gy39_thread_is_running(void) { return false; }
static inline int gy39_get_lux_data(void *out) { (void)out; return -1; }
static inline int gy39_get_env_data(void *out) { (void)out; return -1; }

#endif

#endif