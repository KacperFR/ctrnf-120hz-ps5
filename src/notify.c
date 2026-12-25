#include "notify.h"
#include "config.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define LOG_RING_LINES 48
#define LOG_LINE_LEN   160

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;

#ifdef __PROSPERO__
extern int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int)
    __attribute__((weak));
#endif

static pthread_mutex_t g_log_lock = PTHREAD_MUTEX_INITIALIZER;
static FILE *g_log_fp = NULL;
static char  g_ring[LOG_RING_LINES][LOG_LINE_LEN];
static int   g_ring_head = 0;
static int   g_ring_count = 0;

void log_init(const char *log_path) {
    pthread_mutex_lock(&g_log_lock);
    (void)mkdir(CTRNF120_DATA_DIR, 0777);
    if (g_log_fp) {
        fclose(g_log_fp);
        g_log_fp = NULL;
    }
    if (log_path) {
        g_log_fp = fopen(log_path, "a");
    }
    pthread_mutex_unlock(&g_log_lock);
}

void log_close(void) {
    pthread_mutex_lock(&g_log_lock);
    if (g_log_fp) {
        fflush(g_log_fp);
        fclose(g_log_fp);
        g_log_fp = NULL;
    }
    pthread_mutex_unlock(&g_log_lock);
}

void log_msg(const char *fmt, ...) {
    char msg[LOG_LINE_LEN - 24];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);

    char line[LOG_LINE_LEN];
    snprintf(line, sizeof(line), "[%02d:%02d:%02d] %s",
             tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec, msg);

    pthread_mutex_lock(&g_log_lock);
    snprintf(g_ring[g_ring_head], LOG_LINE_LEN, "%s", line);
    g_ring_head = (g_ring_head + 1) % LOG_RING_LINES;
    if (g_ring_count < LOG_RING_LINES) {
        g_ring_count++;
    }
    if (g_log_fp) {
        fprintf(g_log_fp, "%s\n", line);
        fflush(g_log_fp);
    }
    fprintf(stdout, "[ctrnf120] %s\n", line);
    fflush(stdout);
    pthread_mutex_unlock(&g_log_lock);
}

size_t log_get_tail(char *out, size_t out_size) {
    if (!out || out_size == 0) {
        return 0;
    }
    out[0] = '\0';

    pthread_mutex_lock(&g_log_lock);
    size_t pos = 0;
    int start = (g_ring_head - g_ring_count + LOG_RING_LINES) % LOG_RING_LINES;
    for (int i = 0; i < g_ring_count; i++) {
        int idx = (start + i) % LOG_RING_LINES;
        int n = snprintf(out + pos, out_size - pos, "%s\n", g_ring[idx]);
        if (n < 0 || (size_t)n >= out_size - pos) {
            break;
        }
        pos += (size_t)n;
    }
    pthread_mutex_unlock(&g_log_lock);
    return pos;
}

void ps5_notify(bool enabled, const char *fmt, ...) {
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);

    log_msg("NOTIFY: %s", text);
    if (!enabled) {
        return;
    }

#ifdef __PROSPERO__
    if (sceKernelSendNotificationRequest) {
        notify_request_t req;
        memset(&req, 0, sizeof(req));
        snprintf(req.message, sizeof(req.message), "%s", text);
        sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    }
#endif
}
