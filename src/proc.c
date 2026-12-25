#include "proc.h"
#include "notify.h"
#include "patches.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#ifdef __PROSPERO__
#include <dlfcn.h>
#include <sys/ptrace.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>

typedef struct {
    uint32_t app_id;
    uint32_t unknown1;
    char     title_id[10];
    char     unknown2[0x36];
} sce_app_info_t;

extern int sceKernelGetAppInfo(pid_t pid, sce_app_info_t *info) __attribute__((weak));
#endif

static bool get_pid_title_id(pid_t pid, char *title_out, size_t title_size, uint32_t *app_id_out) {
    if (!title_out || title_size == 0) {
        return false;
    }
    title_out[0] = '\0';
    if (app_id_out) {
        *app_id_out = 0;
    }

#ifdef __PROSPERO__
    /* Primary: kernel helper if present in ps5-payload-sdk, or sceKernelGetAppInfo */
    if (sceKernelGetAppInfo) {
        sce_app_info_t info;
        memset(&info, 0, sizeof(info));
        if (sceKernelGetAppInfo(pid, &info) == 0 && info.title_id[0] != '\0') {
            snprintf(title_out, title_size, "%.9s", info.title_id);
            if (app_id_out) {
                *app_id_out = info.app_id;
            }
            return true;
        }
    }
#else
    (void)pid;
#endif
    return false;
}

bool proc_is_alive(pid_t pid) {
    if (pid <= 0) {
        return false;
    }
    if (kill(pid, 0) == 0) {
        return true;
    }
    return (errno == EPERM);
}

uint64_t proc_get_eboot_base(pid_t pid) {
#ifdef __PROSPERO__
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, (int)pid };
    size_t len = 0;

    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0 || len == 0) {
        log_msg("WARN: KERN_PROC_VMMAP size query failed for PID %d (errno=%d)", (int)pid, errno);
        return CTRNF_CANONICAL_BASE;
    }

    /* Add headroom because vmmap can grow slightly between the two sysctl calls */
    len += len / 4 + 4096;
    uint8_t *buf = (uint8_t *)malloc(len);
    if (!buf) {
        return CTRNF_CANONICAL_BASE;
    }

    if (sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
        log_msg("WARN: KERN_PROC_VMMAP read failed for PID %d (errno=%d)", (int)pid, errno);
        free(buf);
        return CTRNF_CANONICAL_BASE;
    }

    uint64_t first_exec_base = 0;
    uint64_t eboot_base = 0;
    size_t off = 0;

    while (off + sizeof(struct kinfo_vmentry) <= len) {
        struct kinfo_vmentry *kve = (struct kinfo_vmentry *)(buf + off);
        if (kve->kve_structsize <= 0) {
            break;
        }

        if ((kve->kve_protection & KVME_PROT_EXEC) != 0) {
            if (first_exec_base == 0) {
                first_exec_base = (uint64_t)kve->kve_start;
            }
            if (strstr(kve->kve_path, "eboot.bin") != NULL) {
                eboot_base = (uint64_t)kve->kve_start;
                break;
            }
        }

        off += (size_t)kve->kve_structsize;
    }

    free(buf);

    if (eboot_base != 0) {
        return eboot_base;
    }
    if (first_exec_base != 0) {
        return first_exec_base;
    }
    return CTRNF_CANONICAL_BASE;
#else
    (void)pid;
    return CTRNF_CANONICAL_BASE;
#endif
}

bool proc_find_ctrnf(const ctrnf_config_t *cfg, ctrnf_proc_info_t *out) {
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->pid = -1;

#ifdef __PROSPERO__
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t len = 0;

    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0 || len == 0) {
        return false;
    }

    len += len / 4 + 4096;
    uint8_t *buf = (uint8_t *)malloc(len);
    if (!buf) {
        return false;
    }

    if (sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
        free(buf);
        return false;
    }

    bool found = false;
    size_t off = 0;
    while (off + sizeof(struct kinfo_proc) <= len) {
        struct kinfo_proc *kp = (struct kinfo_proc *)(buf + off);
        if (kp->ki_structsize <= 0) {
            break;
        }

        char tid[16];
        uint32_t app_id = 0;
        if (get_pid_title_id(kp->ki_pid, tid, sizeof(tid), &app_id)) {
            if (patch_is_supported_title(tid, cfg)) {
                out->pid = kp->ki_pid;
                out->app_id = app_id;
                snprintf(out->title_id, sizeof(out->title_id), "%s", tid);
                snprintf(out->proc_name, sizeof(out->proc_name), "%s", kp->ki_comm);
                out->eboot_base = proc_get_eboot_base(kp->ki_pid);
                found = true;
                break;
            }
        }

        off += (size_t)kp->ki_structsize;
    }

    free(buf);
    return found;
#else
    (void)cfg;
    return false;
#endif
}

#ifdef __PROSPERO__
static int ptrace_rw_fallback(pid_t pid, uint64_t addr, void *buf, size_t len, bool is_write) {
    if (ptrace(PT_ATTACH, pid, NULL, 0) != 0) {
        return -1;
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        (void)ptrace(PT_DETACH, pid, NULL, 0);
        return -1;
    }

    struct ptrace_io_desc iod;
    memset(&iod, 0, sizeof(iod));
    iod.piod_op   = is_write ? PIOD_WRITE_I : PIOD_READ_D;
    iod.piod_offs = (void *)(uintptr_t)addr;
    iod.piod_addr = buf;
    iod.piod_len  = len;

    int rc = ptrace(PT_IO, pid, (caddr_t)&iod, 0);
    (void)ptrace(PT_DETACH, pid, NULL, 0);

    if (rc != 0 || iod.piod_len != len) {
        return -1;
    }
    return 0;
}
#endif

int proc_read_mem(pid_t pid, uint64_t addr, void *buf, size_t len) {
    if (pid <= 0 || !buf || len == 0) {
        return -1;
    }

#ifdef __PROSPERO__
    /* Primary: ps5-payload-sdk mdbg_copyout */
    if (mdbg_copyout(pid, (intptr_t)addr, buf, len) == 0) {
        return 0;
    }
    /* Fallback for 14.xx setups where mdbg syscall is restricted */
    return ptrace_rw_fallback(pid, addr, buf, len, false);
#else
    (void)addr;
    return -1;
#endif
}

int proc_write_mem(pid_t pid, uint64_t addr, const void *buf, size_t len) {
    if (pid <= 0 || !buf || len == 0) {
        return -1;
    }

#ifdef __PROSPERO__
    /* Primary: ps5-payload-sdk mdbg_copyin */
    if (mdbg_copyin(pid, buf, (intptr_t)addr, len) == 0) {
        return 0;
    }
    /* Fallback for 14.xx setups where mdbg syscall is restricted */
    return ptrace_rw_fallback(pid, addr, (void *)buf, len, true);
#else
    (void)addr;
    return -1;
#endif
}
