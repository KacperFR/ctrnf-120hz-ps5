#ifndef CTRNF120_PROC_H
#define CTRNF120_PROC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "config.h"

typedef struct {
    pid_t    pid;
    uint32_t app_id;
    char     title_id[16];
    char     proc_name[64];
    uint64_t eboot_base;
} ctrnf_proc_info_t;

/* Find a running CTR Nitro-Fueled process (US/EU or custom_title_id). */
bool proc_find_ctrnf(const ctrnf_config_t *cfg, ctrnf_proc_info_t *out);

/* Check if a previously discovered PID is still alive. */
bool proc_is_alive(pid_t pid);

/* Resolve eboot.bin base address for a target PID via KERN_PROC_VMMAP. */
uint64_t proc_get_eboot_base(pid_t pid);

/* Cross-process memory read/write (uses mdbg with ptrace PT_IO fallback for 14.xx). */
int proc_read_mem(pid_t pid, uint64_t addr, void *buf, size_t len);
int proc_write_mem(pid_t pid, uint64_t addr, const void *buf, size_t len);

#endif /* CTRNF120_PROC_H */
