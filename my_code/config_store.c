#include "config_store.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#define DEFAULT_CONFIG_PATH ".lingxi_config"
#define CONFIG_PATH_SIZE 256

static char config_path[CONFIG_PATH_SIZE];

static int valid_pin(const char *pin)
{
    unsigned int index;
    if(pin == NULL || strlen(pin) != 4) return 0;
    for(index = 0; index < 4; index++) {
        if(!isdigit((unsigned char)pin[index])) return 0;
    }
    return 1;
}

const char *app_config_get_path(void)
{
    const char *environment_path;
    if(config_path[0] != '\0') return config_path;

    environment_path = getenv("LINGXI_CONFIG_PATH");
    snprintf(config_path, sizeof(config_path), "%s",
             environment_path != NULL && *environment_path != '\0'
                 ? environment_path
                 : DEFAULT_CONFIG_PATH);
    return config_path;
}

void app_config_defaults(app_config_t *config)
{
    if(config == NULL) return;
    snprintf(config->pin, sizeof(config->pin), "2026");
    config->temperature_automation_enabled = 1;
    config->temperature_threshold_tenths = 280;
    config->tts_enabled = 1;
}

int app_config_load(app_config_t *config)
{
    char line[128];
    FILE *file;

    if(config == NULL) return -1;
    app_config_defaults(config);
    file = fopen(app_config_get_path(), "r");
    if(file == NULL) {
        if(errno != ENOENT) {
            fprintf(stderr, "config: cannot read %s: %s\n",
                    app_config_get_path(), strerror(errno));
            return -1;
        }
        return 0;
    }

    while(fgets(line, sizeof(line), file) != NULL) {
        char value[32];
        int number;
        if(sscanf(line, "pin=%31s", value) == 1 && valid_pin(value)) {
            snprintf(config->pin, sizeof(config->pin), "%s", value);
        }
        else if(sscanf(line, "temperature_automation=%d", &number) == 1) {
            config->temperature_automation_enabled = number != 0;
        }
        else if(sscanf(line, "temperature_threshold_tenths=%d", &number) == 1 &&
                number >= 200 && number <= 400) {
            config->temperature_threshold_tenths = number;
        }
        else if(sscanf(line, "tts=%d", &number) == 1) {
            config->tts_enabled = number != 0;
        }
    }
    fclose(file);
    return 0;
}

int app_config_save(const app_config_t *config)
{
    char temporary_path[CONFIG_PATH_SIZE + 8];
    const char *path = app_config_get_path();
    FILE *file;
    int write_failed = 0;

    if(config == NULL || !valid_pin(config->pin)) return -1;
    if(snprintf(temporary_path, sizeof(temporary_path), "%s.tmp", path) >=
       (int)sizeof(temporary_path)) {
        fprintf(stderr, "config: path is too long\n");
        return -1;
    }

    file = fopen(temporary_path, "w");
    if(file == NULL) {
        fprintf(stderr, "config: cannot write %s: %s\n",
                temporary_path, strerror(errno));
        return -1;
    }
#ifndef _WIN32
    if(fchmod(fileno(file), S_IRUSR | S_IWUSR) != 0) {
        fprintf(stderr, "config: cannot protect %s: %s\n",
                temporary_path, strerror(errno));
    }
#endif

    fprintf(file, "version=1\n");
    fprintf(file, "pin=%s\n", config->pin);
    fprintf(file, "temperature_automation=%d\n",
            config->temperature_automation_enabled ? 1 : 0);
    fprintf(file, "temperature_threshold_tenths=%d\n",
            config->temperature_threshold_tenths);
    fprintf(file, "tts=%d\n", config->tts_enabled ? 1 : 0);

    if(fflush(file) != 0) write_failed = 1;
#ifdef _WIN32
    if(_commit(_fileno(file)) != 0) write_failed = 1;
#else
    if(fsync(fileno(file)) != 0) write_failed = 1;
#endif
    if(fclose(file) != 0) write_failed = 1;
    if(write_failed) {
        fprintf(stderr, "config: cannot flush %s: %s\n",
                temporary_path, strerror(errno));
        remove(temporary_path);
        return -1;
    }
#ifdef _WIN32
    remove(path);
#endif
    if(rename(temporary_path, path) != 0) {
        fprintf(stderr, "config: cannot replace %s: %s\n", path, strerror(errno));
        remove(temporary_path);
        return -1;
    }
    return 0;
}
