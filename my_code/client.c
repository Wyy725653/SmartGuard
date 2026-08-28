#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "client.h"

#define DEFAULT_VOICE_SERVER_IP "172.130.0.244"
#define DEFAULT_VOICE_SERVER_PORT 8888
#define RECONNECT_DELAY_SECONDS 3
#define SERVER_RESPONSE_SIZE 8

struct voice_server_config
{
    char ipaddr[INET_ADDRSTRLEN];
    int port;
};

static int sock_fd = -1;
static struct voice_server_config server_config;
static pthread_mutex_t request_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t request_condition = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;
static int recording_requested = 0;
static voice_client_state_t client_state = VOICE_CLIENT_OFFLINE;
static int pending_command = -1;

static void set_client_state(voice_client_state_t state)
{
    pthread_mutex_lock(&state_mutex);
    client_state = state;
    pthread_mutex_unlock(&state_mutex);
}

static void close_socket(void)
{
    if (sock_fd >= 0)
    {
        close(sock_fd);
        sock_fd = -1;
    }
}

/*
 * Try once and return to the caller on failure.  A missing speech server must
 * not terminate the LVGL process: the worker thread will retry in background.
 */
static int tcp_client_connect(const char *ipaddr, int port)
{
    struct sockaddr_in server_addr;

    sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0)
    {
        perror("voice client: socket");
        return -1;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((unsigned short)port);

    if (inet_pton(AF_INET, ipaddr, &server_addr.sin_addr) != 1)
    {
        fprintf(stderr, "voice client: invalid server IP: %s\n", ipaddr);
        close_socket();
        return -1;
    }

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        fprintf(stderr, "voice client: cannot connect to %s:%d: %s\n",
                ipaddr, port, strerror(errno));
        close_socket();
        return -1;
    }

    printf("voice client: connected to %s:%d\n", ipaddr, port);
    return 0;
}

static int send_all(int fd, const void *data, size_t length)
{
    const char *cursor = data;

    while (length > 0)
    {
        ssize_t written = send(fd, cursor, length, MSG_NOSIGNAL);
        if (written < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (written == 0)
        {
            errno = EPIPE;
            return -1;
        }

        cursor += written;
        length -= (size_t)written;
    }
    return 0;
}

static int receive_all(int fd, void *data, size_t length)
{
    char *cursor = data;

    while (length > 0)
    {
        ssize_t received = recv(fd, cursor, length, 0);
        if (received < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (received == 0)
        {
            errno = ECONNRESET;
            return -1;
        }

        cursor += received;
        length -= (size_t)received;
    }
    return 0;
}

static int send_recording(void)
{
    char response[SERVER_RESPONSE_SIZE + 1] = {0};
    char write_buf[128];
    off_t file_length;
    int command_id;
    int fd;
    int filesize;

    set_client_state(VOICE_CLIENT_RECORDING);
    printf("voice client: recording for 4 seconds...\n");
    if (system("arecord -D hw:0,0 -d4 -c2 -r16000 -traw -fS16_LE hehe.pcm") != 0)
    {
        fprintf(stderr, "voice client: recording failed\n");
        return 0;
    }

    set_client_state(VOICE_CLIENT_PROCESSING);

    fd = open("hehe.pcm", O_RDONLY);
    if (fd < 0)
    {
        perror("voice client: open hehe.pcm");
        return 0;
    }

    file_length = lseek(fd, 0, SEEK_END);
    if (file_length < 0 || file_length > INT_MAX || lseek(fd, 0, SEEK_SET) < 0)
    {
        perror("voice client: invalid recording size");
        close(fd);
        return 0;
    }
    filesize = (int)file_length;

    if (send_all(sock_fd, &filesize, sizeof(filesize)) < 0 ||
        receive_all(sock_fd, response, SERVER_RESPONSE_SIZE) < 0)
    {
        perror("voice client: server disconnected");
        close(fd);
        return -1;
    }

    if (strcmp(response, "next!!!!") != 0)
    {
        fprintf(stderr, "voice client: server rejected recording: %s\n", response);
        close(fd);
        return 0;
    }

    for (;;)
    {
        ssize_t count = read(fd, write_buf, sizeof(write_buf));
        if (count < 0)
        {
            if (errno == EINTR)
                continue;
            perror("voice client: read recording");
            close(fd);
            return 0;
        }
        if (count == 0)
            break;
        if (send_all(sock_fd, write_buf, (size_t)count) < 0)
        {
            perror("voice client: server disconnected");
            close(fd);
            return -1;
        }
    }
    close(fd);

    if (receive_all(sock_fd, &command_id, sizeof(command_id)) < 0)
    {
        perror("voice client: server disconnected");
        return -1;
    }

    pthread_mutex_lock(&state_mutex);
    pending_command = command_id;
    pthread_mutex_unlock(&state_mutex);
    printf("voice client: command id=%d\n", command_id);
    return 0;
}

static void *voice_client_thread(void *arg)
{
    struct voice_server_config *config = arg;

    for (;;)
    {
        set_client_state(VOICE_CLIENT_OFFLINE);
        while (tcp_client_connect(config->ipaddr, config->port) < 0)
        {
            sleep(RECONNECT_DELAY_SECONDS);
        }

        for (;;)
        {
            set_client_state(VOICE_CLIENT_READY);

            pthread_mutex_lock(&request_mutex);
            while (!recording_requested)
            {
                pthread_cond_wait(&request_condition, &request_mutex);
            }
            recording_requested = 0;
            pthread_mutex_unlock(&request_mutex);

            if (send_recording() < 0)
                break;
        }

        set_client_state(VOICE_CLIENT_OFFLINE);
        close_socket();
        fprintf(stderr, "voice client: reconnecting in %d seconds\n",
                RECONNECT_DELAY_SECONDS);
        sleep(RECONNECT_DELAY_SECONDS);
    }

    return NULL;
}

void voice_client_request_recording(void)
{
    voice_client_state_t state = voice_client_get_state();
    pthread_mutex_lock(&request_mutex);
    if (state == VOICE_CLIENT_OFFLINE || state == VOICE_CLIENT_READY)
    {
        recording_requested = 1;
        pthread_cond_signal(&request_condition);
    }
    pthread_mutex_unlock(&request_mutex);
}

voice_client_state_t voice_client_get_state(void)
{
    voice_client_state_t state;
    pthread_mutex_lock(&state_mutex);
    state = client_state;
    pthread_mutex_unlock(&state_mutex);
    return state;
}

int voice_client_take_command(void)
{
    int command;
    pthread_mutex_lock(&state_mutex);
    command = pending_command;
    pending_command = -1;
    pthread_mutex_unlock(&state_mutex);
    return command;
}

int tcp_yuyin(void)
{
    const char *ipaddr = getenv("VOICE_SERVER_IP");
    const char *port_text = getenv("VOICE_SERVER_PORT");
    pthread_t thread_id;
    int result;

    if (ipaddr == NULL || *ipaddr == '\0')
    {
        ipaddr = DEFAULT_VOICE_SERVER_IP;
    }

    if (snprintf(server_config.ipaddr, sizeof(server_config.ipaddr), "%s", ipaddr) >=
        (int)sizeof(server_config.ipaddr))
    {
        fprintf(stderr, "voice client: server IP is too long: %s\n", ipaddr);
        return -1;
    }

    server_config.port = DEFAULT_VOICE_SERVER_PORT;
    if (port_text != NULL && *port_text != '\0')
    {
        char *end = NULL;
        long value = strtol(port_text, &end, 10);
        if (*end == '\0' && value > 0 && value <= 65535)
        {
            server_config.port = (int)value;
        }
        else
        {
            fprintf(stderr,
                    "voice client: invalid VOICE_SERVER_PORT '%s', using %d\n",
                    port_text, server_config.port);
        }
    }

    result = pthread_create(&thread_id, NULL, voice_client_thread, &server_config);
    if (result != 0)
    {
        fprintf(stderr, "voice client: cannot create worker thread: %s\n",
                strerror(result));
        return -1;
    }

    pthread_detach(thread_id);
    return 0;
}
