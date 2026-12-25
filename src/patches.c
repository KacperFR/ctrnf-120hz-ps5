#include "patches.h"
#include "notify.h"
#include "proc.h"

#include <stdio.h>
#include <string.h>

static const ctrnf_patch_def_t g_patch_defs[PATCH_ID_COUNT] = {
    [PATCH_ID_FPS_UNLOCK] = {
        .name            = "FPS / Double-Buffer VSync Unlock",
        .canonical_vaddr = CTRNF_VA_FPS_UNLOCK,
        /* 41 89 96 88 04 00 00 -> mov dword ptr [r14 + 0x488], edx */
        .patch_bytes     = { 0x41, 0x89, 0x96, 0x88, 0x04, 0x00, 0x00 },
        .len             = 7
    },
    [PATCH_ID_MOTION_BLUR] = {
        .name            = "Disable Motion Blur",
        .canonical_vaddr = CTRNF_VA_MOTION_BLUR,
        /* 90 90 90 90 90 -> 5x NOP */
        .patch_bytes     = { 0x90, 0x90, 0x90, 0x90, 0x90 },
        .len             = 5
    },
    [PATCH_ID_RES_1080P] = {
        .name            = "1080p Performance Mode",
        .canonical_vaddr = CTRNF_VA_RES_1080P,
        /* 84 -> force 1080p render target path */
        .patch_bytes     = { 0x84 },
        .len             = 1
    }
};

void patch_state_reset(ctrnf_patch_state_t *st) {
    if (!st) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->pid = -1;
}

bool patch_is_supported_title(const char *title_id, const ctrnf_config_t *cfg) {
    if (!title_id || title_id[0] == '\0') {
        return false;
    }
    if (strcmp(title_id, "CUSA13795") == 0 || strcmp(title_id, "CUSA14876") == 0) {
        return true;
    }
    if (cfg && cfg->custom_title_id[0] != '\0' &&
        strcmp(title_id, cfg->custom_title_id) == 0) {
        return true;
    }
    return false;
}

static bool bytes_all_same(const uint8_t *buf, size_t len, uint8_t val) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] != val) {
            return false;
        }
    }
    return true;
}

static uint64_t resolve_patch_addr(ctrnf_patch_id_t id, uint64_t eboot_base,
                                   const ctrnf_config_t *cfg) {
    uint64_t vaddr = g_patch_defs[id].canonical_vaddr;
    if (id == PATCH_ID_FPS_UNLOCK && cfg && cfg->fps_vaddr_override != 0) {
        vaddr = cfg->fps_vaddr_override;
    }
    if (vaddr >= CTRNF_CANONICAL_BASE && eboot_base != 0) {
        return eboot_base + (vaddr - CTRNF_CANONICAL_BASE);
    }
    return eboot_base + vaddr;
}

static bool should_patch_be_enabled(ctrnf_patch_id_t id, const ctrnf_config_t *cfg) {
    if (!cfg || !cfg->enabled) {
        return false;
    }
    switch (id) {
        case PATCH_ID_FPS_UNLOCK:
            /* Both 60 FPS (via 120Hz fliprate=1) and 120 FPS (fliprate=0) need the 30 FPS VSync lock removed. */
            return (cfg->fps_mode == FPS_MODE_LOCKED_60 ||
                    cfg->fps_mode == FPS_MODE_UNLOCK_120);
        case PATCH_ID_MOTION_BLUR:
            return cfg->disable_motion_blur;
        case PATCH_ID_RES_1080P:
            return cfg->perf_1080p;
        default:
            return false;
    }
}

static int apply_or_restore_slot(ctrnf_patch_state_t *st, ctrnf_patch_id_t id,
                                 bool want_enabled, const ctrnf_config_t *cfg) {
    const ctrnf_patch_def_t *def = &g_patch_defs[id];
    ctrnf_patch_slot_t *slot = &st->slots[id];
    uint64_t addr = resolve_patch_addr(id, st->eboot_base, cfg);

    if (!slot->has_backup) {
        uint8_t cur[CTRNF_MAX_PATCH_BYTES];
        if (proc_read_mem(st->pid, addr, cur, def->len) != 0) {
            snprintf(st->last_error, sizeof(st->last_error),
                     "Failed to read %s @ 0x%llx", def->name, (unsigned long long)addr);
            log_msg("ERROR: %s", st->last_error);
            return -1;
        }

        /* Sanity check: reject zeroed or INT3-filled unmapped/padding pages */
        if (bytes_all_same(cur, def->len, 0x00) || bytes_all_same(cur, def->len, 0xCC)) {
            snprintf(st->last_error, sizeof(st->last_error),
                     "Safety abort for %s @ 0x%llx (empty/padding bytes - verify AppVer 01.21)",
                     def->name, (unsigned long long)addr);
            log_msg("WARN: %s", st->last_error);
            return -1;
        }

        slot->target_addr = addr;
        slot->len         = def->len;
        memcpy(slot->orig_bytes, cur, def->len);
        slot->has_backup  = true;

        /* Check if already patched from an earlier session */
        if (memcmp(cur, def->patch_bytes, def->len) == 0) {
            slot->is_applied = true;
            log_msg("Patch '%s' already active at 0x%llx", def->name, (unsigned long long)addr);
        }
    }

    if (want_enabled && !slot->is_applied) {
        if (proc_write_mem(st->pid, slot->target_addr, def->patch_bytes, def->len) != 0) {
            snprintf(st->last_error, sizeof(st->last_error),
                     "Failed to write %s @ 0x%llx", def->name, (unsigned long long)slot->target_addr);
            log_msg("ERROR: %s", st->last_error);
            return -1;
        }
        slot->is_applied = true;
        log_msg("Applied '%s' @ 0x%llx (%zu bytes)",
                def->name, (unsigned long long)slot->target_addr, def->len);
    } else if (!want_enabled && slot->is_applied) {
        /* Only restore if we actually captured distinct original bytes */
        if (memcmp(slot->orig_bytes, def->patch_bytes, def->len) != 0) {
            if (proc_write_mem(st->pid, slot->target_addr, slot->orig_bytes, def->len) != 0) {
                snprintf(st->last_error, sizeof(st->last_error),
                         "Failed to restore %s @ 0x%llx", def->name, (unsigned long long)slot->target_addr);
                log_msg("ERROR: %s", st->last_error);
                return -1;
            }
            log_msg("Restored original bytes for '%s' @ 0x%llx",
                    def->name, (unsigned long long)slot->target_addr);
        } else {
            log_msg("WARN: '%s' was already patched before daemon attached; restart game for stock bytes",
                    def->name);
        }
        slot->is_applied = false;
    }

    return 0;
}

int patch_sync_process(ctrnf_patch_state_t *st, pid_t pid, uint64_t eboot_base,
                       const char *title_id, const ctrnf_config_t *cfg) {
    if (!st || !cfg || pid <= 0 || eboot_base == 0) {
        return -1;
    }

    if (st->pid != pid || st->eboot_base != eboot_base) {
        patch_state_reset(st);
        st->pid = pid;
        st->eboot_base = eboot_base;
        snprintf(st->title_id, sizeof(st->title_id), "%s", title_id ? title_id : "");
        log_msg("Attached to %s (PID=%d, eboot_base=0x%llx)",
                st->title_id, (int)pid, (unsigned long long)eboot_base);
    }

    st->last_error[0] = '\0';
    int rc = 0;
    bool any = false;

    for (int i = 0; i < PATCH_ID_COUNT; i++) {
        ctrnf_patch_id_t id = (ctrnf_patch_id_t)i;
        bool want = should_patch_be_enabled(id, cfg);
        if (apply_or_restore_slot(st, id, want, cfg) != 0) {
            rc = -1;
        }
        if (st->slots[i].is_applied) {
            any = true;
        }
    }

    st->any_applied = any;
    return rc;
}

int patch_restore_all(ctrnf_patch_state_t *st) {
    if (!st || st->pid <= 0) {
        return 0;
    }

    ctrnf_config_t disabled_cfg;
    config_set_defaults(&disabled_cfg);
    disabled_cfg.enabled = false;

    int rc = 0;
    for (int i = 0; i < PATCH_ID_COUNT; i++) {
        if (st->slots[i].is_applied) {
            if (apply_or_restore_slot(st, (ctrnf_patch_id_t)i, false, &disabled_cfg) != 0) {
                rc = -1;
            }
        }
    }
    st->any_applied = false;
    return rc;
}
