#ifndef CTRNF120_NOTIFY_H
#define CTRNF120_NOTIFY_H

#include <stdbool.h>
#include <stddef.h>

void log_init(const char *log_path);
void log_close(void);
void log_msg(const char *fmt, ...);
size_t log_get_tail(char *out, size_t out_size);

void ps5_notify(bool enabled, const char *fmt, ...);

#endif /* CTRNF120_NOTIFY_H */
