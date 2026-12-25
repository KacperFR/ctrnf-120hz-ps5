#ifndef CTRNF120_CONFIG_H
#define CTRNF120_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#define CTRNF120_VERSION      "1.0.0"
#define CTRNF120_DATA_DIR     "/data/ctrnf120"
#define CTRNF120_CONFIG_PATH  "/data/ctrnf120/config.ini"
#define CTRNF120_LOG_PATH     "/data/ctrnf120/ctrnf120.log"
#define CTRNF120_DEFAULT_PORT 6120

typedef enum {
    FPS_MODE_STOCK_30  = 0,
    FPS_MODE_LOCKED_60 = 1,
    FPS_MODE_UNLOCK_120 = 2
} ctrnf_fps_mode_t;

typedef struct {
    bool             enabled;             /* Master switch (Enable / Disable all patches) */
    bool             force_120hz;         /* Request 120Hz display output via libSceVideoOut */
    ctrnf_fps_mode_t fps_mode;            /* 0=Stock 30, 1=60 FPS, 2=120 FPS Unlock */
    bool             disable_motion_blur; /* Patch 0x00ef0f52 (recommended at 120 FPS) */
    bool             perf_1080p;          /* Patch 0x017a9db3 (1080p mode for steadier 120 FPS) */
    bool             notifications;       /* Show PS5 system toast notifications */
    uint16_t         http_port;           /* Embedded Web UI & toggle API port (default 6120) */
    uint32_t         poll_interval_ms;    /* Process scan interval in milliseconds */
    char             custom_title_id[16]; /* Optional extra Title ID override (e.g. CUSAxxxxx) */
    uint64_t         fps_vaddr_override;  /* Optional custom eboot VA (0 = use built-in 0x017a9d90) */
} ctrnf_config_t;

void config_set_defaults(ctrnf_config_t *cfg);
int  config_load(ctrnf_config_t *cfg, const char *path);
int  config_save(const ctrnf_config_t *cfg, const char *path);
const char *config_fps_mode_str(ctrnf_fps_mode_t mode);

#endif /* CTRNF120_CONFIG_H */
