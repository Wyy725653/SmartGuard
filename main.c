#include "lvgl/lvgl.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "my_code/client.h"
#include "my_code/device.h"
#include "my_code/audio.h"
#include "my_code/config_store.h"
#include "my_code/tts.h"
#include "modules/integration.h"

extern const lv_font_t smart_home_font_18;
extern const lv_font_t smart_home_font_22;

#define SCREEN_WIDTH 1024
#define SCREEN_HEIGHT 600

#define COLOR_BG          0x080D1B
#define COLOR_PANEL       0x11182B
#define COLOR_CARD        0x182238
#define COLOR_CARD_ACTIVE 0x202D48
#define COLOR_TEXT        0xF5F7FF
#define COLOR_MUTED       0x8C98B3
#define COLOR_CYAN        0x52D3D8
#define COLOR_BLUE        0x5B8CFF
#define COLOR_GOLD        0xFFC857
#define COLOR_GREEN       0x49D49D
#define COLOR_RED         0xFF5C77
#define COLOR_MUSIC_RED   0xE94B50
#define COLOR_MUSIC_DARK  0x160F14

typedef struct {
    bool light_on;
    bool curtain_open;
    bool alarm_on;
} home_state_t;

typedef struct {
    lv_obj_t *card;
    lv_obj_t *icon_bg;
    lv_obj_t *icon;
    lv_obj_t *state;
    lv_obj_t *detail;
    lv_obj_t *button;
    lv_obj_t *button_text;
    uint32_t accent;
} device_ui_t;

typedef enum {
    DEVICE_LIGHT,
    DEVICE_CURTAIN,
    DEVICE_ALARM
} device_kind_t;

typedef enum {
    SCENE_HOME,
    SCENE_AWAY,
    SCENE_MORNING,
    SCENE_NIGHT
} scene_kind_t;

typedef enum {
    SETTINGS_PIN_IDLE,
    SETTINGS_PIN_VERIFY,
    SETTINGS_PIN_NEW,
    SETTINGS_PIN_CONFIRM
} settings_pin_state_t;

typedef struct {
    const char *text;
    int value;
} pin_key_t;

typedef struct {
    const char *title;
    const char *subtitle;
    scene_kind_t scene;
} scene_button_t;

typedef struct {
    const char *path;
    const char *title;
    const char *subtitle;
} album_item_t;

typedef struct {
    const char *path;
    const char *title;
    const char *subtitle;
    uint32_t duration_ms;
    uint32_t accent;
} music_item_t;

static home_state_t home_state = {false, false, false};

static lv_obj_t *splash_screen;
static lv_obj_t *lock_screen;
static lv_obj_t *home_screen;
static lv_obj_t *album_screen;
static lv_obj_t *music_screen;
static lv_obj_t *settings_screen;
static lv_obj_t *boot_bar;
static lv_obj_t *boot_status;
static lv_obj_t *boot_ring;
static lv_obj_t *lock_time_label;
static lv_obj_t *lock_date_label;
static lv_obj_t *lock_message;
static lv_obj_t *pin_dots[4];
static lv_obj_t *pin_card;
static lv_obj_t *home_time_label;
static lv_obj_t *voice_pill;
static lv_obj_t *voice_label;
static lv_obj_t *toast_panel;
static lv_obj_t *toast_label;
static lv_timer_t *toast_timer;
static lv_obj_t *sensor_temperature;
static lv_obj_t *sensor_humidity;
static lv_obj_t *sensor_energy;
static lv_obj_t *security_summary;
static lv_obj_t *album_image;
static lv_obj_t *album_title_label;
static lv_obj_t *album_subtitle_label;
static lv_obj_t *album_counter_label;
static lv_obj_t *album_voice_pill;
static lv_obj_t *album_voice_label;
static lv_obj_t *music_title_label;
static lv_obj_t *music_subtitle_label;
static lv_obj_t *music_counter_label;
static lv_obj_t *music_status_label;
static lv_obj_t *music_time_label;
static lv_obj_t *music_progress;
static lv_obj_t *music_play_label;
static lv_obj_t *music_disc;
static lv_obj_t *music_voice_pill;
static lv_obj_t *music_voice_label;
static lv_obj_t *music_track_cards[4];
static lv_obj_t *voice_result_label;
static lv_obj_t *settings_pin_message;
static lv_obj_t *settings_pin_dots[4];
static lv_obj_t *settings_temperature_label;
static lv_obj_t *settings_threshold_label;
static lv_obj_t *settings_automation_button;
static lv_obj_t *settings_automation_label;
static lv_obj_t *settings_rule_status_label;
static lv_obj_t *settings_tts_button;
static lv_obj_t *settings_tts_label;

static device_ui_t light_ui;
static device_ui_t curtain_ui;
static device_ui_t alarm_ui;

static char pin_value[5] = {0};
static unsigned int pin_length;
static int last_voice_state = -1;
static uint32_t light_pending_sequence;
static uint32_t alarm_pending_sequence;
static bool light_previous_state;
static bool alarm_previous_state;
static unsigned int album_index;
static unsigned int music_index;
static uint32_t music_position_ms;
static uint32_t music_last_tick;
static int32_t music_disc_angle;
static bool music_paused_for_voice;
static bool music_paused_for_tts;
static app_config_t app_config;
static settings_pin_state_t settings_pin_state;
static char settings_pin_value[5];
static char settings_new_pin[5];
static unsigned int settings_pin_length;
static int simulated_temperature_tenths = 235;
static bool temperature_rule_triggered;
static bool temperature_rule_alarm_owned;
static char last_voice_text[64] = "等待语音指令";

static pin_key_t pin_keys[] = {
    {"1", 1}, {"2", 2}, {"3", 3},
    {"4", 4}, {"5", 5}, {"6", 6},
    {"7", 7}, {"8", 8}, {"9", 9},
    {"清除", -1}, {"0", 0}, {"确认", -2}
};

static device_kind_t device_kinds[] = {
    DEVICE_LIGHT, DEVICE_CURTAIN, DEVICE_ALARM
};

static scene_button_t scene_buttons[] = {
    {"回家", "灯光与窗帘", SCENE_HOME},
    {"离家", "安全防护", SCENE_AWAY},
    {"晚安", "夜间守护", SCENE_NIGHT}
};

static const album_item_t album_items[] = {
    {"A:pic/album_01_mountain.bmp", "山海晨光", "静谧湖面与远山倒影"},
    {"A:pic/album_02_home.bmp", "林间灯火", "暮色中的智慧之家"},
    {"A:pic/album_03_coast.bmp", "海岸落日", "晚霞映照碧蓝海湾"},
    {"A:pic/album_04_forest.bmp", "雨后森林", "晨光穿过林间小径"}
};

static const music_item_t music_items[] = {
    {"music/morning_light.wav", "晨光序曲", "NOVA Music", 10000, COLOR_MUSIC_RED},
    {"music/coastal_breeze.wav", "海岸微风", "NOVA Music", 10000, COLOR_MUSIC_RED},
    {"music/starlit_home.wav", "星夜归家", "NOVA Music", 10000, COLOR_MUSIC_RED},
    {"music/jay_chou_dao_xiang.wav", "稻香", "周杰伦", 223488, COLOR_MUSIC_RED}
};

static unsigned int music_track_indices[] = {0, 1, 2, 3};

static const char *getenv_default(const char *name, const char *fallback)
{
    const char *value = getenv(name);
    return value != NULL && *value != '\0' ? value : fallback;
}

static void apply_voice_command(int command_id);
static void create_lock_screen(void);
static void create_home_screen(void);
static void create_album_screen(void);
static void create_music_screen(void);
static void create_settings_screen(void);
static void security_open_event(lv_event_t *event);
static void show_home(void);
static void show_lock(void);
static void show_settings(void);
static bool show_album(void);
static bool show_music(void);
static void album_navigate(int direction);
static void music_navigate(int direction);
static void music_toggle_playback(void);
static void music_stop_playback(void);
static void update_music_view(void);
static void update_device_ui(void);
static void show_toast(const char *message, uint32_t color);
static void microphone_event(lv_event_t *event);
static void process_device_results(void);
static void update_settings_view(void);
static void evaluate_temperature_automation(void);
static void speak_feedback(const char *text);

static bool set_light_state(bool enabled)
{
    uint32_t sequence;
    if(light_pending_sequence != 0) return false;
    sequence = device_async_set(DEVICE_OUTPUT_LIGHT, enabled ? ON : OFF);
    if(sequence == 0) return false;
    light_previous_state = home_state.light_on;
    light_pending_sequence = sequence;
    home_state.light_on = enabled;
    return true;
}

static bool set_alarm_state(bool enabled)
{
    uint32_t sequence;
    if(alarm_pending_sequence != 0) return false;
    sequence = device_async_set(DEVICE_OUTPUT_ALARM, enabled ? ON : OFF);
    if(sequence == 0) return false;
    alarm_previous_state = home_state.alarm_on;
    alarm_pending_sequence = sequence;
    home_state.alarm_on = enabled;
    return true;
}

#if LV_USE_LINUX_FBDEV
static void lv_linux_disp_init(void)
{
    const char *device = getenv_default("LV_LINUX_FBDEV_DEVICE", "/dev/fb0");
    lv_display_t *display = lv_linux_fbdev_create();
    lv_linux_fbdev_set_file(display, device);
}
#elif LV_USE_LINUX_DRM
static void lv_linux_disp_init(void)
{
    const char *device = getenv_default("LV_LINUX_DRM_CARD", "/dev/dri/card0");
    lv_display_t *display = lv_linux_drm_create();
    lv_linux_drm_set_file(display, device, -1);
}
#elif LV_USE_SDL
static void lv_linux_disp_init(void)
{
    int width = atoi(getenv_default("LV_SDL_VIDEO_WIDTH", "800"));
    int height = atoi(getenv_default("LV_SDL_VIDEO_HEIGHT", "480"));
    lv_sdl_window_create(width, height);
}
#else
#error Unsupported display configuration
#endif

static void lv_linux_input_init(void)
{
#if LV_USE_EVDEV
    const char *device = getenv_default("LV_LINUX_EVDEV_DEVICE", "/dev/input/event6");
    lv_evdev_create(LV_INDEV_TYPE_POINTER, device);
#endif
}

static lv_obj_t *create_screen(uint32_t color)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(screen, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    return screen;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text,
                              const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static lv_obj_t *create_panel(lv_obj_t *parent, int x, int y, int width, int height,
                              uint32_t color, int radius)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, width, height);
    lv_obj_set_style_radius(panel, radius, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    return panel;
}

static void set_circle(lv_obj_t *object)
{
    lv_obj_set_style_radius(object, LV_RADIUS_CIRCLE, 0);
}

static void set_scale_anim(void *object, int32_t value)
{
    lv_obj_set_style_transform_scale_x(object, value, 0);
    lv_obj_set_style_transform_scale_y(object, value, 0);
}

static void animate_card(lv_obj_t *card)
{
    lv_anim_t animation;
    if(card == NULL) return;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, card);
    lv_anim_set_exec_cb(&animation, set_scale_anim);
    lv_anim_set_values(&animation, 256, 266);
    lv_anim_set_duration(&animation, 110);
    lv_anim_set_playback_duration(&animation, 150);
    lv_anim_start(&animation);
}

static void set_x_anim(void *object, int32_t value)
{
    lv_obj_set_x(object, value);
}

static void shake_complete(lv_anim_t *animation)
{
    (void)animation;
    lv_obj_set_x(pin_card, 430);
}

static void shake_pin_card(void)
{
    int32_t x = lv_obj_get_x(pin_card);
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, pin_card);
    lv_anim_set_exec_cb(&animation, set_x_anim);
    lv_anim_set_values(&animation, x - 8, x + 8);
    lv_anim_set_duration(&animation, 60);
    lv_anim_set_playback_duration(&animation, 60);
    lv_anim_set_repeat_count(&animation, 2);
    lv_anim_set_completed_cb(&animation, shake_complete);
    lv_anim_start(&animation);
}

static void format_clock(char *time_buffer, size_t time_size,
                         char *date_buffer, size_t date_size)
{
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if(local == NULL) {
        snprintf(time_buffer, time_size, "--:--");
        snprintf(date_buffer, date_size, "----/--/--");
        return;
    }

    snprintf(time_buffer, time_size, "%02d:%02d", local->tm_hour, local->tm_min);
    snprintf(date_buffer, date_size, "%04d年%02d月%02d日",
             local->tm_year + 1900, local->tm_mon + 1, local->tm_mday);
}

static void refresh_clock(lv_timer_t *timer)
{
    char time_buffer[16];
    char date_buffer[32];
    (void)timer;

    format_clock(time_buffer, sizeof(time_buffer), date_buffer, sizeof(date_buffer));
    if(lock_time_label != NULL) lv_label_set_text(lock_time_label, time_buffer);
    if(lock_date_label != NULL) lv_label_set_text(lock_date_label, date_buffer);
    if(home_time_label != NULL) lv_label_set_text(home_time_label, time_buffer);
}

static void boot_ring_anim(void *object, int32_t value)
{
    set_scale_anim(object, value);
    lv_obj_set_style_border_opa(object, (lv_opa_t)(255 - (value - 256) * 5), 0);
}

static void boot_progress_anim(void *object, int32_t value)
{
    lv_bar_set_value(object, value, LV_ANIM_OFF);
    if(value < 28) lv_label_set_text(boot_status, "正在初始化语音终端...");
    else if(value < 68) lv_label_set_text(boot_status, "正在连接语音与安全服务...");
    else lv_label_set_text(boot_status, "准备就绪");
}

static void boot_complete(lv_anim_t *animation)
{
    (void)animation;
    create_lock_screen();
    lv_screen_load_anim(lock_screen, LV_SCR_LOAD_ANIM_FADE_ON, 450, 0, true);
    splash_screen = NULL;
}

static void create_splash_screen(void)
{
    lv_obj_t *logo;
    lv_obj_t *logo_symbol;
    lv_obj_t *title;
    lv_obj_t *subtitle;
    lv_anim_t animation;

    splash_screen = create_screen(COLOR_BG);
    lv_obj_set_style_bg_grad_color(splash_screen, lv_color_hex(0x14264A), 0);
    lv_obj_set_style_bg_grad_dir(splash_screen, LV_GRAD_DIR_HOR, 0);

    create_panel(splash_screen, 80, 70, 7, 7, COLOR_CYAN, LV_RADIUS_CIRCLE);
    create_panel(splash_screen, 920, 100, 5, 5, COLOR_BLUE, LV_RADIUS_CIRCLE);
    create_panel(splash_screen, 880, 490, 8, 8, COLOR_CYAN, LV_RADIUS_CIRCLE);
    create_panel(splash_screen, 120, 480, 4, 4, COLOR_BLUE, LV_RADIUS_CIRCLE);

    boot_ring = create_panel(splash_screen, 433, 100, 158, 158, COLOR_BG, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(boot_ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(boot_ring, 2, 0);
    lv_obj_set_style_border_color(boot_ring, lv_color_hex(COLOR_CYAN), 0);

    logo = create_panel(splash_screen, 452, 119, 120, 120, COLOR_BLUE, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_grad_color(logo, lv_color_hex(COLOR_CYAN), 0);
    lv_obj_set_style_bg_grad_dir(logo, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_shadow_width(logo, 35, 0);
    lv_obj_set_style_shadow_opa(logo, LV_OPA_40, 0);
    lv_obj_set_style_shadow_color(logo, lv_color_hex(COLOR_CYAN), 0);

    logo_symbol = create_label(logo, LV_SYMBOL_HOME, &lv_font_montserrat_48, COLOR_TEXT);
    lv_obj_center(logo_symbol);

    title = create_label(splash_screen, "灵犀智家", &smart_home_font_22, COLOR_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 290);

    subtitle = create_label(splash_screen, "智能语音终端系统", &smart_home_font_18, COLOR_MUTED);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 335);

    boot_bar = lv_bar_create(splash_screen);
    lv_obj_set_pos(boot_bar, 362, 395);
    lv_obj_set_size(boot_bar, 300, 7);
    lv_bar_set_range(boot_bar, 0, 100);
    lv_obj_set_style_radius(boot_bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(boot_bar, lv_color_hex(COLOR_PANEL), LV_PART_MAIN);
    lv_obj_set_style_bg_color(boot_bar, lv_color_hex(COLOR_CYAN), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(boot_bar, lv_color_hex(COLOR_BLUE), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(boot_bar, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);

    boot_status = create_label(splash_screen, "正在初始化语音终端...",
                               &smart_home_font_18, COLOR_MUTED);
    lv_obj_align(boot_status, LV_ALIGN_TOP_MID, 0, 418);

    lv_anim_init(&animation);
    lv_anim_set_var(&animation, boot_bar);
    lv_anim_set_exec_cb(&animation, boot_progress_anim);
    lv_anim_set_values(&animation, 0, 100);
    lv_anim_set_duration(&animation, 2600);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
    lv_anim_set_completed_cb(&animation, boot_complete);
    lv_anim_start(&animation);

    lv_anim_init(&animation);
    lv_anim_set_var(&animation, boot_ring);
    lv_anim_set_exec_cb(&animation, boot_ring_anim);
    lv_anim_set_values(&animation, 256, 296);
    lv_anim_set_duration(&animation, 900);
    lv_anim_set_playback_duration(&animation, 900);
    lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&animation);

    lv_screen_load(splash_screen);
}

static void refresh_pin_dots(void)
{
    unsigned int index;
    for(index = 0; index < 4; index++) {
        uint32_t color = index < pin_length ? COLOR_CYAN : 0x33405A;
        if(pin_dots[index] == NULL) continue;
        lv_obj_set_style_bg_color(pin_dots[index], lv_color_hex(color), 0);
        lv_obj_set_style_shadow_opa(pin_dots[index],
                                    index < pin_length ? LV_OPA_40 : LV_OPA_TRANSP, 0);
    }
}

static void clear_pin(void)
{
    memset(pin_value, 0, sizeof(pin_value));
    pin_length = 0;
    refresh_pin_dots();
}

static void pin_key_event(lv_event_t *event)
{
    const pin_key_t *key = lv_event_get_user_data(event);

    if(key->value >= 0 && key->value <= 9) {
        if(pin_length < 4) {
            pin_value[pin_length++] = (char)('0' + key->value);
            pin_value[pin_length] = '\0';
            lv_label_set_text(lock_message, "请输入 4 位安全码");
            refresh_pin_dots();
        }
    }
    else if(key->value == -1) {
        if(pin_length > 0) {
            pin_value[--pin_length] = '\0';
            refresh_pin_dots();
        }
    }
    else if(key->value == -2) {
        if(strcmp(pin_value, app_config.pin) == 0) {
            lv_label_set_text(lock_message, "验证成功，欢迎回家");
            show_home();
        }
        else {
            lv_label_set_text(lock_message, "安全码错误，请重试");
            lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_RED), 0);
            shake_pin_card();
            clear_pin();
        }
    }
}

static void create_lock_screen(void)
{
    lv_obj_t *left_glow;
    lv_obj_t *home_icon;
    lv_obj_t *eyebrow;
    lv_obj_t *unlock_title;
    lv_obj_t *pin_hint;
    lv_obj_t *key_button;
    lv_obj_t *key_label;
    unsigned int index;

    if(lock_screen != NULL) return;

    lock_screen = create_screen(COLOR_BG);
    lv_obj_set_style_bg_grad_color(lock_screen, lv_color_hex(0x172B50), 0);
    lv_obj_set_style_bg_grad_dir(lock_screen, LV_GRAD_DIR_HOR, 0);

    left_glow = create_panel(lock_screen, -95, 265, 360, 360, COLOR_BLUE, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(left_glow, LV_OPA_20, 0);

    home_icon = create_label(lock_screen, LV_SYMBOL_HOME, &lv_font_montserrat_28, COLOR_CYAN);
    lv_obj_set_pos(home_icon, 44, 42);
    eyebrow = create_label(lock_screen, "智慧家庭  /  安全访问",
                           &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(eyebrow, 88, 49);

    lock_time_label = create_label(lock_screen, "--:--", &lv_font_montserrat_48, COLOR_TEXT);
    lv_obj_set_pos(lock_time_label, 48, 146);
    lock_date_label = create_label(lock_screen, "----年--月--日",
                                   &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(lock_date_label, 54, 205);

    {
        lv_obj_t *welcome = create_label(lock_screen, "家，正在等待你",
                                         &smart_home_font_18, COLOR_TEXT);
        lv_obj_set_pos(welcome, 54, 272);
    }
    {
        lv_obj_t *description = create_label(lock_screen,
            "输入安全码解锁，也可以说：解锁屏幕", &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(description, 54, 305);
    }
    {
        lv_obj_t *demo = create_panel(lock_screen, 52, 354, 260, 42, COLOR_PANEL, 12);
        lv_obj_t *demo_label = create_label(demo, "密码可在系统设置中修改",
                                             &smart_home_font_18, COLOR_CYAN);
        lv_obj_center(demo_label);
    }
    {
        lv_obj_t *voice_unlock = create_panel(lock_screen, 52, 410, 260, 42, COLOR_PANEL, 14);
        lv_obj_t *voice_unlock_label;
        lv_obj_set_style_border_width(voice_unlock, 1, 0);
        lv_obj_set_style_border_color(voice_unlock, lv_color_hex(COLOR_CYAN), 0);
        lv_obj_add_flag(voice_unlock, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(voice_unlock, microphone_event, LV_EVENT_CLICKED, NULL);
        voice_unlock_label = create_label(voice_unlock,
            LV_SYMBOL_AUDIO "  语音解锁", &smart_home_font_18, COLOR_CYAN);
        lv_obj_center(voice_unlock_label);
    }

    pin_card = create_panel(lock_screen, 600, 100, 322, 376, COLOR_PANEL, 24);
    lv_obj_set_style_shadow_width(pin_card, 42, 0);
    lv_obj_set_style_shadow_opa(pin_card, LV_OPA_30, 0);
    lv_obj_set_style_shadow_color(pin_card, lv_color_hex(0x000000), 0);

    unlock_title = create_label(pin_card, "安全解锁", &smart_home_font_22, COLOR_TEXT);
    lv_obj_set_pos(unlock_title, 28, 24);
    pin_hint = create_label(pin_card, "安全验证", &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(pin_hint, 28, 56);

    for(index = 0; index < 4; index++) {
        pin_dots[index] = create_panel(pin_card, 82 + (int)index * 42, 91,
                                      14, 14, 0x33405A, LV_RADIUS_CIRCLE);
        lv_obj_set_style_shadow_width(pin_dots[index], 12, 0);
        lv_obj_set_style_shadow_color(pin_dots[index], lv_color_hex(COLOR_CYAN), 0);
    }

    lock_message = create_label(pin_card, "请输入 4 位安全码",
                                &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(lock_message, 28, 123);

    for(index = 0; index < sizeof(pin_keys) / sizeof(pin_keys[0]); index++) {
        int column = (int)(index % 3);
        int row = (int)(index / 3);
        key_button = create_panel(pin_card, 26 + column * 92, 157 + row * 50,
                                  82, 42, index == 11 ? COLOR_BLUE : COLOR_CARD, 12);
        lv_obj_add_flag(key_button, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(key_button, pin_key_event, LV_EVENT_CLICKED,
                            (void *)&pin_keys[index]);
        lv_obj_set_style_bg_color(key_button, lv_color_hex(COLOR_CARD_ACTIVE), LV_STATE_PRESSED);
        key_label = create_label(key_button, pin_keys[index].text,
                                 &smart_home_font_18, COLOR_TEXT);
        lv_obj_center(key_label);
    }

    refresh_pin_dots();
    refresh_clock(NULL);
    lv_timer_create(refresh_clock, 1000, NULL);
}

static void settings_set_pin_message(const char *message, uint32_t color)
{
    if(settings_pin_message == NULL) return;
    lv_label_set_text(settings_pin_message, message);
    lv_obj_set_style_text_color(settings_pin_message, lv_color_hex(color), 0);
}

static void settings_refresh_pin_dots(void)
{
    unsigned int index;
    for(index = 0; index < 4; index++) {
        uint32_t color = index < settings_pin_length ? COLOR_CYAN : 0x33405A;
        if(settings_pin_dots[index] == NULL) continue;
        lv_obj_set_style_bg_color(settings_pin_dots[index], lv_color_hex(color), 0);
        lv_obj_set_style_shadow_opa(settings_pin_dots[index],
            index < settings_pin_length ? LV_OPA_40 : LV_OPA_TRANSP, 0);
    }
}

static void settings_clear_pin_input(void)
{
    memset(settings_pin_value, 0, sizeof(settings_pin_value));
    settings_pin_length = 0;
    settings_refresh_pin_dots();
}

static void settings_password_start_event(lv_event_t *event)
{
    (void)event;
    settings_pin_state = SETTINGS_PIN_VERIFY;
    settings_new_pin[0] = '\0';
    settings_clear_pin_input();
    settings_set_pin_message("请输入当前密码", COLOR_CYAN);
}

static void settings_pin_key_event(lv_event_t *event)
{
    const pin_key_t *key = lv_event_get_user_data(event);

    if(settings_pin_state == SETTINGS_PIN_IDLE) {
        settings_set_pin_message("请先点击修改密码", COLOR_GOLD);
        return;
    }
    if(key->value >= 0 && key->value <= 9) {
        if(settings_pin_length < 4) {
            settings_pin_value[settings_pin_length++] = (char)('0' + key->value);
            settings_pin_value[settings_pin_length] = '\0';
            settings_refresh_pin_dots();
        }
        return;
    }
    if(key->value == -1) {
        if(settings_pin_length > 0) {
            settings_pin_value[--settings_pin_length] = '\0';
            settings_refresh_pin_dots();
        }
        return;
    }
    if(settings_pin_length != 4) {
        settings_set_pin_message("请输入完整的 4 位密码", COLOR_RED);
        return;
    }

    if(settings_pin_state == SETTINGS_PIN_VERIFY) {
        if(strcmp(settings_pin_value, app_config.pin) != 0) {
            settings_set_pin_message("当前密码错误，请重试", COLOR_RED);
            settings_clear_pin_input();
            return;
        }
        settings_pin_state = SETTINGS_PIN_NEW;
        settings_clear_pin_input();
        settings_set_pin_message("验证成功，请输入新密码", COLOR_CYAN);
        return;
    }
    if(settings_pin_state == SETTINGS_PIN_NEW) {
        snprintf(settings_new_pin, sizeof(settings_new_pin), "%s", settings_pin_value);
        settings_pin_state = SETTINGS_PIN_CONFIRM;
        settings_clear_pin_input();
        settings_set_pin_message("请再次输入新密码", COLOR_CYAN);
        return;
    }
    if(strcmp(settings_pin_value, settings_new_pin) != 0) {
        settings_pin_state = SETTINGS_PIN_NEW;
        settings_clear_pin_input();
        settings_set_pin_message("两次输入不一致，请重新设置", COLOR_RED);
        return;
    }
    else {
        char previous_pin[sizeof(app_config.pin)];
        snprintf(previous_pin, sizeof(previous_pin), "%s", app_config.pin);
        snprintf(app_config.pin, sizeof(app_config.pin), "%s", settings_new_pin);
        if(app_config_save(&app_config) != 0) {
            snprintf(app_config.pin, sizeof(app_config.pin), "%s", previous_pin);
            settings_set_pin_message("密码保存失败，请检查存储空间", COLOR_RED);
        }
        else {
            settings_pin_state = SETTINGS_PIN_IDLE;
            settings_set_pin_message("密码修改成功", COLOR_GREEN);
            speak_feedback("密码修改成功");
        }
        settings_clear_pin_input();
    }
}

static void settings_automation_event(lv_event_t *event)
{
    int previous = app_config.temperature_automation_enabled;
    (void)event;
    app_config.temperature_automation_enabled = !previous;
    if(app_config_save(&app_config) != 0) {
        app_config.temperature_automation_enabled = previous;
        settings_set_pin_message("自动化设置保存失败", COLOR_RED);
        update_settings_view();
        return;
    }

    if(!app_config.temperature_automation_enabled) {
        temperature_rule_triggered = false;
        if(temperature_rule_alarm_owned && home_state.alarm_on) {
            set_alarm_state(false);
        }
        temperature_rule_alarm_owned = false;
        speak_feedback("高温自动报警已关闭");
    }
    else {
        speak_feedback("高温自动报警已开启");
        evaluate_temperature_automation();
    }
    update_settings_view();
}

static void settings_threshold_event(lv_event_t *event)
{
    const int *direction = lv_event_get_user_data(event);
    int previous = app_config.temperature_threshold_tenths;
    int next = previous + *direction * 5;

    if(next < 200) next = 200;
    if(next > 400) next = 400;
    if(next == previous) return;
    app_config.temperature_threshold_tenths = next;
    if(app_config_save(&app_config) != 0) {
        app_config.temperature_threshold_tenths = previous;
        settings_set_pin_message("温度阈值保存失败", COLOR_RED);
    }
    else {
        evaluate_temperature_automation();
    }
    update_settings_view();
}

static void settings_tts_event(lv_event_t *event)
{
    int previous = app_config.tts_enabled;
    (void)event;
    app_config.tts_enabled = !previous;
    if(app_config_save(&app_config) != 0) {
        app_config.tts_enabled = previous;
        settings_set_pin_message("语音反馈设置保存失败", COLOR_RED);
        update_settings_view();
        return;
    }

    tts_set_enabled(app_config.tts_enabled);
    update_settings_view();
    if(app_config.tts_enabled) speak_feedback("语音反馈已开启");
}

static void settings_back_event(lv_event_t *event)
{
    (void)event;
    show_home();
}

static void settings_open_event(lv_event_t *event)
{
    (void)event;
    show_settings();
}

static void update_settings_view(void)
{
    char buffer[64];
    if(settings_screen == NULL) return;

    if(settings_temperature_label != NULL) {
        snprintf(buffer, sizeof(buffer), "当前模拟温度  %d.%d C",
                 simulated_temperature_tenths / 10,
                 simulated_temperature_tenths % 10);
        lv_label_set_text(settings_temperature_label, buffer);
    }
    if(settings_threshold_label != NULL) {
        snprintf(buffer, sizeof(buffer), "%d.%d C",
                 app_config.temperature_threshold_tenths / 10,
                 app_config.temperature_threshold_tenths % 10);
        lv_label_set_text(settings_threshold_label, buffer);
        lv_obj_center(settings_threshold_label);
    }
    if(settings_automation_label != NULL) {
        lv_label_set_text(settings_automation_label,
            app_config.temperature_automation_enabled
                ? LV_SYMBOL_OK "  高温自动报警已开启"
                : LV_SYMBOL_CLOSE "  高温自动报警已关闭");
        lv_obj_center(settings_automation_label);
        lv_obj_set_style_text_color(settings_automation_label,
            lv_color_hex(app_config.temperature_automation_enabled ? COLOR_GREEN : COLOR_MUTED), 0);
        lv_obj_set_style_border_color(settings_automation_button,
            lv_color_hex(app_config.temperature_automation_enabled ? COLOR_GREEN : COLOR_MUTED), 0);
    }
    if(settings_rule_status_label != NULL) {
        lv_label_set_text(settings_rule_status_label,
            !app_config.temperature_automation_enabled ? "自动化规则已关闭"
            : (temperature_rule_triggered ? "高温规则已触发，报警处理中"
                                          : "等待模拟温度超过设定阈值"));
        lv_obj_set_style_text_color(settings_rule_status_label,
            lv_color_hex(temperature_rule_triggered ? COLOR_RED : COLOR_MUTED), 0);
    }
    if(settings_tts_label != NULL) {
        lv_label_set_text(settings_tts_label,
            app_config.tts_enabled ? LV_SYMBOL_AUDIO "  TTS 语音反馈已开启"
                                   : LV_SYMBOL_AUDIO "  TTS 语音反馈已关闭");
        lv_obj_center(settings_tts_label);
        lv_obj_set_style_text_color(settings_tts_label,
            lv_color_hex(app_config.tts_enabled ? COLOR_CYAN : COLOR_MUTED), 0);
        lv_obj_set_style_border_color(settings_tts_button,
            lv_color_hex(app_config.tts_enabled ? COLOR_CYAN : COLOR_MUTED), 0);
    }
}

static void create_settings_screen(void)
{
    static int threshold_directions[] = {-1, 1};
    lv_obj_t *header;
    lv_obj_t *back_button;
    lv_obj_t *password_card;
    lv_obj_t *automation_card;
    lv_obj_t *password_button;
    lv_obj_t *key_button;
    lv_obj_t *minus_button;
    lv_obj_t *plus_button;
    unsigned int index;

    if(settings_screen != NULL) return;
    settings_screen = create_screen(COLOR_BG);

    header = create_panel(settings_screen, 0, 0, SCREEN_WIDTH, 72, COLOR_PANEL, 0);
    lv_obj_set_style_bg_grad_color(header, lv_color_hex(0x182A4B), 0);
    lv_obj_set_style_bg_grad_dir(header, LV_GRAD_DIR_HOR, 0);
    back_button = create_panel(header, 16, 15, 88, 42, COLOR_CARD, 12);
    lv_obj_add_flag(back_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back_button, settings_back_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *label = create_label(back_button, LV_SYMBOL_LEFT "  返回",
                                       &smart_home_font_18, COLOR_CYAN);
        lv_obj_center(label);
    }
    {
        lv_obj_t *title = create_label(header, LV_SYMBOL_SETTINGS "  系统设置",
                                       &smart_home_font_22, COLOR_TEXT);
        lv_obj_set_pos(title, 128, 13);
        lv_obj_t *subtitle = create_label(header, "安全与自动化",
                                          &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(subtitle, 130, 42);
    }

    password_card = create_panel(settings_screen, 16, 88, 370, 376, COLOR_PANEL, 20);
    {
        lv_obj_t *title = create_label(password_card, "安全密码",
                                       &smart_home_font_22, COLOR_TEXT);
        lv_obj_set_pos(title, 20, 16);
    }
    password_button = create_panel(password_card, 218, 12, 132, 40, 0x20334E, 12);
    lv_obj_set_style_border_width(password_button, 1, 0);
    lv_obj_set_style_border_color(password_button, lv_color_hex(COLOR_CYAN), 0);
    lv_obj_add_flag(password_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(password_button, settings_password_start_event,
                        LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *label = create_label(password_button, "修改密码",
                                       &smart_home_font_18, COLOR_CYAN);
        lv_obj_center(label);
    }
    settings_pin_message = create_label(password_card, "点击修改密码开始验证",
                                        &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(settings_pin_message, 20, 61);

    for(index = 0; index < 4; index++) {
        settings_pin_dots[index] = create_panel(password_card,
            102 + (int)index * 42, 94, 14, 14, 0x33405A, LV_RADIUS_CIRCLE);
        lv_obj_set_style_shadow_width(settings_pin_dots[index], 12, 0);
        lv_obj_set_style_shadow_color(settings_pin_dots[index], lv_color_hex(COLOR_CYAN), 0);
    }
    for(index = 0; index < sizeof(pin_keys) / sizeof(pin_keys[0]); index++) {
        int column = (int)(index % 3);
        int row = (int)(index / 3);
        key_button = create_panel(password_card, 37 + column * 98, 130 + row * 54,
                                  86, 44, index == 11 ? COLOR_BLUE : COLOR_CARD, 12);
        lv_obj_add_flag(key_button, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(key_button, settings_pin_key_event, LV_EVENT_CLICKED,
                            (void *)&pin_keys[index]);
        lv_obj_set_style_bg_color(key_button, lv_color_hex(COLOR_CARD_ACTIVE), LV_STATE_PRESSED);
        {
            lv_obj_t *label = create_label(key_button, pin_keys[index].text,
                                           &smart_home_font_18, COLOR_TEXT);
            lv_obj_center(label);
        }
    }

    automation_card = create_panel(settings_screen, 402, 88, 382, 376, COLOR_PANEL, 20);
    {
        lv_obj_t *title = create_label(automation_card, "自动化规则",
                                       &smart_home_font_22, COLOR_TEXT);
        lv_obj_set_pos(title, 20, 16);
    }
    settings_temperature_label = create_label(automation_card, "当前模拟温度  23.5 C",
                                              &smart_home_font_18, COLOR_GOLD);
    lv_obj_set_pos(settings_temperature_label, 20, 54);

    settings_automation_button = create_panel(automation_card, 20, 86, 342, 54,
                                              0x17243A, 14);
    lv_obj_set_style_border_width(settings_automation_button, 1, 0);
    lv_obj_add_flag(settings_automation_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(settings_automation_button, settings_automation_event,
                        LV_EVENT_CLICKED, NULL);
    settings_automation_label = create_label(settings_automation_button,
        "高温自动报警已开启", &smart_home_font_18, COLOR_GREEN);
    lv_obj_center(settings_automation_label);

    {
        lv_obj_t *caption = create_label(automation_card, "报警温度阈值",
                                         &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(caption, 20, 158);
    }
    minus_button = create_panel(automation_card, 20, 194, 70, 46, COLOR_CARD, 12);
    lv_obj_add_flag(minus_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(minus_button, settings_threshold_event, LV_EVENT_CLICKED,
                        &threshold_directions[0]);
    {
        lv_obj_t *label = create_label(minus_button, LV_SYMBOL_MINUS,
                                       &lv_font_montserrat_18, COLOR_CYAN);
        lv_obj_center(label);
    }
    {
        lv_obj_t *threshold_panel = create_panel(automation_card, 104, 194, 174, 46,
                                                 0x17243A, 12);
        settings_threshold_label = create_label(threshold_panel, "28.0 C",
                                                &lv_font_montserrat_18, COLOR_TEXT);
        lv_obj_center(settings_threshold_label);
    }
    plus_button = create_panel(automation_card, 292, 194, 70, 46, COLOR_CARD, 12);
    lv_obj_add_flag(plus_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(plus_button, settings_threshold_event, LV_EVENT_CLICKED,
                        &threshold_directions[1]);
    {
        lv_obj_t *label = create_label(plus_button, LV_SYMBOL_PLUS,
                                       &lv_font_montserrat_18, COLOR_CYAN);
        lv_obj_center(label);
    }

    settings_rule_status_label = create_label(automation_card,
        "等待模拟温度超过设定阈值", &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(settings_rule_status_label, 20, 258);
    lv_obj_set_width(settings_rule_status_label, 342);
    lv_obj_set_style_text_align(settings_rule_status_label, LV_TEXT_ALIGN_CENTER, 0);

    settings_tts_button = create_panel(automation_card, 20, 306, 342, 52,
                                       0x17243A, 14);
    lv_obj_set_style_border_width(settings_tts_button, 1, 0);
    lv_obj_add_flag(settings_tts_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(settings_tts_button, settings_tts_event, LV_EVENT_CLICKED, NULL);
    settings_tts_label = create_label(settings_tts_button,
        LV_SYMBOL_AUDIO "  TTS 语音反馈已开启", &smart_home_font_18, COLOR_CYAN);
    lv_obj_center(settings_tts_label);

    settings_pin_state = SETTINGS_PIN_IDLE;
    settings_clear_pin_input();
    update_settings_view();
}

static void toast_hide(lv_timer_t *timer)
{
    (void)timer;
    if(toast_panel != NULL) lv_obj_add_flag(toast_panel, LV_OBJ_FLAG_HIDDEN);
    toast_timer = NULL;
}

static void show_toast(const char *message, uint32_t color)
{
    if(toast_panel == NULL || toast_label == NULL) return;

    if(toast_timer != NULL) {
        lv_timer_delete(toast_timer);
        toast_timer = NULL;
    }

    lv_label_set_text(toast_label, message);
    lv_obj_set_style_border_color(toast_panel, lv_color_hex(color), 0);
    lv_obj_remove_flag(toast_panel, LV_OBJ_FLAG_HIDDEN);
    toast_timer = lv_timer_create(toast_hide, 2600, NULL);
    lv_timer_set_repeat_count(toast_timer, 1);
}

static void speak_feedback(const char *text)
{
    bool paused_music = false;
    if(!app_config.tts_enabled || text == NULL || *text == '\0') return;

    if(audio_player_get_state() == AUDIO_PLAYER_PLAYING) {
        paused_music = audio_player_pause() == 0;
    }
    if(tts_speak(text) == 0) {
        if(paused_music) music_paused_for_tts = true;
    }
    else if(paused_music) {
        audio_player_resume();
    }
}

static void evaluate_temperature_automation(void)
{
    int reset_temperature = app_config.temperature_threshold_tenths - 15;

    if(!app_config.temperature_automation_enabled) {
        update_settings_view();
        return;
    }
    if(!temperature_rule_triggered &&
       simulated_temperature_tenths >= app_config.temperature_threshold_tenths) {
        bool alarm_was_active = home_state.alarm_on;
        bool success = alarm_was_active || set_alarm_state(true);
        if(!success) {
            update_settings_view();
            return;
        }

        temperature_rule_triggered = true;
        temperature_rule_alarm_owned = !alarm_was_active;
        update_device_ui();
        show_toast("自动化：温度过高，已开启报警", COLOR_RED);
        speak_feedback("检测到温度过高，已自动开启报警");
    }
    else if(temperature_rule_triggered && simulated_temperature_tenths <= reset_temperature) {
        bool should_close_alarm = temperature_rule_alarm_owned && home_state.alarm_on;
        temperature_rule_triggered = false;
        temperature_rule_alarm_owned = false;
        if(should_close_alarm) set_alarm_state(false);
        update_device_ui();
        show_toast(should_close_alarm ? "自动化：温度恢复正常，报警已解除"
                                     : "自动化：温度已恢复正常",
                   COLOR_GREEN);
        speak_feedback(should_close_alarm ? "温度已恢复正常，报警已解除"
                                          : "温度已恢复正常");
    }
    update_settings_view();
}

static device_ui_t create_device_card(lv_obj_t *parent, int x,
                                      const char *title, const char *subtitle,
                                      const char *symbol, uint32_t accent,
                                      device_kind_t kind)
{
    device_ui_t ui;
    lv_obj_t *accent_line;

    memset(&ui, 0, sizeof(ui));
    ui.accent = accent;
    ui.card = create_panel(parent, x, 184, 190, 242, COLOR_CARD, 20);
    lv_obj_set_style_shadow_width(ui.card, 24, 0);
    lv_obj_set_style_shadow_opa(ui.card, LV_OPA_20, 0);
    lv_obj_set_style_shadow_color(ui.card, lv_color_hex(0x000000), 0);

    accent_line = create_panel(ui.card, 16, 14, 34, 4, accent, LV_RADIUS_CIRCLE);
    (void)accent_line;

    {
        lv_obj_t *title_label = create_label(ui.card, title, &smart_home_font_22, COLOR_TEXT);
        lv_obj_set_pos(title_label, 16, 28);
    }
    {
        lv_obj_t *subtitle_label = create_label(ui.card, subtitle,
                                                &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(subtitle_label, 16, 56);
    }

    ui.icon_bg = create_panel(ui.card, 16, 86, 62, 62, 0x293650, LV_RADIUS_CIRCLE);
    ui.icon = create_label(ui.icon_bg, symbol, &lv_font_montserrat_28, COLOR_MUTED);
    lv_obj_center(ui.icon);

    ui.state = create_label(ui.card, "已关闭", &smart_home_font_18, COLOR_TEXT);
    lv_obj_set_pos(ui.state, 94, 91);
    ui.detail = create_label(ui.card, "待机", &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(ui.detail, 94, 119);

    ui.button = create_panel(ui.card, 16, 174, 158, 48, 0x26334D, 13);
    lv_obj_add_flag(ui.button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(ui.button, lv_color_hex(0x32425F), LV_STATE_PRESSED);
    lv_obj_set_style_opa(ui.button, LV_OPA_50, LV_STATE_DISABLED);
    ui.button_text = create_label(ui.button, "打开", &smart_home_font_18, COLOR_TEXT);
    lv_obj_center(ui.button_text);

    (void)kind;
    return ui;
}

static void update_one_device(device_ui_t *ui, bool active,
                              const char *active_state, const char *inactive_state,
                              const char *active_detail, const char *inactive_detail,
                              const char *active_button, const char *inactive_button)
{
    uint32_t color = active ? ui->accent : 0x293650;
    lv_obj_set_style_bg_color(ui->icon_bg, lv_color_hex(color), 0);
    lv_obj_set_style_text_color(ui->icon,
                                lv_color_hex(active ? COLOR_TEXT : COLOR_MUTED), 0);
    lv_obj_set_style_shadow_width(ui->icon_bg, active ? 22 : 0, 0);
    lv_obj_set_style_shadow_opa(ui->icon_bg, active ? LV_OPA_30 : LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_color(ui->icon_bg, lv_color_hex(ui->accent), 0);
    lv_label_set_text(ui->state, active ? active_state : inactive_state);
    lv_obj_set_style_text_color(ui->state,
                                lv_color_hex(active ? ui->accent : COLOR_TEXT), 0);
    lv_label_set_text(ui->detail, active ? active_detail : inactive_detail);
    lv_obj_set_style_bg_color(ui->button,
                              lv_color_hex(active ? ui->accent : 0x26334D), 0);
    lv_label_set_text(ui->button_text, active ? active_button : inactive_button);
    lv_obj_set_style_shadow_color(ui->card, lv_color_hex(ui->accent), 0);
    lv_obj_set_style_shadow_opa(ui->card, active ? LV_OPA_20 : LV_OPA_10, 0);
}

static void update_device_ui(void)
{
    if(home_screen == NULL) return;

    update_one_device(&light_ui, home_state.light_on,
                      "已开启", "已关闭", "灯光已开启", "灯光已关闭",
                      "关闭灯光", "打开灯光");
    update_one_device(&curtain_ui, home_state.curtain_open,
                      "已打开", "已关闭", "窗帘已打开", "窗帘已关闭",
                      "关闭窗帘", "打开窗帘");
    update_one_device(&alarm_ui, home_state.alarm_on,
                      "警戒中", "安全", "报警防护中", "报警已关闭",
                      "关闭报警", "开启报警");

    if(light_pending_sequence != 0) {
        lv_label_set_text(light_ui.detail, "设备执行中...");
        lv_label_set_text(light_ui.button_text, "请稍候");
        lv_obj_add_state(light_ui.button, LV_STATE_DISABLED);
    }
    else {
        lv_obj_remove_state(light_ui.button, LV_STATE_DISABLED);
    }

    if(alarm_pending_sequence != 0) {
        lv_label_set_text(alarm_ui.detail, "设备执行中...");
        lv_label_set_text(alarm_ui.button_text, "请稍候");
        lv_obj_add_state(alarm_ui.button, LV_STATE_DISABLED);
    }
    else {
        lv_obj_remove_state(alarm_ui.button, LV_STATE_DISABLED);
    }

    if(security_summary != NULL) {
        lv_label_set_text(security_summary,
                          home_state.alarm_on ? "报警警戒" : "全屋安全");
        lv_obj_set_style_text_color(security_summary,
            lv_color_hex(home_state.alarm_on ? COLOR_RED : COLOR_GREEN), 0);
    }
}

static void process_device_results(void)
{
    device_async_result_t result;
    while(device_async_poll(&result)) {
        if(result.output == DEVICE_OUTPUT_LIGHT &&
           result.sequence == light_pending_sequence) {
            if(result.status < 0) {
                home_state.light_on = light_previous_state;
                show_toast("灯光硬件执行失败，请检查设备节点", COLOR_RED);
            }
            light_pending_sequence = 0;
            update_device_ui();
        }
        else if(result.output == DEVICE_OUTPUT_ALARM &&
                result.sequence == alarm_pending_sequence) {
            if(result.status < 0) {
                home_state.alarm_on = alarm_previous_state;
                if(temperature_rule_alarm_owned) {
                    temperature_rule_triggered = false;
                    temperature_rule_alarm_owned = false;
                }
                show_toast("报警硬件执行失败，请检查蜂鸣器节点", COLOR_RED);
            }
            alarm_pending_sequence = 0;
            update_device_ui();
            update_settings_view();
        }
    }
}

static void mark_alarm_manual_override(bool enabled)
{
    temperature_rule_alarm_owned = false;
    if(!enabled) temperature_rule_triggered = false;
    update_settings_view();
}

static void apply_scene(scene_kind_t scene, bool notify)
{
    const char *message = "场景已更新";
    uint32_t color = COLOR_CYAN;
    bool desired_light = home_state.light_on;
    bool desired_curtain = home_state.curtain_open;
    bool desired_alarm = home_state.alarm_on;
    bool light_ok;
    bool alarm_ok;

    switch(scene) {
        case SCENE_HOME:
            desired_light = true;
            desired_curtain = true;
            desired_alarm = false;
            message = "回家模式：灯光与窗帘已打开";
            color = COLOR_GREEN;
            break;
        case SCENE_AWAY:
            desired_light = false;
            desired_curtain = false;
            desired_alarm = true;
            message = "离家模式：设备关闭，报警已开启";
            color = COLOR_RED;
            break;
        case SCENE_MORNING:
            desired_light = true;
            desired_curtain = true;
            desired_alarm = false;
            message = "早安模式：窗帘打开，灯光已开启";
            color = COLOR_GOLD;
            break;
        case SCENE_NIGHT:
            desired_light = false;
            desired_curtain = false;
            desired_alarm = true;
            message = "晚安模式：全屋已进入防护状态";
            color = COLOR_BLUE;
            break;
    }

    light_ok = set_light_state(desired_light);
    alarm_ok = set_alarm_state(desired_alarm);
    if(alarm_ok) mark_alarm_manual_override(desired_alarm);
    home_state.curtain_open = desired_curtain;
    if(!light_ok || !alarm_ok) {
        message = "场景仅部分执行：请检查灯光或蜂鸣器设备";
        color = COLOR_RED;
    }

    update_device_ui();
    animate_card(light_ui.card);
    animate_card(curtain_ui.card);
    animate_card(alarm_ui.card);
    if(notify) show_toast(message, color);
}

static void device_button_event(lv_event_t *event)
{
    const device_kind_t *kind = lv_event_get_user_data(event);
    switch(*kind) {
        case DEVICE_LIGHT: {
            bool desired = !home_state.light_on;
            bool success = set_light_state(desired);
            animate_card(light_ui.card);
            show_toast(success ? (desired ? "灯光打开指令已发送" : "灯光关闭指令已发送")
                               : "灯光设备调用失败，请检查 LED 驱动",
                       success ? COLOR_GOLD : COLOR_RED);
            break;
        }
        case DEVICE_CURTAIN:
            home_state.curtain_open = !home_state.curtain_open;
            animate_card(curtain_ui.card);
            show_toast(home_state.curtain_open ? "窗帘正在打开" : "窗帘正在关闭",
                       COLOR_CYAN);
            break;
        case DEVICE_ALARM: {
            bool desired = !home_state.alarm_on;
            bool success = set_alarm_state(desired);
            if(success) mark_alarm_manual_override(desired);
            animate_card(alarm_ui.card);
            show_toast(success ? (desired ? "报警开启指令已发送" : "报警关闭指令已发送")
                               : "报警设备调用失败，请检查蜂鸣器驱动",
                       success ? (desired ? COLOR_RED : COLOR_GREEN) : COLOR_RED);
            break;
        }
    }
    update_device_ui();
}

static void scene_button_event(lv_event_t *event)
{
    const scene_button_t *scene = lv_event_get_user_data(event);
    apply_scene(scene->scene, true);
}

static void microphone_event(lv_event_t *event)
{
    voice_client_state_t state = voice_client_get_state();
    bool album_active = album_screen != NULL && lv_screen_active() == album_screen;
    bool music_active = music_screen != NULL && lv_screen_active() == music_screen;
    (void)event;

    if(state == VOICE_CLIENT_RECORDING || state == VOICE_CLIENT_PROCESSING) {
        if(music_active && music_voice_label != NULL) {
            lv_label_set_text(music_voice_label,
                              state == VOICE_CLIENT_RECORDING
                                  ? LV_SYMBOL_AUDIO "  正在聆听"
                                  : LV_SYMBOL_REFRESH "  正在识别");
        }
        else if(album_active && album_subtitle_label != NULL) {
            lv_label_set_text(album_subtitle_label, "语音助手正在处理，请稍候");
        }
        else {
            show_toast("语音助手正在处理，请稍候", COLOR_BLUE);
        }
        return;
    }

    if(music_active && state == VOICE_CLIENT_READY &&
       audio_player_get_state() == AUDIO_PLAYER_PLAYING) {
        if(audio_player_pause() == 0) {
            music_paused_for_voice = true;
            update_music_view();
        }
    }
    voice_client_request_recording();
    if(music_active && music_voice_label != NULL) {
        lv_label_set_text(music_voice_label,
                          state == VOICE_CLIENT_READY
                              ? LV_SYMBOL_AUDIO "  请说音乐指令"
                              : LV_SYMBOL_AUDIO "  语音连接中");
        return;
    }
    if(album_active && album_subtitle_label != NULL) {
        lv_label_set_text(album_subtitle_label,
                          state == VOICE_CLIENT_READY
                              ? "请说：上一张或下一张"
                              : "语音服务连接中，连接后开始聆听");
        return;
    }
    if(lock_screen != NULL && lv_screen_active() == lock_screen && lock_message != NULL) {
        lv_label_set_text(lock_message,
                          state == VOICE_CLIENT_READY ? "请说：解锁屏幕" : "语音服务连接中...");
    }
    show_toast(state == VOICE_CLIENT_READY ? "请说出控制指令（录音 4 秒）"
                                           : "服务连接中，指令将在连接后执行",
               COLOR_CYAN);
}

static void lock_button_event(lv_event_t *event)
{
    (void)event;
    show_lock();
}

static void security_open_event(lv_event_t *event)
{
    (void)event;
    integration_enter_security();
}

static lv_obj_t *create_sensor_chip(lv_obj_t *parent, int x,
                                    const char *symbol, const char *caption,
                                    const char *value, lv_obj_t **value_label,
                                    uint32_t color)
{
    lv_obj_t *chip = create_panel(parent, x, 91, 139, 72, COLOR_PANEL, 16);
    lv_obj_t *symbol_label = create_label(chip, symbol, &lv_font_montserrat_18, color);
    lv_obj_set_pos(symbol_label, 14, 14);
    {
        lv_obj_t *caption_label = create_label(chip, caption,
                                               &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(caption_label, 42, 10);
    }
    *value_label = create_label(chip, value, &lv_font_montserrat_18, COLOR_TEXT);
    lv_obj_set_pos(*value_label, 42, 36);
    return chip;
}

static void sensor_tick(lv_timer_t *timer)
{
    static const int temperature_pattern[] = {
        235, 238, 242, 247, 253, 271, 286, 302, 294, 276, 258, 244
    };
    static const unsigned int humidity_pattern[] = {
        50, 51, 52, 53, 55, 57, 59, 61, 60, 58, 55, 52
    };
    static unsigned int tick;
    char buffer[24];
    (void)timer;
    tick = (tick + 1U) %
           (unsigned int)(sizeof(temperature_pattern) / sizeof(temperature_pattern[0]));
    simulated_temperature_tenths = temperature_pattern[tick];
    snprintf(buffer, sizeof(buffer), "%d.%d C",
             simulated_temperature_tenths / 10,
             simulated_temperature_tenths % 10);
    lv_label_set_text(sensor_temperature, buffer);
    snprintf(buffer, sizeof(buffer), "%u %%", humidity_pattern[tick]);
    lv_label_set_text(sensor_humidity, buffer);
    snprintf(buffer, sizeof(buffer), "1.%u kW", 1 + tick % 5U);
    lv_label_set_text(sensor_energy, buffer);
    evaluate_temperature_automation();
}

static void alarm_blink(lv_timer_t *timer)
{
    static bool dimmed;
    (void)timer;
    if(home_screen == NULL || alarm_ui.icon == NULL) return;
    dimmed = !dimmed;
    lv_obj_set_style_opa(alarm_ui.icon,
                         home_state.alarm_on && dimmed ? LV_OPA_40 : LV_OPA_COVER, 0);
}

static const char *voice_state_text(voice_client_state_t state, uint32_t *color)
{
    *color = COLOR_MUTED;
    if(state == VOICE_CLIENT_READY) {
        *color = COLOR_GREEN;
        return LV_SYMBOL_AUDIO "  语音就绪";
    }
    if(state == VOICE_CLIENT_RECORDING) {
        *color = COLOR_CYAN;
        return LV_SYMBOL_AUDIO "  正在聆听";
    }
    if(state == VOICE_CLIENT_PROCESSING) {
        *color = COLOR_BLUE;
        return LV_SYMBOL_REFRESH "  正在识别";
    }
    return LV_SYMBOL_AUDIO "  语音离线";
}

static void voice_status_tick(lv_timer_t *timer)
{
    voice_client_state_t state = voice_client_get_state();
    uint32_t color;
    const char *text = voice_state_text(state, &color);
    (void)timer;

    if(!tts_is_busy() &&
       (music_paused_for_tts ||
        (state == VOICE_CLIENT_READY && music_paused_for_voice))) {
        if(audio_player_get_state() == AUDIO_PLAYER_PAUSED) {
            audio_player_resume();
        }
        music_paused_for_voice = false;
        music_paused_for_tts = false;
        update_music_view();
    }

    if((int)state != last_voice_state) {
        if(home_screen != NULL) {
            lv_label_set_text(voice_label, text);
            lv_obj_set_style_text_color(voice_label, lv_color_hex(color), 0);
            lv_obj_set_style_border_color(voice_pill, lv_color_hex(color), 0);
        }
        if(album_screen != NULL) {
            lv_label_set_text(album_voice_label, text);
            lv_obj_set_style_text_color(album_voice_label, lv_color_hex(color), 0);
            lv_obj_set_style_border_color(album_voice_pill, lv_color_hex(color), 0);
        }
        if(music_screen != NULL) {
            lv_label_set_text(music_voice_label, text);
            lv_obj_set_style_text_color(music_voice_label, lv_color_hex(color), 0);
            lv_obj_set_style_border_color(music_voice_pill, lv_color_hex(color), 0);
        }
        last_voice_state = (int)state;
    }
}

static void update_album_view(void)
{
    const album_item_t *item;
    char counter[16];

    if(album_image == NULL) return;
    item = &album_items[album_index];
    snprintf(counter, sizeof(counter), "%u / %u", album_index + 1U,
             (unsigned int)(sizeof(album_items) / sizeof(album_items[0])));
    lv_label_set_text(album_counter_label, counter);

    if(access(item->path + 2, R_OK) != 0) {
        lv_label_set_text(album_title_label, "图片加载失败");
        lv_label_set_text(album_subtitle_label, "请检查运行目录下的 pic 文件夹");
        return;
    }

    lv_image_set_src(album_image, item->path);
    lv_label_set_text(album_title_label, item->title);
    lv_label_set_text(album_subtitle_label, item->subtitle);
}

static void album_navigate(int direction)
{
    unsigned int count = (unsigned int)(sizeof(album_items) / sizeof(album_items[0]));

    if(!show_album()) return;
    if(direction > 0) album_index = (album_index + 1U) % count;
    else album_index = (album_index + count - 1U) % count;
    update_album_view();
}

static void album_previous_event(lv_event_t *event)
{
    (void)event;
    album_navigate(-1);
}

static void album_next_event(lv_event_t *event)
{
    (void)event;
    album_navigate(1);
}

static void album_back_event(lv_event_t *event)
{
    (void)event;
    show_home();
}

static void album_open_event(lv_event_t *event)
{
    (void)event;
    show_album();
}

static void album_gesture_event(lv_event_t *event)
{
    lv_indev_t *indev = lv_indev_active();
    lv_dir_t direction;
    (void)event;

    if(indev == NULL) return;
    direction = lv_indev_get_gesture_dir(indev);
    if(direction == LV_DIR_LEFT) album_navigate(1);
    else if(direction == LV_DIR_RIGHT) album_navigate(-1);
}

static lv_obj_t *create_album_button(lv_obj_t *parent, int x, int y,
                                     int width, const char *text,
                                     lv_event_cb_t callback)
{
    lv_obj_t *button = create_panel(parent, x, y, width, 52, 0x15243A, 16);
    lv_obj_t *label;

    lv_obj_set_style_bg_opa(button, LV_OPA_80, 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x6D7F9E), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_BLUE), LV_STATE_PRESSED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    label = create_label(button, text, &smart_home_font_18, COLOR_TEXT);
    lv_obj_center(label);
    return button;
}

static void create_album_screen(void)
{
    lv_obj_t *top_bar;
    lv_obj_t *bottom_bar;
    lv_obj_t *back_button;
    lv_obj_t *back_label;
    lv_obj_t *page_title;
    voice_client_state_t voice_state;
    uint32_t voice_color;

    if(album_screen != NULL) return;

    album_screen = create_screen(COLOR_BG);

    album_image = lv_image_create(album_screen);
    lv_obj_set_pos(album_image, 0, 0);
    lv_obj_set_size(album_image, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_image_set_inner_align(album_image, LV_IMAGE_ALIGN_CENTER);
    lv_obj_add_flag(album_image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(album_image, album_gesture_event, LV_EVENT_GESTURE, NULL);

    top_bar = create_panel(album_screen, 0, 0, SCREEN_WIDTH, 66, 0x07101E, 0);
    lv_obj_set_style_bg_opa(top_bar, LV_OPA_80, 0);
    bottom_bar = create_panel(album_screen, 0, 512, SCREEN_WIDTH, 88, 0x07101E, 0);
    lv_obj_set_style_bg_opa(bottom_bar, LV_OPA_80, 0);

    back_button = create_panel(top_bar, 16, 12, 104, 42, 0x1B2C45, 14);
    lv_obj_add_flag(back_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(back_button, lv_color_hex(COLOR_BLUE), LV_STATE_PRESSED);
    lv_obj_add_event_cb(back_button, album_back_event, LV_EVENT_CLICKED, NULL);
    back_label = create_label(back_button, LV_SYMBOL_LEFT "  返回",
                              &smart_home_font_18, COLOR_TEXT);
    lv_obj_center(back_label);

    page_title = create_label(top_bar, LV_SYMBOL_IMAGE "  家庭相册",
                              &smart_home_font_22, COLOR_TEXT);
    lv_obj_set_pos(page_title, 142, 20);

    voice_state = voice_client_get_state();
    album_voice_pill = create_panel(top_bar, 680, 12, 188, 42, 0x17243A, 21);
    lv_obj_set_style_border_width(album_voice_pill, 1, 0);
    album_voice_label = create_label(album_voice_pill,
                                     voice_state_text(voice_state, &voice_color),
                                     &smart_home_font_18, voice_color);
    lv_obj_set_style_border_color(album_voice_pill, lv_color_hex(voice_color), 0);
    lv_obj_set_style_bg_color(album_voice_pill, lv_color_hex(0x243B59), LV_STATE_PRESSED);
    lv_obj_add_flag(album_voice_pill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(album_voice_pill, microphone_event, LV_EVENT_CLICKED, NULL);
    lv_obj_center(album_voice_label);

    album_counter_label = create_label(top_bar, "1 / 4",
                                       &lv_font_montserrat_18, COLOR_TEXT);
    lv_obj_set_pos(album_counter_label, 920, 23);

    album_title_label = create_label(bottom_bar, "家庭相册",
                                     &smart_home_font_22, COLOR_TEXT);
    lv_obj_set_pos(album_title_label, 24, 12);
    album_subtitle_label = create_label(bottom_bar, "滑动屏幕或使用语音切换",
                                        &smart_home_font_18, 0xC3CEE2);
    lv_obj_set_pos(album_subtitle_label, 25, 48);

    create_album_button(bottom_bar, 720, 18, 118,
                        LV_SYMBOL_PREV "  上一张", album_previous_event);
    create_album_button(bottom_bar, 860, 18, 128,
                        "下一张  " LV_SYMBOL_NEXT, album_next_event);

    update_album_view();
}

static bool show_album(void)
{
    lv_obj_t *active = lv_screen_active();

    if(active == splash_screen || active == lock_screen) {
        if(lock_message != NULL) {
            lv_label_set_text(lock_message, "请先完成安全解锁，再打开相册");
            lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_GOLD), 0);
        }
        return false;
    }

    create_album_screen();
    if(lv_screen_active() != album_screen) {
        lv_screen_load_anim(album_screen, LV_SCR_LOAD_ANIM_FADE_ON, 220, 0, false);
    }
    return true;
}

static void format_music_time(char *buffer, size_t size, uint32_t milliseconds)
{
    unsigned int seconds = milliseconds / 1000U;
    snprintf(buffer, size, "%02u:%02u", seconds / 60U, seconds % 60U);
}

static void update_music_view(void)
{
    const music_item_t *item;
    audio_player_state_t state;
    char current_time[12];
    char total_time[12];
    char time_text[32];
    char counter[24];
    unsigned int index;
    int32_t progress_value;

    if(music_screen == NULL) return;
    item = &music_items[music_index];
    state = audio_player_get_state();
    snprintf(counter, sizeof(counter), "歌曲  %u / %u", music_index + 1U,
             (unsigned int)(sizeof(music_items) / sizeof(music_items[0])));
    lv_label_set_text(music_counter_label, counter);
    lv_label_set_text(music_title_label, item->title);
    lv_label_set_text(music_subtitle_label, item->subtitle);

    if(music_position_ms > item->duration_ms) music_position_ms = item->duration_ms;
    progress_value = item->duration_ms == 0 ? 0 :
        (int32_t)((music_position_ms * 1000U) / item->duration_ms);
    lv_bar_set_value(music_progress, progress_value, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(music_progress, lv_color_hex(item->accent),
                              LV_PART_INDICATOR);

    format_music_time(current_time, sizeof(current_time), music_position_ms);
    format_music_time(total_time, sizeof(total_time), item->duration_ms);
    snprintf(time_text, sizeof(time_text), "%s  /  %s", current_time, total_time);
    lv_label_set_text(music_time_label, time_text);

    if(state == AUDIO_PLAYER_PLAYING) {
        lv_label_set_text(music_play_label, LV_SYMBOL_PAUSE "  暂停");
        lv_label_set_text(music_status_label, "正在播放");
        lv_obj_set_style_text_color(music_status_label, lv_color_hex(COLOR_MUSIC_RED), 0);
    }
    else if(state == AUDIO_PLAYER_PAUSED) {
        lv_label_set_text(music_play_label, LV_SYMBOL_PLAY "  继续");
        lv_label_set_text(music_status_label, "播放已暂停");
        lv_obj_set_style_text_color(music_status_label, lv_color_hex(COLOR_GOLD), 0);
    }
    else if(state == AUDIO_PLAYER_ERROR) {
        lv_label_set_text(music_play_label, LV_SYMBOL_PLAY "  重试");
        lv_label_set_text(music_status_label, "暂时无法播放");
        lv_obj_set_style_text_color(music_status_label, lv_color_hex(COLOR_MUTED), 0);
    }
    else {
        lv_label_set_text(music_play_label, LV_SYMBOL_PLAY "  播放");
        lv_label_set_text(music_status_label, "准备播放");
        lv_obj_set_style_text_color(music_status_label, lv_color_hex(COLOR_MUTED), 0);
    }

    for(index = 0; index < sizeof(music_track_cards) / sizeof(music_track_cards[0]); index++) {
        bool active = index == music_index;
        lv_obj_set_style_bg_color(music_track_cards[index],
                                  lv_color_hex(active ? 0x32191F : 0x171316), 0);
        lv_obj_set_style_border_width(music_track_cards[index], active ? 2 : 1, 0);
        lv_obj_set_style_border_color(music_track_cards[index],
                                      lv_color_hex(active ? COLOR_MUSIC_RED : 0x2F272D), 0);
    }
}

static int music_start_current(void)
{
    music_position_ms = 0;
    music_last_tick = lv_tick_get();
    if(audio_player_play(music_items[music_index].path) != 0) {
        fprintf(stderr, "audio: %s\n", audio_player_get_error());
        update_music_view();
        return -1;
    }
    update_music_view();
    return 0;
}

static void music_toggle_playback(void)
{
    audio_player_state_t state = audio_player_get_state();
    music_paused_for_voice = false;

    if(state == AUDIO_PLAYER_PLAYING) {
        if(audio_player_pause() != 0) {
            fprintf(stderr, "audio: %s\n", audio_player_get_error());
        }
    }
    else if(state == AUDIO_PLAYER_PAUSED) {
        if(audio_player_resume() != 0) {
            fprintf(stderr, "audio: %s\n", audio_player_get_error());
        }
        music_last_tick = lv_tick_get();
    }
    else {
        music_start_current();
        return;
    }
    update_music_view();
}

static void music_stop_playback(void)
{
    music_paused_for_voice = false;
    audio_player_stop();
    music_position_ms = 0;
    update_music_view();
}

static void music_navigate(int direction)
{
    unsigned int count = (unsigned int)(sizeof(music_items) / sizeof(music_items[0]));
    audio_player_state_t previous_state = audio_player_get_state();
    bool keep_playing = previous_state == AUDIO_PLAYER_PLAYING ||
                        previous_state == AUDIO_PLAYER_PAUSED;

    music_paused_for_voice = false;
    audio_player_stop();
    if(direction > 0) music_index = (music_index + 1U) % count;
    else music_index = (music_index + count - 1U) % count;
    music_position_ms = 0;
    if(keep_playing) music_start_current();
    else update_music_view();
}

static void music_player_tick(lv_timer_t *timer)
{
    uint32_t now = lv_tick_get();
    uint32_t elapsed = now - music_last_tick;
    audio_player_event_t player_event = audio_player_poll();
    (void)timer;

    music_last_tick = now;
    if(audio_player_get_state() == AUDIO_PLAYER_PLAYING) {
        music_position_ms += elapsed;
        music_disc_angle = (music_disc_angle + 12) % 3600;
        if(music_disc != NULL) {
            lv_obj_set_style_transform_rotation(music_disc, music_disc_angle, 0);
        }
    }

    if(player_event == AUDIO_PLAYER_EVENT_FINISHED) {
        music_index = (music_index + 1U) %
            (unsigned int)(sizeof(music_items) / sizeof(music_items[0]));
        music_start_current();
        return;
    }
    if(player_event == AUDIO_PLAYER_EVENT_FAILED) {
        fprintf(stderr, "audio: %s\n", audio_player_get_error());
    }
    update_music_view();
}

static void music_play_event(lv_event_t *event)
{
    (void)event;
    music_toggle_playback();
}

static void music_stop_event(lv_event_t *event)
{
    (void)event;
    music_stop_playback();
}

static void music_previous_event(lv_event_t *event)
{
    (void)event;
    music_navigate(-1);
}

static void music_next_event(lv_event_t *event)
{
    (void)event;
    music_navigate(1);
}

static void music_track_event(lv_event_t *event)
{
    const unsigned int *selected = lv_event_get_user_data(event);
    music_paused_for_voice = false;
    audio_player_stop();
    music_index = *selected;
    music_start_current();
}

static void music_back_event(lv_event_t *event)
{
    (void)event;
    show_home();
}

static void music_open_event(lv_event_t *event)
{
    (void)event;
    show_music();
}

static lv_obj_t *create_music_control(lv_obj_t *parent, int x, int width,
                                      const char *text, lv_event_cb_t callback,
                                      lv_obj_t **label_output)
{
    lv_obj_t *button = create_panel(parent, x, 228, width, 52, 0x211A1E, 26);
    lv_obj_t *label = create_label(button, text, &smart_home_font_18, COLOR_TEXT);

    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0x4A383E), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_MUSIC_RED), LV_STATE_PRESSED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_center(label);
    if(label_output != NULL) *label_output = label;
    return button;
}

static void create_music_screen(void)
{
    lv_obj_t *header;
    lv_obj_t *back_button;
    lv_obj_t *cover;
    lv_obj_t *groove;
    lv_obj_t *disc_center;
    lv_obj_t *play_button;
    voice_client_state_t voice_state;
    uint32_t voice_color;
    unsigned int index;

    if(music_screen != NULL) return;
    music_screen = create_screen(0x0D0B0E);
    lv_obj_set_style_bg_grad_color(music_screen, lv_color_hex(0x28151B), 0);
    lv_obj_set_style_bg_grad_dir(music_screen, LV_GRAD_DIR_HOR, 0);

    header = create_panel(music_screen, 0, 0, SCREEN_WIDTH, 64, COLOR_MUSIC_DARK, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_90, 0);
    back_button = create_panel(header, 16, 12, 104, 42, 0x1B2C45, 14);
    lv_obj_add_flag(back_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(back_button, lv_color_hex(COLOR_MUSIC_RED), LV_STATE_PRESSED);
    lv_obj_add_event_cb(back_button, music_back_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *label = create_label(back_button, LV_SYMBOL_LEFT "  返回",
                                       &smart_home_font_18, COLOR_TEXT);
        lv_obj_center(label);
    }
    {
        lv_obj_t *title = create_label(header, LV_SYMBOL_AUDIO "  NOVA MUSIC",
                                       &smart_home_font_22, COLOR_TEXT);
        lv_obj_set_pos(title, 144, 20);
    }

    voice_state = voice_client_get_state();
    music_voice_pill = create_panel(header, 568, 11, 214, 42, 0x24181C, 21);
    lv_obj_set_style_border_width(music_voice_pill, 1, 0);
    music_voice_label = create_label(music_voice_pill,
                                     voice_state_text(voice_state, &voice_color),
                                     &smart_home_font_18, voice_color);
    lv_obj_set_style_border_color(music_voice_pill, lv_color_hex(voice_color), 0);
    lv_obj_set_style_bg_color(music_voice_pill, lv_color_hex(COLOR_MUSIC_RED),
                              LV_STATE_PRESSED);
    lv_obj_add_flag(music_voice_pill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(music_voice_pill, microphone_event, LV_EVENT_CLICKED, NULL);
    lv_obj_center(music_voice_label);

    cover = create_panel(music_screen, 24, 82, 252, 366, 0x171316, 24);
    lv_obj_set_style_bg_grad_color(cover, lv_color_hex(0x342027), 0);
    lv_obj_set_style_bg_grad_dir(cover, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(cover, 1, 0);
    lv_obj_set_style_border_color(cover, lv_color_hex(0x4A3038), 0);

    music_disc = create_panel(cover, 36, 28, 180, 180, 0x0A090B, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_grad_color(music_disc, lv_color_hex(0x242024), 0);
    lv_obj_set_style_bg_grad_dir(music_disc, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_width(music_disc, 7, 0);
    lv_obj_set_style_border_color(music_disc, lv_color_hex(0x050405), 0);
    lv_obj_set_style_transform_pivot_x(music_disc, 90, 0);
    lv_obj_set_style_transform_pivot_y(music_disc, 90, 0);
    groove = create_panel(music_disc, 18, 18, 144, 144, 0x111012, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(groove, 1, 0);
    lv_obj_set_style_border_color(groove, lv_color_hex(0x40383C), 0);
    create_panel(music_disc, 15, 87, 40, 3, COLOR_MUSIC_RED, LV_RADIUS_CIRCLE);
    disc_center = create_panel(music_disc, 65, 65, 50, 50,
                               COLOR_MUSIC_RED, LV_RADIUS_CIRCLE);
    {
        lv_obj_t *symbol = create_label(disc_center, LV_SYMBOL_AUDIO,
                                        &lv_font_montserrat_24, COLOR_TEXT);
        lv_obj_center(symbol);
    }
    {
        lv_obj_t *now_playing = create_label(cover, "NOW PLAYING",
                                             &lv_font_montserrat_18, COLOR_MUSIC_RED);
        lv_obj_align(now_playing, LV_ALIGN_TOP_MID, 0, 232);
    }
    {
        lv_obj_t *description = create_label(cover, "让旋律回到生活\n收藏此刻的声音",
                                             &smart_home_font_18, 0xD8CCD0);
        lv_obj_set_style_text_align(description, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(description, LV_ALIGN_TOP_MID, 0, 268);
    }
    {
        lv_obj_t *brand = create_label(cover, "NOVA MUSIC",
                                       &lv_font_montserrat_14, COLOR_MUTED);
        lv_obj_align(brand, LV_ALIGN_BOTTOM_MID, 0, -18);
    }

    music_counter_label = create_label(music_screen, "歌曲  1 / 4",
                                       &smart_home_font_18, COLOR_MUSIC_RED);
    lv_obj_set_pos(music_counter_label, 306, 82);
    music_title_label = create_label(music_screen, music_items[0].title,
                                     &smart_home_font_22, COLOR_TEXT);
    lv_obj_set_pos(music_title_label, 306, 112);
    music_subtitle_label = create_label(music_screen, music_items[0].subtitle,
                                        &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(music_subtitle_label, 306, 143);
    music_status_label = create_label(music_screen, "准备播放",
                                      &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(music_status_label, 306, 169);

    music_progress = lv_bar_create(music_screen);
    lv_obj_set_pos(music_progress, 306, 195);
    lv_obj_set_size(music_progress, 456, 9);
    lv_bar_set_range(music_progress, 0, 1000);
    lv_obj_set_style_radius(music_progress, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(music_progress, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(music_progress, lv_color_hex(0x3A3034), 0);
    lv_obj_set_style_bg_opa(music_progress, LV_OPA_COVER, 0);

    music_time_label = create_label(music_screen, "00:00  /  00:10",
                                    &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_set_pos(music_time_label, 650, 207);

    create_music_control(music_screen, 306, 96, LV_SYMBOL_PREV "  上一首",
                         music_previous_event, NULL);
    play_button = create_music_control(music_screen, 414, 138, LV_SYMBOL_PLAY "  播放",
                                       music_play_event, &music_play_label);
    lv_obj_set_style_bg_color(play_button, lv_color_hex(COLOR_MUSIC_RED), 0);
    lv_obj_set_style_border_color(play_button, lv_color_hex(COLOR_MUSIC_RED), 0);
    create_music_control(music_screen, 564, 96, "下一首  " LV_SYMBOL_NEXT,
                         music_next_event, NULL);
    create_music_control(music_screen, 672, 90, LV_SYMBOL_STOP "  停止",
                         music_stop_event, NULL);

    {
        lv_obj_t *playlist_title = create_label(music_screen, LV_SYMBOL_LIST "  播放列表",
                                                &smart_home_font_18, COLOR_TEXT);
        lv_obj_set_pos(playlist_title, 306, 294);
    }
    for(index = 0; index < sizeof(music_items) / sizeof(music_items[0]); index++) {
        int y = 324 + (int)index * 38;
        lv_obj_t *card = create_panel(music_screen, 306, y, 456, 35, 0x171316, 8);
        lv_obj_t *number;
        lv_obj_t *name;
        lv_obj_t *artist;
        lv_obj_t *duration_label;
        char number_text[4];
        char duration_text[12];

        music_track_cards[index] = card;
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(card, lv_color_hex(COLOR_CARD_ACTIVE), LV_STATE_PRESSED);
        lv_obj_add_event_cb(card, music_track_event, LV_EVENT_CLICKED,
                            (void *)&music_track_indices[index]);
        snprintf(number_text, sizeof(number_text), "%02u", index + 1U);
        number = create_label(card, number_text, &lv_font_montserrat_18,
                              music_items[index].accent);
        lv_obj_set_pos(number, 12, 7);
        name = create_label(card, music_items[index].title, &smart_home_font_18, COLOR_TEXT);
        lv_obj_set_pos(name, 50, 6);
        artist = create_label(card, music_items[index].subtitle,
                              &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(artist, 230, 6);
        format_music_time(duration_text, sizeof(duration_text),
                          music_items[index].duration_ms);
        duration_label = create_label(card, duration_text,
                                      &lv_font_montserrat_14, COLOR_MUTED);
        lv_obj_set_pos(duration_label, 392, 8);
    }

    music_last_tick = lv_tick_get();
    lv_timer_create(music_player_tick, 160, NULL);
    update_music_view();
}

static bool show_music(void)
{
    lv_obj_t *active = lv_screen_active();

    if(active == splash_screen || active == lock_screen) {
        if(lock_message != NULL) {
            lv_label_set_text(lock_message, "请先完成安全解锁，再打开音乐播放器");
            lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_GOLD), 0);
        }
        return false;
    }
    create_music_screen();
    update_music_view();
    if(lv_screen_active() != music_screen) {
        lv_screen_load_anim(music_screen, LV_SCR_LOAD_ANIM_FADE_ON, 220, 0, false);
    }
    return true;
}

static void create_home_screen(void)
{
    lv_obj_t *header;
    lv_obj_t *sidebar;
    lv_obj_t *title;
    lv_obj_t *subtitle;
    lv_obj_t *album_button;
    lv_obj_t *music_button;
    lv_obj_t *settings_button;
    lv_obj_t *lock_button;
    lv_obj_t *scene_button;
    lv_obj_t *security_button;
    unsigned int index;

    if(home_screen != NULL) return;

    home_screen = create_screen(COLOR_BG);
    integration_home_screen = home_screen;

    header = create_panel(home_screen, 0, 0, SCREEN_WIDTH, 72, COLOR_PANEL, 0);
    lv_obj_set_style_bg_grad_color(header, lv_color_hex(0x182A4B), 0);
    lv_obj_set_style_bg_grad_dir(header, LV_GRAD_DIR_HOR, 0);

    title = create_label(header, "灵犀智家", &smart_home_font_22, COLOR_TEXT);
    lv_obj_set_pos(title, 24, 11);
    subtitle = create_label(header,
                            device_demo_mode_enabled() ? "智能语音终端系统（演示模式）"
                                                       : "智能语音终端系统",
                            &smart_home_font_18, COLOR_MUTED);
    lv_obj_set_pos(subtitle, 25, 42);

    music_button = create_panel(header, 420, 17, 80, 38, 0x20334E, 19);
    lv_obj_set_style_border_width(music_button, 1, 0);
    lv_obj_set_style_border_color(music_button, lv_color_hex(COLOR_GOLD), 0);
    lv_obj_set_style_bg_color(music_button, lv_color_hex(0x594A2E), LV_STATE_PRESSED);
    lv_obj_add_flag(music_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(music_button, music_open_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *music_label = create_label(music_button,
                                             LV_SYMBOL_AUDIO " 音乐",
                                             &smart_home_font_18, COLOR_GOLD);
        lv_obj_center(music_label);
    }

    album_button = create_panel(header, 506, 17, 80, 38, 0x20334E, 19);
    lv_obj_set_style_border_width(album_button, 1, 0);
    lv_obj_set_style_border_color(album_button, lv_color_hex(COLOR_CYAN), 0);
    lv_obj_set_style_bg_color(album_button, lv_color_hex(0x2C4965), LV_STATE_PRESSED);
    lv_obj_add_flag(album_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(album_button, album_open_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *album_label = create_label(album_button,
                                             LV_SYMBOL_IMAGE " 相册",
                                             &smart_home_font_18, COLOR_CYAN);
        lv_obj_center(album_label);
    }

    security_button = create_panel(header, 592, 13, 130, 46, 0x2D1F1F, 23);
    lv_obj_set_style_border_width(security_button, 2, 0);
    lv_obj_set_style_border_color(security_button, lv_color_hex(COLOR_RED), 0);
    lv_obj_set_style_bg_color(security_button, lv_color_hex(0x5C2A2A), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(security_button, 16, 0);
    lv_obj_set_style_shadow_color(security_button, lv_color_hex(COLOR_RED), 0);
    lv_obj_set_style_shadow_opa(security_button, LV_OPA_40, 0);
    lv_obj_add_flag(security_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(security_button, security_open_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *sec_label = create_label(security_button,
                                            LV_SYMBOL_SHUFFLE " 智能安保",
                                            &smart_home_font_22, COLOR_RED);
        lv_obj_center(sec_label);
    }

    voice_pill = create_panel(header, 730, 17, 70, 38, 0x17243A, 19);
    lv_obj_set_style_border_width(voice_pill, 1, 0);
    lv_obj_set_style_border_color(voice_pill, lv_color_hex(COLOR_MUTED), 0);
    lv_obj_add_flag(voice_pill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(voice_pill, microphone_event, LV_EVENT_CLICKED, NULL);
    voice_label = create_label(voice_pill, LV_SYMBOL_AUDIO,
                               &lv_font_montserrat_18, COLOR_MUTED);
    lv_obj_center(voice_label);

    home_time_label = create_label(header, "--:--", &lv_font_montserrat_24, COLOR_TEXT);
    lv_obj_set_pos(home_time_label, 815, 18);

    settings_button = create_panel(header, 920, 15, 40, 42, COLOR_CARD, 12);
    lv_obj_add_flag(settings_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(settings_button, settings_open_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *settings_symbol = create_label(settings_button, LV_SYMBOL_SETTINGS,
                                                  &lv_font_montserrat_18, COLOR_CYAN);
        lv_obj_center(settings_symbol);
    }

    lock_button = create_panel(header, 968, 15, 40, 42, COLOR_CARD, 12);
    lv_obj_add_flag(lock_button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lock_button, lock_button_event, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *lock_symbol = create_label(lock_button, LV_SYMBOL_EYE_CLOSE,
                                             &lv_font_montserrat_18, COLOR_MUTED);
        lv_obj_center(lock_symbol);
    }

    sidebar = create_panel(home_screen, 20, 91, 180, 440, COLOR_PANEL, 20);
    {
        lv_obj_t *scene_title = create_label(sidebar, "场景模式", &smart_home_font_18, COLOR_MUTED);
        lv_obj_set_pos(scene_title, 18, 17);
    }

    for(index = 0; index < sizeof(scene_buttons) / sizeof(scene_buttons[0]); index++) {
        scene_button = create_panel(sidebar, 13, 50 + (int)index * 79, 154, 66,
                                    index == 0 ? 0x233955 : COLOR_CARD, 14);
        lv_obj_add_flag(scene_button, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(scene_button, scene_button_event, LV_EVENT_CLICKED,
                            (void *)&scene_buttons[index]);
        lv_obj_set_style_bg_color(scene_button, lv_color_hex(0x2C4465), LV_STATE_PRESSED);
        {
            lv_obj_t *scene_name = create_label(scene_button, scene_buttons[index].title,
                                                &smart_home_font_18,
                                                index == 0 ? COLOR_CYAN : COLOR_TEXT);
            lv_obj_set_pos(scene_name, 14, 10);
        }
        {
            lv_obj_t *scene_sub = create_label(scene_button, scene_buttons[index].subtitle,
                                               &smart_home_font_18, COLOR_MUTED);
            lv_obj_set_pos(scene_sub, 14, 36);
        }
    }

    security_summary = create_label(sidebar, "全屋安全",
                                    &smart_home_font_18, COLOR_GREEN);
    lv_obj_set_pos(security_summary, 16, 380);

    create_sensor_chip(home_screen, 220, LV_SYMBOL_CHARGE, "室内温度",
                       "23.5 C", &sensor_temperature, COLOR_GOLD);
    create_sensor_chip(home_screen, 420, LV_SYMBOL_TINT, "空气湿度",
                       "52 %", &sensor_humidity, COLOR_CYAN);
    create_sensor_chip(home_screen, 620, LV_SYMBOL_BARS, "实时能耗",
                       "1.2 kW", &sensor_energy, COLOR_BLUE);
    create_sensor_chip(home_screen, 820, LV_SYMBOL_AUDIO, "语音识别",
                       last_voice_text, &voice_result_label, COLOR_CYAN);
    lv_obj_set_style_text_font(voice_result_label, &smart_home_font_18, 0);
    lv_obj_set_style_text_color(voice_result_label, lv_color_hex(COLOR_CYAN), 0);
    lv_obj_set_width(voice_result_label, 84);
    lv_label_set_long_mode(voice_result_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    light_ui = create_device_card(home_screen, 220, "灯光控制", "客厅主灯",
                                  LV_SYMBOL_CHARGE, COLOR_GOLD, DEVICE_LIGHT);
    curtain_ui = create_device_card(home_screen, 460, "智能窗帘", "全屋窗帘",
                                    LV_SYMBOL_BARS, COLOR_CYAN, DEVICE_CURTAIN);
    alarm_ui = create_device_card(home_screen, 700, "安全报警", "蜂鸣器报警",
                                  LV_SYMBOL_BELL, COLOR_RED, DEVICE_ALARM);

    lv_obj_add_event_cb(light_ui.button, device_button_event, LV_EVENT_CLICKED,
                        (void *)&device_kinds[0]);
    lv_obj_add_event_cb(curtain_ui.button, device_button_event, LV_EVENT_CLICKED,
                        (void *)&device_kinds[1]);
    lv_obj_add_event_cb(alarm_ui.button, device_button_event, LV_EVENT_CLICKED,
                        (void *)&device_kinds[2]);

    toast_panel = create_panel(home_screen, 220, 445, 780, 40, COLOR_PANEL, 12);
    lv_obj_set_style_border_width(toast_panel, 1, 0);
    lv_obj_set_style_border_color(toast_panel, lv_color_hex(COLOR_CYAN), 0);
    toast_label = create_label(toast_panel, "系统已就绪",
                               &smart_home_font_18, COLOR_TEXT);
    lv_obj_center(toast_label);
    lv_obj_add_flag(toast_panel, LV_OBJ_FLAG_HIDDEN);

    refresh_clock(NULL);
    update_device_ui();
    lv_timer_create(sensor_tick, 2600, NULL);
    lv_timer_create(alarm_blink, 520, NULL);
    lv_timer_create(voice_status_tick, 200, NULL);
}

static void show_home(void)
{
    bool from_album = album_screen != NULL && lv_screen_active() == album_screen;
    bool from_music = music_screen != NULL && lv_screen_active() == music_screen;
    bool from_settings = settings_screen != NULL && lv_screen_active() == settings_screen;
    bool from_secondary = from_album || from_music || from_settings;
    create_home_screen();
    clear_pin();
    if(lock_message != NULL) {
        lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_MUTED), 0);
    }
    lv_screen_load_anim(home_screen,
                        from_secondary ? LV_SCR_LOAD_ANIM_MOVE_RIGHT
                                       : LV_SCR_LOAD_ANIM_MOVE_LEFT,
                        from_secondary ? 280 : 420, 0, false);
    show_toast(from_music && (audio_player_get_state() == AUDIO_PLAYER_PLAYING ||
                              audio_player_get_state() == AUDIO_PLAYER_PAUSED)
                   ? "音乐将在后台继续播放"
                   : (from_secondary ? "已返回灵犀智家控制中心"
                                      : "灵犀智家语音终端已就绪"),
               COLOR_GREEN);
}

static void show_settings(void)
{
    create_settings_screen();
    settings_pin_state = SETTINGS_PIN_IDLE;
    settings_clear_pin_input();
    settings_set_pin_message("点击修改密码开始验证", COLOR_MUTED);
    update_settings_view();
    lv_screen_load_anim(settings_screen, LV_SCR_LOAD_ANIM_MOVE_LEFT, 320, 0, false);
}

static void show_lock(void)
{
    create_lock_screen();
    clear_pin();
    lv_label_set_text(lock_message, "请输入 4 位安全码");
    lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_MUTED), 0);
    lv_screen_load_anim(lock_screen, LV_SCR_LOAD_ANIM_OVER_RIGHT, 360, 0, false);
}

static const char *voice_command_text(int command_id)
{
    static const char *const texts[] = {
        "未识别指令", "打开灯光", "关闭灯光", "打开窗帘", "关闭窗帘",
        "开启报警", "关闭报警", "回家模式", "离家模式", "早安模式",
        "晚安模式", "锁定屏幕", "解锁屏幕", "打开全部设备", "关闭全部设备",
        "打开相册", "上一张", "下一张", "返回主页", "打开音乐播放器",
        "播放音乐", "下一首", "上一首", "停止音乐", "暂停音乐"
    };
    if(command_id < 1 || command_id >= (int)(sizeof(texts) / sizeof(texts[0]))) {
        return texts[0];
    }
    return texts[command_id];
}

static const char *voice_feedback_text(int command_id)
{
    static const char *const feedback[] = {
        "抱歉，我没有识别到有效指令",
        "正在为您打开灯光", "正在为您关闭灯光",
        "正在为您打开窗帘", "正在为您关闭窗帘",
        "安全报警已开启", "安全报警已关闭",
        "已切换到回家模式", "已切换到离家模式",
        "已切换到早安模式", "已切换到晚安模式",
        "屏幕已锁定", "屏幕已解锁",
        "正在打开全部设备", "正在关闭全部设备",
        "已打开相册", "已切换到上一张", "已切换到下一张",
        "已返回主页", "已打开音乐播放器", "正在播放音乐",
        "已切换到下一首", "已切换到上一首",
        "音乐已停止", "音乐已暂停"
    };
    if(command_id < 1 || command_id >= (int)(sizeof(feedback) / sizeof(feedback[0]))) {
        return feedback[0];
    }
    return feedback[command_id];
}

static void show_voice_result_text(const char *text)
{
    char buffer[96];
    snprintf(last_voice_text, sizeof(last_voice_text), "%s", text);
    if(voice_result_label != NULL) {
        lv_label_set_text(voice_result_label, last_voice_text);
        lv_obj_set_style_text_color(voice_result_label, lv_color_hex(COLOR_CYAN), 0);
    }

    snprintf(buffer, sizeof(buffer), "识别结果：%s", last_voice_text);
    if(lock_screen != NULL && lv_screen_active() == lock_screen && lock_message != NULL) {
        lv_label_set_text(lock_message, buffer);
        lv_obj_set_style_text_color(lock_message, lv_color_hex(COLOR_CYAN), 0);
    }
    else if(album_screen != NULL && lv_screen_active() == album_screen &&
            album_subtitle_label != NULL) {
        lv_label_set_text(album_subtitle_label, buffer);
    }
    else if(music_screen != NULL && lv_screen_active() == music_screen &&
            music_status_label != NULL) {
        lv_label_set_text(music_status_label, buffer);
        lv_obj_set_style_text_color(music_status_label, lv_color_hex(COLOR_CYAN), 0);
    }
}

static void apply_voice_command(int command_id)
{
    switch(command_id) {
        case 1: {
            bool success = set_light_state(true);
            update_device_ui();
            animate_card(light_ui.card);
            show_toast(success ? "语音指令：正在打开灯光" : "语音指令失败：无法打开灯光设备",
                       success ? COLOR_GOLD : COLOR_RED);
            break;
        }
        case 2: {
            bool success = set_light_state(false);
            update_device_ui();
            animate_card(light_ui.card);
            show_toast(success ? "语音指令：正在关闭灯光" : "语音指令失败：无法关闭灯光设备",
                       success ? COLOR_GOLD : COLOR_RED);
            break;
        }
        case 3:
            home_state.curtain_open = true;
            update_device_ui();
            animate_card(curtain_ui.card);
            show_toast("语音指令：窗帘正在打开", COLOR_CYAN);
            break;
        case 4:
            home_state.curtain_open = false;
            update_device_ui();
            animate_card(curtain_ui.card);
            show_toast("语音指令：窗帘正在关闭", COLOR_CYAN);
            break;
        case 5: {
            bool success = set_alarm_state(true);
            if(success) mark_alarm_manual_override(true);
            update_device_ui();
            animate_card(alarm_ui.card);
            show_toast(success ? "语音指令：正在开启报警" : "语音指令失败：无法开启报警设备",
                       COLOR_RED);
            break;
        }
        case 6: {
            bool success = set_alarm_state(false);
            if(success) mark_alarm_manual_override(false);
            update_device_ui();
            animate_card(alarm_ui.card);
            show_toast(success ? "语音指令：正在关闭报警" : "语音指令失败：无法关闭报警设备",
                       success ? COLOR_GREEN : COLOR_RED);
            break;
        }
        case 7:
            apply_scene(SCENE_HOME, true);
            break;
        case 8:
            apply_scene(SCENE_AWAY, true);
            break;
        case 9:
            apply_scene(SCENE_MORNING, true);
            break;
        case 10:
            apply_scene(SCENE_NIGHT, true);
            break;
        case 11:
            show_lock();
            break;
        case 12:
            show_home();
            break;
        case 13: {
            bool light_ok = set_light_state(true);
            bool alarm_ok = set_alarm_state(false);
            if(alarm_ok) mark_alarm_manual_override(false);
            home_state.curtain_open = true;
            update_device_ui();
            show_toast(light_ok && alarm_ok ? "语音指令：已打开全部家居设备"
                                            : "全部打开仅部分成功，请检查硬件驱动",
                       light_ok && alarm_ok ? COLOR_GREEN : COLOR_RED);
            break;
        }
        case 14: {
            bool light_ok = set_light_state(false);
            bool alarm_ok = set_alarm_state(false);
            if(alarm_ok) mark_alarm_manual_override(false);
            home_state.curtain_open = false;
            update_device_ui();
            show_toast(light_ok && alarm_ok ? "语音指令：已关闭全部家居设备"
                                            : "全部关闭仅部分成功，请检查硬件驱动",
                       light_ok && alarm_ok ? COLOR_BLUE : COLOR_RED);
            break;
        }
        case 15:
            show_album();
            break;
        case 16:
            album_navigate(-1);
            break;
        case 17:
            album_navigate(1);
            break;
        case 18:
            if((album_screen != NULL && lv_screen_active() == album_screen) ||
               (music_screen != NULL && lv_screen_active() == music_screen)) {
                show_home();
            }
            else {
                show_toast("当前未打开相册", COLOR_MUTED);
            }
            break;
        case 19:
            show_music();
            break;
        case 20:
            music_paused_for_voice = false;
            if(show_music() && audio_player_get_state() != AUDIO_PLAYER_PLAYING) {
                music_toggle_playback();
            }
            break;
        case 21:
            music_paused_for_voice = false;
            if(show_music()) music_navigate(1);
            break;
        case 22:
            music_paused_for_voice = false;
            if(show_music()) music_navigate(-1);
            break;
        case 23:
            music_paused_for_voice = false;
            music_stop_playback();
            if(music_screen == NULL || lv_screen_active() != music_screen) {
                show_toast("语音指令：音乐已停止", COLOR_BLUE);
            }
            break;
        case 24:
            music_paused_for_voice = false;
            if(show_music() && audio_player_get_state() == AUDIO_PLAYER_PLAYING) {
                music_toggle_playback();
            }
            break;
        default:
            show_toast("未识别的语音指令", COLOR_RED);
            break;
    }
}

int main(void)
{
    app_config_load(&app_config);
    tts_init();
    tts_set_enabled(app_config.tts_enabled);

    lv_init();
    lv_linux_disp_init();
    lv_linux_input_init();
    device_async_init();

    create_splash_screen();
    tcp_yuyin();

    while(1) {
        uint32_t sleep_time;
        int command_id = voice_client_take_command();
        process_device_results();
        if(command_id > 0) {
            apply_voice_command(command_id);
            show_voice_result_text(voice_command_text(command_id));
            speak_feedback(voice_feedback_text(command_id));
        }

        sleep_time = lv_timer_handler();
        if(sleep_time == LV_NO_TIMER_READY || sleep_time > 8) sleep_time = 8;
        if(sleep_time == 0) sleep_time = 1;
        usleep(sleep_time * 1000U);
    }

    return 0;
}
