#include "pir_sensor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <time.h>

#define GPIO_BASE_PATH  "/sys/class/gpio"
#define GPIO_PATH_LEN   64

static int  g_pir_fd = -1;
static bool g_initialized = false;
static bool g_detected = false;
static int  g_motion_count = 0;

static pthread_t       g_thread;
static volatile bool   g_thread_running = false;
static pir_callback_t  g_callback = NULL;

/* ---------- GPIO sysfs 操作 ---------- */

static int gpio_export(int gpio)
{
    char path[GPIO_PATH_LEN];
    snprintf(path, sizeof(path), "%s/gpio%d/value", GPIO_BASE_PATH, gpio);
    if (access(path, F_OK) == 0) {
        return 0; /* 已经导出 */
    }

    int fd = open(GPIO_BASE_PATH "/export", O_WRONLY);
    if (fd < 0) {
        fprintf(stderr, "[PIR] 无法打开 export (需要 root 权限)\n");
        return -1;
    }
    char buf[16];
    int len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
    usleep(100000); /* 等待 sysfs 节点创建 */
    return 0;
}

static void gpio_unexport(int gpio)
{
    int fd = open(GPIO_BASE_PATH "/unexport", O_WRONLY);
    if (fd >= 0) {
        char buf[16];
        int len = snprintf(buf, sizeof(buf), "%d", gpio);
        write(fd, buf, len);
        close(fd);
    }
}

static int gpio_set_direction(int gpio, const char *dir)
{
    char path[GPIO_PATH_LEN];
    snprintf(path, sizeof(path), "%s/gpio%d/direction", GPIO_BASE_PATH, gpio);
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        fprintf(stderr, "[PIR] 无法打开 direction: %s\n", path);
        return -1;
    }
    write(fd, dir, strlen(dir));
    close(fd);
    return 0;
}

static int gpio_open_value(int gpio)
{
    char path[GPIO_PATH_LEN];
    snprintf(path, sizeof(path), "%s/gpio%d/value", GPIO_BASE_PATH, gpio);
    return open(path, O_RDONLY);
}

static int gpio_read_value(int fd)
{
    if (fd < 0) return -1;
    char buf[8] = {0};
    lseek(fd, 0, SEEK_SET);
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n <= 0) return -1;
    return atoi(buf);
}

/* ---------- 检测线程 ---------- */

static void *pir_thread_func(void *arg)
{
    (void)arg;
    int last_state = 0;

    printf("[PIR] 检测线程启动, 轮询 GPIO%d ...\n", PIR_GPIO_NUM);

    while (g_thread_running) {
        int state = gpio_read_value(g_pir_fd);
        if (state < 0) {
            usleep(100000);
            continue;
        }

        if (state == 1 && last_state == 0) {
            g_detected = true;
            g_motion_count++;
            printf("[PIR] 检测到人体! (第%d次)\n", g_motion_count);
            if (g_callback) g_callback(true);
        } else if (state == 0 && last_state == 1) {
            g_detected = false;
            printf("[PIR] 人体离开\n");
            if (g_callback) g_callback(false);
        }

        last_state = state;
        usleep(100000); /* 100ms 轮询 */
    }

    printf("[PIR] 检测线程退出\n");
    return NULL;
}

/* ---------- 公开接口 ---------- */

int pir_init(void)
{
    if (g_initialized) return 0;

    printf("[PIR] 初始化 HC-SR501 人体红外传感器, GPIO=%d (GPIO1_A4)\n", PIR_GPIO_NUM);

    if (gpio_export(PIR_GPIO_NUM) != 0) {
        fprintf(stderr, "[PIR] GPIO 导出失败\n");
        return -1;
    }

    if (gpio_set_direction(PIR_GPIO_NUM, "in") != 0) {
        fprintf(stderr, "[PIR] 设置输入方向失败\n");
        gpio_unexport(PIR_GPIO_NUM);
        return -1;
    }

    g_pir_fd = gpio_open_value(PIR_GPIO_NUM);
    if (g_pir_fd < 0) {
        fprintf(stderr, "[PIR] 打开 value 文件失败\n");
        gpio_unexport(PIR_GPIO_NUM);
        return -1;
    }

    g_initialized = true;
    g_detected = false;
    g_motion_count = 0;
    printf("[PIR] 初始化成功\n");
    return 0;
}

void pir_deinit(void)
{
    pir_stop();

    if (g_pir_fd >= 0) {
        close(g_pir_fd);
        g_pir_fd = -1;
    }

    if (g_initialized) {
        gpio_unexport(PIR_GPIO_NUM);
        g_initialized = false;
    }

    printf("[PIR] 已释放\n");
}

int pir_start(pir_callback_t cb)
{
    if (!g_initialized) {
        fprintf(stderr, "[PIR] 未初始化, 请先调用 pir_init()\n");
        return -1;
    }

    if (g_thread_running) return 0;

    g_callback = cb;
    g_thread_running = true;

    if (pthread_create(&g_thread, NULL, pir_thread_func, NULL) != 0) {
        fprintf(stderr, "[PIR] 创建检测线程失败\n");
        g_thread_running = false;
        return -1;
    }

    return 0;
}

void pir_stop(void)
{
    if (!g_thread_running) return;

    g_thread_running = false;
    pthread_join(g_thread, NULL);
    g_callback = NULL;
}

bool pir_is_detected(void)
{
    return g_detected;
}

bool pir_is_running(void)
{
    return g_thread_running;
}

int pir_get_motion_count(void)
{
    return g_motion_count;
}
