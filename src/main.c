#include "config.h"
#include "notify.h"
#include "patches.h"
#include "proc.h"
#include "videoout.h"
#include "webui.h"

#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static ctrnf_app_ctx_t g_ctx;

static void handle_signal(int sig) {
    (void)sig;
    g_ctx.running = false;
}

static int target_flip_rate_for_cfg(const ctrnf_config_t *cfg) {
    if (!cfg || !cfg->enabled) {
        return 0;
    }
    switch (cfg->fps_mode) {
        case FPS_MODE_UNLOCK_120: return 0; /* Every VBlank: 120 FPS @ 120Hz */
        case FPS_MODE_LOCKED_60:  return cfg->force_120hz ? 1 : 0;
        case FPS_MODE_STOCK_30:
        default:                  return 1;
    }
}

int main(int argc, char **argv) {
    memset(&g_ctx, 0, sizeof(g_ctx));
    pthread_mutex_init(&g_ctx.lock, NULL);
    g_ctx.listen_fd = -1;
    g_ctx.running = true;

    config_set_defaults(&g_ctx.cfg);
    (void)config_load(&g_ctx.cfg, CTRNF120_CONFIG_PATH);

    const char *cli_endpoint = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--toggle") == 0) {
            cli_endpoint = "/api/toggle";
        } else if (strcmp(argv[i], "--enable") == 0) {
            cli_endpoint = "/api/enable";
        } else if (strcmp(argv[i], "--disable") == 0) {
            cli_endpoint = "/api/disable";
        } else if (strcmp(argv[i], "--stop") == 0) {
            cli_endpoint = "/api/stop";
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            long p = strtol(argv[++i], NULL, 10);
            if (p >= 1024 && p <= 65535) {
                g_ctx.cfg.http_port = (uint16_t)p;
            }
        }
    }

    /*
     * Single-instance Homebrew App behavior:
     * If the daemon is already running on localhost:<port>, re-launching the ELF
     * (e.g., clicking the Homebrew Launcher app tile again) toggles ON/OFF cleanly
     * instead of spawning a duplicate daemon!
     */
    char resp[512];
    const char *probe_ep = cli_endpoint ? cli_endpoint : "/api/toggle";
    if (webui_send_local_command(g_ctx.cfg.http_port, probe_ep, resp, sizeof(resp)) == 0) {
        printf("[ctrnf120] Sent %s to running daemon on port %u\n",
               probe_ep, (unsigned)g_ctx.cfg.http_port);
        pthread_mutex_destroy(&g_ctx.lock);
        return 0;
    }

    if (cli_endpoint && strcmp(cli_endpoint, "/api/stop") == 0) {
        printf("[ctrnf120] No running daemon found on port %u.\n",
               (unsigned)g_ctx.cfg.http_port);
        pthread_mutex_destroy(&g_ctx.lock);
        return 0;
    }

    if (cli_endpoint && strcmp(cli_endpoint, "/api/disable") == 0) {
        g_ctx.cfg.enabled = false;
    } else if (cli_endpoint && strcmp(cli_endpoint, "/api/enable") == 0) {
        g_ctx.cfg.enabled = true;
    }

    log_init(CTRNF120_LOG_PATH);
    log_msg("Starting CTR NF 120Hz/120FPS Payload v%s (PS5 14.xx)", CTRNF120_VERSION);
    (void)config_save(&g_ctx.cfg, CTRNF120_CONFIG_PATH);

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);
    signal(SIGPIPE, SIG_IGN);

    patch_state_reset(&g_ctx.patch_state);
    videoout_init(&g_ctx.video_state);

    pthread_t web_thread;
    bool web_started = (webui_start(&g_ctx, &web_thread) == 0);

    ps5_notify(g_ctx.cfg.notifications,
               "CTR NF 120Hz v%s: %s (UI :%u)",
               CTRNF120_VERSION,
               g_ctx.cfg.enabled ? "ENABLED" : "DISABLED",
               (unsigned)g_ctx.cfg.http_port);

    pid_t tracked_pid = -1;
    uint64_t tracked_base = 0;
    char tracked_title[16] = {0};
    bool announced_attach = false;

    while (g_ctx.running) {
        ctrnf_config_t cfg_snap;
        bool dirty = false;

        pthread_mutex_lock(&g_ctx.lock);
        cfg_snap = g_ctx.cfg;
        dirty = g_ctx.config_dirty;
        g_ctx.config_dirty = false;
        pthread_mutex_unlock(&g_ctx.lock);

        /* Check if previously tracked CTR NF process exited */
        if (tracked_pid > 0 && !proc_is_alive(tracked_pid)) {
            log_msg("CTR NF process PID %d exited; resetting state", (int)tracked_pid);
            tracked_pid = -1;
            tracked_base = 0;
            tracked_title[0] = '\0';
            announced_attach = false;

            pthread_mutex_lock(&g_ctx.lock);
            patch_state_reset(&g_ctx.patch_state);
            videoout_restore(&g_ctx.video_state);
            pthread_mutex_unlock(&g_ctx.lock);
        }

        /* Scan for CTR NF if not currently attached */
        if (tracked_pid <= 0) {
            ctrnf_proc_info_t info;
            if (proc_find_ctrnf(&cfg_snap, &info)) {
                tracked_pid = info.pid;
                tracked_base = info.eboot_base;
                snprintf(tracked_title, sizeof(tracked_title), "%s", info.title_id);
                dirty = true;
                announced_attach = false;
            }
        }

        /* Apply or restore patches + 120Hz VideoOut when attached and dirty */
        if (tracked_pid > 0 && dirty) {
            pthread_mutex_lock(&g_ctx.lock);
            if (cfg_snap.enabled) {
                videoout_apply(&g_ctx.video_state,
                               cfg_snap.force_120hz,
                               target_flip_rate_for_cfg(&cfg_snap));
            } else {
                videoout_restore(&g_ctx.video_state);
            }

            int prc = patch_sync_process(&g_ctx.patch_state,
                                         tracked_pid,
                                         tracked_base,
                                         tracked_title,
                                         &cfg_snap);
            bool applied = g_ctx.patch_state.any_applied;
            pthread_mutex_unlock(&g_ctx.lock);

            if (!announced_attach) {
                announced_attach = true;
                if (cfg_snap.enabled && prc == 0 && applied) {
                    ps5_notify(cfg_snap.notifications,
                               "CTR NF (%s): %s + %s",
                               tracked_title,
                               config_fps_mode_str(cfg_snap.fps_mode),
                               cfg_snap.force_120hz ? "120Hz Mode" : "60Hz Mode");
                } else if (cfg_snap.enabled && prc != 0) {
                    ps5_notify(cfg_snap.notifications,
                               "CTR NF (%s) patch warning — check :%u log",
                               tracked_title, (unsigned)cfg_snap.http_port);
                }
            }
        }

        usleep(cfg_snap.poll_interval_ms * 1000U);
    }

    log_msg("Shutting down daemon cleanly...");
    pthread_mutex_lock(&g_ctx.lock);
    if (tracked_pid > 0 && proc_is_alive(tracked_pid)) {
        (void)patch_restore_all(&g_ctx.patch_state);
    }
    videoout_shutdown(&g_ctx.video_state);
    pthread_mutex_unlock(&g_ctx.lock);

    webui_stop(&g_ctx);
    if (web_started) {
        pthread_join(web_thread, NULL);
    }

    ps5_notify(g_ctx.cfg.notifications, "CTR NF 120Hz Daemon Stopped (Stock Restored)");
    log_close();
    pthread_mutex_destroy(&g_ctx.lock);
    return 0;
}
