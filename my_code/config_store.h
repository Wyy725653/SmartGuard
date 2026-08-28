#ifndef LINGXI_CONFIG_STORE_H
#define LINGXI_CONFIG_STORE_H

typedef struct {
    char pin[5];
    int temperature_automation_enabled;
    int temperature_threshold_tenths;
    int tts_enabled;
} app_config_t;

void app_config_defaults(app_config_t *config);
int app_config_load(app_config_t *config);
int app_config_save(const app_config_t *config);
const char *app_config_get_path(void);

#endif
