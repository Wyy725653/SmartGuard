#ifndef SMART_HOME_AUDIO_H
#define SMART_HOME_AUDIO_H

typedef enum {
    AUDIO_PLAYER_STOPPED = 0,
    AUDIO_PLAYER_PLAYING,
    AUDIO_PLAYER_PAUSED,
    AUDIO_PLAYER_ERROR
} audio_player_state_t;

typedef enum {
    AUDIO_PLAYER_EVENT_NONE = 0,
    AUDIO_PLAYER_EVENT_FINISHED,
    AUDIO_PLAYER_EVENT_FAILED
} audio_player_event_t;

/*
 * WAV playback is delegated to ALSA's aplay process.  The process is kept
 * outside the LVGL thread, so playback and device I/O never block the UI.
 *
 * Environment overrides:
 *   MUSIC_PLAYER       aplay executable (default: aplay)
 *   MUSIC_AUDIO_DEVICE ALSA device passed to aplay -D (default: system device)
 */
int audio_player_play(const char *path);
int audio_player_pause(void);
int audio_player_resume(void);
void audio_player_stop(void);
audio_player_event_t audio_player_poll(void);
audio_player_state_t audio_player_get_state(void);
const char *audio_player_get_error(void);
const char *audio_player_get_backend(void);

#endif
