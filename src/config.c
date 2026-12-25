#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void config_set_defaults(ctrnf_config_t *cfg) {
    if (!cfg) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->enabled             = true;
    cfg->force_120hz         = true;
    cfg->fps_mode            = FPS_MODE_UNLOCK_120;
    cfg->disable_motion_blur = true;
    cfg->perf_1080p          = false;
    cfg->notifications       = true;
    cfg->http_port           = CTRNF120_DEFAULT_PORT;
    cfg->poll_interval_ms    = 1000;
    cfg->custom_title_id[0]  = '\0';
    cfg->fps_vaddr_override  = 0;
}

const char *config_fps_mode_str(ctrnf_fps_mode_t mode) {
    switch (mode) {
        case FPS_MODE_STOCK_30:   return "30 FPS (Stock)";
        case FPS_MODE_LOCKED_60:  return "60 FPS (Locked)";
        case FPS_MODE_UNLOCK_120: return "120 FPS (Unlocked)";
        default:                  return "Unknown";
    }
}

static char *trim_whitespace(char *s) {
    while (*s && isspace((unsigned char)*s)) {
        s++;
    }
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
    return s;
}

static bool parse_bool(const char *val) {
    if (!val) {
        return false;
    }
    if (strcmp(val, "1") == 0 || strcmp(val, "true") == 0 ||
        strcmp(val, "TRUE") == 0 || strcmp(val, "yes") == 0 ||
        strcmp(val, "on") == 0) {
        return true;
    }
    return false;
}

int config_load(ctrnf_config_t *cfg, const char *path) {
    if (!cfg || !path) {
        return -1;
    }

    config_set_defaults(cfg);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        return -1;
    }

    char line[256];
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *p = trim_whitespace(line);
        if (*p == '\0' || *p == '#' || *p == ';' || *p == '[') {
            continue;
        }

        char *eq = strchr(p, '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        char *key = trim_whitespace(p);
        char *val = trim_whitespace(eq + 1);

        if (strcmp(key, "enabled") == 0) {
            cfg->enabled = parse_bool(val);
        } else if (strcmp(key, "force_120hz") == 0) {
            cfg->force_120hz = parse_bool(val);
        } else if (strcmp(key, "fps_mode") == 0) {
            int m = atoi(val);
            if (m >= FPS_MODE_STOCK_30 && m <= FPS_MODE_UNLOCK_120) {
                cfg->fps_mode = (ctrnf_fps_mode_t)m;
            }
        } else if (strcmp(key, "disable_motion_blur") == 0) {
            cfg->disable_motion_blur = parse_bool(val);
        } else if (strcmp(key, "perf_1080p") == 0) {
            cfg->perf_1080p = parse_bool(val);
        } else if (strcmp(key, "notifications") == 0) {
            cfg->notifications = parse_bool(val);
        } else if (strcmp(key, "http_port") == 0) {
            long port = strtol(val, NULL, 10);
            if (port >= 1024 && port <= 65535) {
                cfg->http_port = (uint16_t)port;
            }
        } else if (strcmp(key, "poll_interval_ms") == 0) {
            unsigned long ms = strtoul(val, NULL, 10);
            if (ms >= 250 && ms <= 10000) {
                cfg->poll_interval_ms = (uint32_t)ms;
            }
        } else if (strcmp(key, "custom_title_id") == 0) {
            snprintf(cfg->custom_title_id, sizeof(cfg->custom_title_id), "%s", val);
        } else if (strcmp(key, "fps_vaddr_override") == 0) {
            cfg->fps_vaddr_override = strtoull(val, NULL, 0);
        }
    }

    fclose(fp);
    return 0;
}

int config_save(const ctrnf_config_t *cfg, const char *path) {
    if (!cfg || !path) {
        return -1;
    }

    /* Ensure /data/ctrnf120 exists (ignore EEXIST). */
    (void)mkdir(CTRNF120_DATA_DIR, 0777);

    FILE *fp = fopen(path, "w");
    if (!fp) {
        return -1;
    }

    fprintf(fp, "# CTR Nitro-Fueled 120Hz / 120FPS Payload Configuration (PS5 14.xx)\n");
    fprintf(fp, "enabled=%d\n", cfg->enabled ? 1 : 0);
    fprintf(fp, "force_120hz=%d\n", cfg->force_120hz ? 1 : 0);
    fprintf(fp, "fps_mode=%d\n", (int)cfg->fps_mode);
    fprintf(fp, "disable_motion_blur=%d\n", cfg->disable_motion_blur ? 1 : 0);
    fprintf(fp, "perf_1080p=%d\n", cfg->perf_1080p ? 1 : 0);
    fprintf(fp, "notifications=%d\n", cfg->notifications ? 1 : 0);
    fprintf(fp, "http_port=%u\n", (unsigned)cfg->http_port);
    fprintf(fp, "poll_interval_ms=%u\n", (unsigned)cfg->poll_interval_ms);
    fprintf(fp, "custom_title_id=%s\n", cfg->custom_title_id);
    fprintf(fp, "fps_vaddr_override=0x%llx\n", (unsigned long long)cfg->fps_vaddr_override);

    fclose(fp);
    return 0;
}
