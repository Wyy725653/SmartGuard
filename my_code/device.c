#include "device.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#define DEVICE_QUEUE_CAPACITY 16

typedef struct {
    uint32_t sequence;
    device_output_t output;
    int value;
} device_request_t;

static pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t request_condition = PTHREAD_COND_INITIALIZER;
static device_request_t request_queue[DEVICE_QUEUE_CAPACITY];
static device_async_result_t result_queue[DEVICE_QUEUE_CAPACITY];
static unsigned int request_head;
static unsigned int request_tail;
static unsigned int request_count;
static unsigned int result_head;
static unsigned int result_tail;
static unsigned int result_count;
static uint32_t next_sequence = 1;
static int worker_started;

static const char *device_path(device_output_t output)
{
    //return output == DEVICE_OUTPUT_ALARM ? BEEP : LED_ALL;
    return output == DEVICE_OUTPUT_ALARM ? BEEP : D7;
}

int device_demo_mode_enabled(void)
{
    const char *value = getenv("SMART_HOME_DEMO");
    return value != NULL &&
           (strcmp(value, "1") == 0 || strcmp(value, "true") == 0 ||
            strcmp(value, "TRUE") == 0 || strcmp(value, "yes") == 0);
}

/*
int device_ctrl(const char *device_id, int device_data)
{
    unsigned char value = (unsigned char)device_data;
    int device_fd;

    if(device_demo_mode_enabled()) {
        printf("device: demo %s -> %s\n",
               device_id, device_data == ON ? "ON" : "OFF");
        return 0;
    }

    device_fd = open(device_id, O_WRONLY);

    if(device_fd < 0) {
        fprintf(stderr, "device: cannot open %s: %s\n",
                device_id, strerror(errno));
        return -1;
    }

    if(write(device_fd, &value, sizeof(value)) != (ssize_t)sizeof(value)) {
        fprintf(stderr, "device: cannot write %s: %s\n",
                device_id, strerror(errno));
        close(device_fd);
        return -1;
    }

    if(close(device_fd) < 0) {
        fprintf(stderr, "device: cannot close %s: %s\n",
                device_id, strerror(errno));
        return -1;
    }

    printf("device: %s -> %s\n", device_id, device_data == ON ? "ON" : "OFF");
    return 0;
}
*/

int device_ctrl(const char *device_id, int device_data)
{
    int device_fd;
    char buf[2];   // 用于存储 "0" 或 "1"
    ssize_t write_len;

    if(device_demo_mode_enabled()) {
        printf("device: demo %s -> %s\n",
               device_id, device_data == ON ? "ON" : "OFF");
        return 0;
    }

    device_fd = open(device_id, O_WRONLY);
    if(device_fd < 0) {
        fprintf(stderr, "device: cannot open %s: %s\n",
                device_id, strerror(errno));
        return -1;
    }

    // 判断是否为 GPIO sysfs value 文件（路径包含 "/gpio" 且以 "/value" 结尾）
    if(strstr(device_id, "/gpio") != NULL && strstr(device_id, "/value") != NULL) {
        // 写入 ASCII '0' 或 '1'
        buf[0] = device_data == ON ? '1' : '0';
        buf[1] = '\0';
        write_len = write(device_fd, buf, 1);
    } else {
        // 其他设备（如自定义字符设备）仍使用二进制
        unsigned char val = (unsigned char)device_data;
        write_len = write(device_fd, &val, sizeof(val));
    }

    if(write_len < 0) {
        fprintf(stderr, "device: cannot write %s: %s\n",
                device_id, strerror(errno));
        close(device_fd);
        return -1;
    }

    close(device_fd);
    printf("device: %s -> %s\n", device_id, device_data == ON ? "ON" : "OFF");
    return 0;
}

static void push_result(const device_async_result_t *result)
{
    pthread_mutex_lock(&queue_mutex);
    if(result_count == DEVICE_QUEUE_CAPACITY) {
        result_head = (result_head + 1U) % DEVICE_QUEUE_CAPACITY;
        result_count--;
    }
    result_queue[result_tail] = *result;
    result_tail = (result_tail + 1U) % DEVICE_QUEUE_CAPACITY;
    result_count++;
    pthread_mutex_unlock(&queue_mutex);
}

static void *device_worker(void *argument)
{
    (void)argument;
    for(;;) {
        device_request_t request;
        device_async_result_t result;

        pthread_mutex_lock(&queue_mutex);
        while(request_count == 0) {
            pthread_cond_wait(&request_condition, &queue_mutex);
        }
        request = request_queue[request_head];
        request_head = (request_head + 1U) % DEVICE_QUEUE_CAPACITY;
        request_count--;
        pthread_mutex_unlock(&queue_mutex);

        result.sequence = request.sequence;
        result.output = request.output;
        result.value = request.value;
        result.status = device_ctrl(device_path(request.output), request.value);
        push_result(&result);
    }
    return NULL;
}

int device_async_init(void)
{
    pthread_t thread;
    int status;

    pthread_mutex_lock(&queue_mutex);
    if(worker_started) {
        pthread_mutex_unlock(&queue_mutex);
        return 0;
    }
    worker_started = 1;
    pthread_mutex_unlock(&queue_mutex);

    status = pthread_create(&thread, NULL, device_worker, NULL);
    if(status != 0) {
        pthread_mutex_lock(&queue_mutex);
        worker_started = 0;
        pthread_mutex_unlock(&queue_mutex);
        fprintf(stderr, "device: cannot create worker: %s\n", strerror(status));
        return -1;
    }
    pthread_detach(thread);
    return 0;
}

uint32_t device_async_set(device_output_t output, int value)
{
    uint32_t sequence;

    pthread_mutex_lock(&queue_mutex);
    if(!worker_started || request_count == DEVICE_QUEUE_CAPACITY) {
        pthread_mutex_unlock(&queue_mutex);
        return 0;
    }

    sequence = next_sequence++;
    if(next_sequence == 0) next_sequence = 1;
    request_queue[request_tail].sequence = sequence;
    request_queue[request_tail].output = output;
    request_queue[request_tail].value = value;
    request_tail = (request_tail + 1U) % DEVICE_QUEUE_CAPACITY;
    request_count++;
    pthread_cond_signal(&request_condition);
    pthread_mutex_unlock(&queue_mutex);
    return sequence;
}

int device_async_poll(device_async_result_t *result)
{
    pthread_mutex_lock(&queue_mutex);
    if(result_count == 0) {
        pthread_mutex_unlock(&queue_mutex);
        return 0;
    }

    *result = result_queue[result_head];
    result_head = (result_head + 1U) % DEVICE_QUEUE_CAPACITY;
    result_count--;
    pthread_mutex_unlock(&queue_mutex);
    return 1;
}
