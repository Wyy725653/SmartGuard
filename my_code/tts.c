#include "tts.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#else
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#define TTS_QUEUE_CAPACITY 8
#define TTS_TEXT_SIZE 160

typedef struct {
    char text[TTS_TEXT_SIZE];
} tts_request_t;

static pthread_mutex_t tts_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t tts_condition = PTHREAD_COND_INITIALIZER;
static tts_request_t tts_queue[TTS_QUEUE_CAPACITY];
static unsigned int tts_head;
static unsigned int tts_tail;
static unsigned int tts_count;
static int tts_started;
static int tts_enabled = 1;
static int tts_speaking;

static const char *environment_default(const char *name, const char *fallback)
{
    const char *value = getenv(name);
    return value != NULL && *value != '\0' ? value : fallback;
}

const char *tts_get_backend(void)
{
    return environment_default("TTS_PROGRAM", "espeak-ng");
}

static int speak_text(const char *text)
{
    const char *program = tts_get_backend();
    const char *voice = environment_default("TTS_VOICE", "zh");
    const char *speed = environment_default("TTS_SPEED", "160");
#ifdef _WIN32
    intptr_t result = _spawnlp(_P_WAIT, program, program,
                               "-v", voice, "-s", speed, text, NULL);
    if(result == -1) {
        fprintf(stderr, "tts: cannot execute %s: %s\n", program, strerror(errno));
        return -1;
    }
    if(result != 0) {
        fprintf(stderr, "tts: %s failed; set TTS_PROGRAM or disable TTS in settings\n",
                program);
        return -1;
    }
#else
    pid_t pid = fork();
    int status;

    if(pid < 0) {
        fprintf(stderr, "tts: cannot start %s: %s\n", program, strerror(errno));
        return -1;
    }
    if(pid == 0) {
        execlp(program, program, "-v", voice, "-s", speed, text, (char *)NULL);
        fprintf(stderr, "tts: cannot execute %s: %s\n", program, strerror(errno));
        _exit(127);
    }
    while(waitpid(pid, &status, 0) < 0) {
        if(errno == EINTR) continue;
        fprintf(stderr, "tts: cannot wait for %s: %s\n", program, strerror(errno));
        return -1;
    }
    if(!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "tts: %s failed; set TTS_PROGRAM or disable TTS in settings\n",
                program);
        return -1;
    }
#endif
    return 0;
}

static void *tts_worker(void *argument)
{
    (void)argument;
    for(;;) {
        tts_request_t request;

        pthread_mutex_lock(&tts_mutex);
        while(tts_count == 0) {
            pthread_cond_wait(&tts_condition, &tts_mutex);
        }
        request = tts_queue[tts_head];
        tts_head = (tts_head + 1U) % TTS_QUEUE_CAPACITY;
        tts_count--;
        tts_speaking = 1;
        pthread_mutex_unlock(&tts_mutex);

        speak_text(request.text);

        pthread_mutex_lock(&tts_mutex);
        tts_speaking = 0;
        pthread_mutex_unlock(&tts_mutex);
    }
    return NULL;
}

int tts_init(void)
{
    pthread_t thread;
    int status;

    pthread_mutex_lock(&tts_mutex);
    if(tts_started) {
        pthread_mutex_unlock(&tts_mutex);
        return 0;
    }
    tts_started = 1;
    pthread_mutex_unlock(&tts_mutex);

    status = pthread_create(&thread, NULL, tts_worker, NULL);
    if(status != 0) {
        pthread_mutex_lock(&tts_mutex);
        tts_started = 0;
        pthread_mutex_unlock(&tts_mutex);
        fprintf(stderr, "tts: cannot create worker: %s\n", strerror(status));
        return -1;
    }
    pthread_detach(thread);
    return 0;
}

void tts_set_enabled(int enabled)
{
    pthread_mutex_lock(&tts_mutex);
    tts_enabled = enabled != 0;
    if(!tts_enabled) {
        tts_head = 0;
        tts_tail = 0;
        tts_count = 0;
    }
    pthread_mutex_unlock(&tts_mutex);
}

int tts_is_enabled(void)
{
    int enabled;
    pthread_mutex_lock(&tts_mutex);
    enabled = tts_enabled;
    pthread_mutex_unlock(&tts_mutex);
    return enabled;
}

int tts_speak(const char *text)
{
    if(text == NULL || *text == '\0') return -1;

    pthread_mutex_lock(&tts_mutex);
    if(!tts_started || !tts_enabled || tts_count == TTS_QUEUE_CAPACITY) {
        pthread_mutex_unlock(&tts_mutex);
        return -1;
    }
    snprintf(tts_queue[tts_tail].text, sizeof(tts_queue[tts_tail].text), "%s", text);
    tts_tail = (tts_tail + 1U) % TTS_QUEUE_CAPACITY;
    tts_count++;
    pthread_cond_signal(&tts_condition);
    pthread_mutex_unlock(&tts_mutex);
    return 0;
}

int tts_is_busy(void)
{
    int busy;
    pthread_mutex_lock(&tts_mutex);
    busy = tts_speaking || tts_count > 0;
    pthread_mutex_unlock(&tts_mutex);
    return busy;
}
