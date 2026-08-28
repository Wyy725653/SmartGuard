#ifndef __UI_WIDGET_H__
#define __UI_WIDGET_H__

#include "lvgl/lvgl.h"

// 容器/底板的圆角大小
#define RADIUS_BOX          12
// 按钮的圆角大小
#define RADIUS_BTN          6
// 文本框的圆角大小
#define RADIUS_TEXTAREA     6

// 弹窗背后黑色半透明遮罩的透明度（0~255，越大越黑）
#define COLOR_MASK_OPA      140

// 按钮正常状态的背景色（蓝色）
#define COLOR_BTN_NORM      0x0088FF

// 按钮按下时的背景色（深蓝色，按压反馈）
#define COLOR_BTN_PRESS     0x0055AA

/**
 * @brief 创建基础圆角容器box，用作界面底板/背景框
 * @param parent 父对象
 * @param w 容器宽度
 * @param h 容器高度
 * @param align 对齐基准
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @param bg_color 容器背景颜色
 * @param pad 容器边距，-1 默认
 * @param scrollable 是否开启滚动条
 * @return lv_obj_t* 容器控件
 */
lv_obj_t* ui_widget_create_box(lv_obj_t* parent, int32_t w, int32_t h, lv_align_t align,
                               int32_t x_ofs, int32_t y_ofs, lv_color_t bg_color, int32_t pad, bool scrollable);

/**
 * @brief 初始化控件模块内置统一样式
 * @note 所有界面创建前调用一次即可，全局共用一套按钮样式
 */
void ui_widget_style_init(void);

/**
 * @brief 创建标准化通用按钮（宽高、两种背景色外部自定义传入）
 * @param parent 父控件容器
 * @param text 按钮文字
 * @param btn_w 按钮宽度
 * @param btn_h 按钮高度
 * @param norm_color 常态背景色
 * @param press_color 按压背景色
 * @param align 对齐基准
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @param tag 区分标记
 * @param cb 点击回调
 * @return 按钮对象
 */
lv_obj_t* ui_widget_create_btn(lv_obj_t* parent, const char* text,
                               int32_t btn_w, int32_t btn_h,
                               lv_color_t norm_color, lv_color_t press_color,
                               lv_align_t align, int32_t x_ofs, int32_t y_ofs,
                               uintptr_t tag, lv_event_cb_t cb);


/**
 * @brief 创建标准文字标签label
 * @param parent 父容器
 * @param text 显示文字内容
 * @param align 对齐基准
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @param font 指定使用的字体指针
 * @param text_color 文字颜色
 * @return lv_obj_t* 文字控件对象
 */
lv_obj_t* ui_widget_create_label(lv_obj_t* parent, const char* text, lv_align_t align,
                                 int32_t x_ofs, int32_t y_ofs,
                                 const lv_font_t* font, lv_color_t text_color);

/**
 * @brief 创建静态文字标签label
 * @param parent 父容器
 * @param text 显示文字内容
 * @param align 对齐基准
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @param font 指定使用的字体指针
 * @param text_color 文字颜色
 * @return lv_obj_t* 文字控件对象
 */
lv_obj_t* ui_widget_create_label_static(lv_obj_t* parent, const char* text, lv_align_t align,
                                 int32_t x_ofs, int32_t y_ofs,
                                 const lv_font_t* font, lv_color_t text_color);

/**
 * @brief 创建完整弹窗（遮罩+主体框）
 * @param win_w 弹窗主体宽度
 * @param win_h 弹窗主体高度
 * @param bg_color 弹窗背景色
 * @param has_close_bth 是否需要默认返回键
 * @return 弹窗主体容器（遮罩自动创建在顶层）
 */
lv_obj_t* ui_widget_create_popup(int32_t win_w, int32_t win_h, lv_color_t bg_color, bool has_close_btn);

/**
 * @brief 从磁盘文件创建普通图片控件(bmp/png/jpg)，完全匹配LVGL9官方lv_image.h接口
 * @param parent 父容器控件
 * @param file_path 文件路径，Linux环境必须以 A: 开头（LVGL自定义盘符规则）
 * @param img_w 图片控件画布宽度（可视区域宽）
 * @param img_h 图片控件画布高度（可视区域高）
 * @param align_mode 图片内部适配模式 lv_image_align_t
 *        LV_IMAGE_ALIGN_DEFAULT：原图尺寸，左上角对齐画布，大图自动裁剪
 *        LV_IMAGE_ALIGN_TOP_LEFT/TOP_MID/TOP_RIGHT...：原图按对应方位摆放，超出裁剪
 *        LV_IMAGE_ALIGN_CENTER：原图居中放置，大图四周裁剪
 *        LV_IMAGE_ALIGN_STRETCH：强制拉伸填满画布，图片变形；会覆盖手动旋转/缩放/轴心
 *        LV_IMAGE_ALIGN_TILE：平铺重复填充画布
 * @param align 图片控件整体在父容器中的对齐基准 LV_ALIGN_xxx
 * @param x_ofs 整体X轴偏移像素
 * @param y_ofs 整体Y轴偏移像素
 * @return lv_obj_t* lv_image图片控件指针
 * @note 若传入LV_IMAGE_ALIGN_STRETCH，手动设置的rotation、scale、pivot会被内部重置失效
 */
lv_obj_t* ui_widget_create_img_file(lv_obj_t* parent, const char* file_path,
                                    int32_t img_w, int32_t img_h,
                                    lv_image_align_t align_mode,
                                    lv_align_t align, int32_t x_ofs, int32_t y_ofs);

/**
 * @brief 创建内存图像控件（用于摄像头RGB565帧、内存缓存图像）
 * @param parent 父容器
 * @param dsc 图像描述符 lv_img_dsc_t（摄像头帧数据）
 * @param img_w 控件画布宽
 * @param img_h 控件画布高
 * @param align_mode 图片内部填充模式
 * @param align 控件在父容器对齐基准
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @return lv_image控件指针
 */
lv_obj_t* ui_widget_create_img_buffer(lv_obj_t* parent, const lv_img_dsc_t* dsc,
                                      int32_t img_w, int32_t img_h,
                                      lv_image_align_t align_mode,
                                      lv_align_t align, int32_t x_ofs, int32_t y_ofs);

/**
 * @brief 创建文本框，支持绑定软键盘焦点联动
 * @param parent 父容器
 * @param w 文本框宽度
 * @param h 文本框高度
 * @param align 父容器对齐方式
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @param kb 软键盘句柄，传NULL则不绑定焦点事件
 * @return 文本框控件指针
 */
lv_obj_t* ui_widget_create_textarea(lv_obj_t* parent,
                                    int32_t w, int32_t h,
                                    lv_align_t align, int32_t x_ofs, int32_t y_ofs,
                                    lv_obj_t* kb);

/**
 * @brief 创建软键盘，默认隐藏，放在屏幕底层
 * @param parent 父容器（一般填屏幕）
 * @param kb_w 软键盘宽度
 * @param kb_h 软键盘高度
 * @param align 对齐方式（推荐LV_ALIGN_BOTTOM_MID贴底部）
 * @param x_ofs X偏移
 * @param y_ofs Y偏移
 * @return 软键盘控件指针
 */
lv_obj_t* ui_widget_create_keyboard(lv_obj_t* parent,
                                    int32_t kb_w, int32_t kb_h,
                                    lv_align_t align, int32_t x_ofs, int32_t y_ofs);
                                    
    
#endif