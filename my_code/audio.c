#include "audio.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t player_pid = -1;
static audio_player_state_t player_state = AUDIO_PLAYER_STOPPED;
static char player_error[160];

static const char *environment_default(const char *name, const char *fallback)
{
    const char *value = getenv(name);
    return value != NULL && *value != '\0' ? value : fallback;
}


static void set_error(const char *message)
{
    snprintf(player_error, sizeof(player_error), "%s", message);
    player_state = AUDIO_PLAYER_ERROR;
}

const char *audio_player_get_backend(void)
{
    return environment_default("MUSIC_PLAYER", "aplay");
}

int audio_player_play(const char *path)
{
    const char *program;
    const char *device;
    pid_t pid;

    audio_player_stop();
    if(path == NULL || *path == '\0' || access(path, R_OK) != 0) {
        snprintf(player_error, sizeof(player_error),
                 "cannot read audio file: %s", path != NULL ? path : "(null)");
        player_state = AUDIO_PLAYER_ERROR;
        return -1;
    }

    program = audio_player_get_backend();
    device = getenv("MUSIC_AUDIO_DEVICE");
    pid = fork();
    if(pid < 0) {
        snprintf(player_error, sizeof(player_error),
                 "cannot start %s: %s", program, strerror(errno));
        player_state = AUDIO_PLAYER_ERROR;
        return -1;
    }

    if(pid == 0) {
        if(device != NULL && *device != '\0') {
            execlp(program, program, "-q", "-D", device, path, (char *)NULL);
        }
        else {
            execlp(program, program, "-q", path, (char *)NULL);
        }
        fprintf(stderr, "audio: cannot execute %s: %s\n", program, strerror(errno));
        _exit(127);
    }

    player_pid = pid;
    player_error[0] = '\0';
    player_state = AUDIO_PLAYER_PLAYING;
    printf("audio: playing %s with %s%s%s\n", path, program,
           device != NULL && *device != '\0' ? " on " : "",
           device != NULL && *device != '\0' ? device : "");
    return 0;
}

int audio_player_pause(void)
{
    if(player_pid <= 0 || player_state != AUDIO_PLAYER_PLAYING) return -1;
    if(kill(player_pid, SIGSTOP) != 0) {
        snprintf(player_error, sizeof(player_error),
                 "cannot pause player: %s", strerror(errno));
        return -1;
    }
    player_state = AUDIO_PLAYER_PAUSED;
    return 0;
}

int audio_player_resume(void)
{
    if(player_pid <= 0 || player_state != AUDIO_PLAYER_PAUSED) return -1;
    if(kill(player_pid, SIGCONT) != 0) {
        snprintf(player_error, sizeof(player_error),
                 "cannot resume player: %s", strerror(errno));
        return -1;
    }
    player_state = AUDIO_PLAYER_PLAYING;
    return 0;
}

void audio_player_stop(void)
{
    int status;
    unsigned int attempt;

    if(player_pid > 0) {
        kill(player_pid, SIGTERM);
        for(attempt = 0; attempt < 10; attempt++) {
            if(waitpid(player_pid, &status, WNOHANG) == player_pid) break;
            usleep(2000);
        }
        if(attempt == 10) {
            kill(player_pid, SIGKILL);
            waitpid(player_pid, &status, 0);
        }
    }
    player_pid = -1;
    player_state = AUDIO_PLAYER_STOPPED;
    player_error[0] = '\0';
}

audio_player_event_t audio_player_poll(void)
{
    int status;
    pid_t result;

    if(player_pid <= 0) return AUDIO_PLAYER_EVENT_NONE;
    result = waitpid(player_pid, &status, WNOHANG);
    if(result == 0) return AUDIO_PLAYER_EVENT_NONE;
    if(result < 0) {
        if(errno == EINTR) return AUDIO_PLAYER_EVENT_NONE;
        player_pid = -1;
        set_error("cannot query audio player process");
        return AUDIO_PLAYER_EVENT_FAILED;
    }

    player_pid = -1;
    if(WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        player_state = AUDIO_PLAYER_STOPPED;
        return AUDIO_PLAYER_EVENT_FINISHED;
    }

    if(WIFEXITED(status) && WEXITSTATUS(status) == 127) {
        set_error("aplay is not installed or cannot be executed");
    }
    else {
        set_error("audio output failed; check ALSA device settings");
    }
    return AUDIO_PLAYER_EVENT_FAILED;
}

audio_player_state_t audio_player_get_state(void)
{
    return player_state;
}

const char *audio_player_get_error(void)
{
    return player_error;
}
