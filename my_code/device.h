#ifndef SMART_HOME_DEVICE_H
#define SMART_HOME_DEVICE_H

#include <stdint.h>

/* GEC6818 LED and buzzer device nodes. */
#define GEC6818_STATE  0
#if GEC6818_STATE
#define BEEP    "/sys/kernel/gec_ctrl/beep"
#define D7      "/sys/kernel/gec_ctrl/led_d7"
#define D8      "/sys/kernel/gec_ctrl/led_d8"
#define D9      "/sys/kernel/gec_ctrl/led_d9"
#define D10     "/sys/kernel/gec_ctrl/led_d10"
#define LED_ALL "/sys/kernel/gec_ctrl/led_all"
#endif 

/* RK3568 LED and buzzer device nodes. */
#define RK3568_STATE  1
#if RK3568_STATE
#define BEEP    "/sys/class/gpio/gpio111/value"
#define D7      "/sys/class/gpio/gpio120/value"
#define D8      "/sys/class/gpio/gpio121/value"
#define D9      "/sys/class/gpio/gpio123/value"
#define D10     "/sys/class/gpio/gpio124/value"
#endif

enum DEVICE_DATA {
    OFF = 0,
    ON = 1
};

/* Returns 0 on success and -1 if the device could not be updated. */
int device_ctrl(const char *device_id, int device_data);
int device_demo_mode_enabled(void);

typedef enum {
    DEVICE_OUTPUT_LIGHT = 0,
    DEVICE_OUTPUT_ALARM
} device_output_t;

typedef struct {
    uint32_t sequence;
    device_output_t output;
    int value;
    int status;
} device_async_result_t;

/*
 * Hardware I/O runs on one worker thread.  The UI thread submits commands and
 * polls completed results, so no LVGL function is ever called by the worker.
 */
int device_async_init(void);
uint32_t device_async_set(device_output_t output, int value);
int device_async_poll(device_async_result_t *result);

#endif
