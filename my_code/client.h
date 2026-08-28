#ifndef _CLIENT_H_
#define _CLIENT_H_

typedef enum {
    VOICE_CLIENT_OFFLINE = 0,
    VOICE_CLIENT_READY,
    VOICE_CLIENT_RECORDING,
    VOICE_CLIENT_PROCESSING
} voice_client_state_t;

int tcp_yuyin(void);
void voice_client_request_recording(void);
voice_client_state_t voice_client_get_state(void);
int voice_client_take_command(void);

#endif
