/**
 * ============================================================
 * 文件名: tts.h
 * 功能描述: TTS（文本转语音）模块头文件
 *
 * 使用 espeak-ng 将文字合成语音
 * 通过独立工作线程处理，不阻塞主线程
 *
 * 【学习目标】
 *   1. 理解头文件声明
 *   2. 理解函数接口设计
 *
 * 【参考来源】
 *   基于灵犀智家 my_code/tts.h
 * ============================================================
 */

#ifndef LINGXI_TTS_H
#define LINGXI_TTS_H

/**
 * 功能：初始化 TTS 系统（创建工作线程）
 * 返回：0=成功，-1=失败
 * 必须在调用 tts_speak() 之前调用
 */
int tts_init(void);

/**
 * 功能：启用或禁用 TTS
 * 参数：enabled - 1=启用，0=禁用
 * 禁用时会清空待处理的语音队列
 */
void tts_set_enabled(int enabled);

/**
 * 功能：查询 TTS 是否启用
 * 返回：1=启用，0=禁用
 */
int tts_is_enabled(void);

/**
 * 功能：提交一段文字进行语音合成
 * 参数：text - 要朗读的文字（UTF-8 编码）
 * 返回：0=已加入队列，-1=失败（队列满或 TTS 禁用）
 * 注意：这个函数是异步的，不会等待朗读完成
 */
int tts_speak(const char *text);

/**
 * 功能：查询 TTS 是否正在忙
 * 返回：1=正在朗读或队列中有待处理任务，0=空闲
 */
int tts_is_busy(void);

/**
 * 功能：获取 TTS 后端名称
 * 返回：如 "espeak-ng"（可通过环境变量 TTS_PROGRAM 覆盖）
 */
const char *tts_get_backend(void);

#endif /* LINGXI_TTS_H */