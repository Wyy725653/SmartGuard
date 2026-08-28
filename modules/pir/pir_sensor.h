#ifndef __PIR_SENSOR_H__
#define __PIR_SENSOR_H__

#include <stdbool.h>

/* PIR 人体红外传感器模块
 * 基于 HC-SR501, 使用 GPIO sysfs 接口
 * 默认 GPIO: GPIO1_A4 (编号 36), 对应 RK3568 开发板 J802 Pin14
 */

#define PIR_GPIO_NUM    36   /* GPIO1_A4 = 1*32 + 4 */

/* 回调函数类型: 人体状态变化时触发
 * detected: true=检测到人体, false=人体离开
 */
typedef void (*pir_callback_t)(bool detected);

/**
 * @brief 初始化 PIR 传感器 (导出 GPIO + 设置输入方向)
 * @return 0 成功, -1 失败
 */
int pir_init(void);

/**
 * @brief 释放 PIR 传感器 GPIO
 */
void pir_deinit(void);

/**
 * @brief 启动人体检测后台线程
 * @param cb 状态变化回调 (可为 NULL)
 * @return 0 成功, -1 失败
 */
int pir_start(pir_callback_t cb);

/**
 * @brief 停止检测线程
 */
void pir_stop(void);

/**
 * @brief 查询当前是否检测到人体
 * @return true=有人, false=无人
 */
bool pir_is_detected(void);

/**
 * @brief 查询检测线程是否在运行
 */
bool pir_is_running(void);

/**
 * @brief 获取累计检测次数
 */
int pir_get_motion_count(void);

#endif /* __PIR_SENSOR_H__ */
