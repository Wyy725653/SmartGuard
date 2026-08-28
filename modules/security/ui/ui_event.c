#include "ui_event.h"
#include "inttypes.h"
#include "image.h"
#include "camera_lvgl.h"
#include "ui_album.h"
#include "../../integration.h"
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>

// 主界面事件回调
void ui_main_event_cb(lv_event_t *e)
{
    // 只响应点击事件
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    // 获取按钮tag
    uintptr_t tag = (uintptr_t) lv_event_get_user_data(e);

    switch (tag)
    {
        case 1:
            // 抓拍按钮点击事件: 保存到相册目录并刷新相册列表
            printf("抓拍按钮点击事件\n");
            {
                char out[256];
                if (g_detect_enabled) {
                    /* 检测开启: 保存带检测框的显示帧到相册 */
                    char filepath[160];
                    time_t now = time(NULL);
                    struct tm *tm_info = localtime(&now);
                    mkdir("album", 0755);
                    strftime(filepath, sizeof(filepath),
                             "album/photo_%Y%m%d_%H%M%S.bmp", tm_info);
                    image_save_bmp_buffer(filepath, camera_lvgl_get_display_frame());
                    snprintf(out, sizeof(out), "%s", filepath);
                } else {
                    image_snapshot_album("album", out);
                }
                printf("已保存: %s\n", out);
                ui_album_refresh();
            }
            break;
        case 2:
            // 返回按钮: 返回智能家居主页
            printf("返回按钮点击事件\n");
            integration_return_to_home();
            break;
        case 3:
            // 物体检测开关
            printf("检测开关点击事件\n");
            camera_lvgl_set_detect(!g_detect_enabled);
            break;
        default:
            break;
    }
}
