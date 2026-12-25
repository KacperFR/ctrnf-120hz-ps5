#ifndef CTRNF120_WEBUI_H
#define CTRNF120_WEBUI_H

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "patches.h"
#include "videoout.h"

typedef struct {
    pthread_mutex_t        lock;
    ctrnf_config_t         cfg;
    ctrnf_patch_state_t    patch_state;
    ctrnf_videoout_state_t video_state;
    volatile bool          running;
    volatile bool          config_dirty;
    int                    listen_fd;
} ctrnf_app_ctx_t;

int  webui_start(ctrnf_app_ctx_t *ctx, pthread_t *thread_out);
void webui_stop(ctrnf_app_ctx_t *ctx);

/*
 * Client helper used when ctrnf120.elf is launched a second time (e.g. clicking
 * the Homebrew Launcher app icon again): connects to 127.0.0.1:<port> and
 * sends POST /api/toggle (or /api/enable, /api/disable, /api/stop).
 * Returns 0 if an existing daemon handled the request, -1 if no daemon is running.
 */
int  webui_send_local_command(uint16_t port, const char *endpoint,
                              char *resp_buf, size_t resp_size);

#endif /* CTRNF120_WEBUI_H */
