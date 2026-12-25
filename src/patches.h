#ifndef CTRNF120_PATCHES_H
#define CTRNF120_PATCHES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "config.h"

/*
 * Crash Team Racing Nitro-Fueled (PS4 BC on PS5)
 * Verified target build: AppVer 01.21 (eboot.bin, canonical image base 0x00400000)
 *
 * Known Title IDs:
 *   CUSA13795 - Americas (US)
 *   CUSA14876 - Europe (EU)
 *
 * Patch notes:
 *   - 0x017a9d90 (RVA 0x013a9d90):
 *       41 89 96 88 04 00 00  ->  mov dword ptr [r14 + 0x488], edx
 *       Removes double-buffered VSync / flip-rate lock (flipRate = 0).
 *       In 60Hz output this runs at 60 FPS; in 120Hz output it runs up to 120 FPS.
 *   - 0x00ef0f52 (RVA 0x00af0f52):
 *       90 90 90 90 90        ->  5x NOP (Disable Motion Blur)
 *   - 0x017a9db3 (RVA 0x013a9db3):
 *       84                    ->  1080p Resolution Mode (helps maintain 120 FPS)
 */

#define CTRNF_CANONICAL_BASE    0x00400000ULL
#define CTRNF_VA_FPS_UNLOCK     0x017a9d90ULL
#define CTRNF_VA_MOTION_BLUR    0x00ef0f52ULL
#define CTRNF_VA_RES_1080P      0x017a9db3ULL

#define CTRNF_MAX_PATCH_BYTES   16

typedef enum {
    PATCH_ID_FPS_UNLOCK = 0,
    PATCH_ID_MOTION_BLUR,
    PATCH_ID_RES_1080P,
    PATCH_ID_COUNT
} ctrnf_patch_id_t;

typedef struct {
    const char *name;
    uint64_t    canonical_vaddr;
    uint8_t     patch_bytes[CTRNF_MAX_PATCH_BYTES];
    size_t      len;
} ctrnf_patch_def_t;

typedef struct {
    bool     has_backup;
    bool     is_applied;
    uint64_t target_addr;
    uint8_t  orig_bytes[CTRNF_MAX_PATCH_BYTES];
    size_t   len;
} ctrnf_patch_slot_t;

typedef struct {
    pid_t              pid;
    uint64_t           eboot_base;
    char               title_id[16];
    ctrnf_patch_slot_t slots[PATCH_ID_COUNT];
    bool               any_applied;
    char               last_error[128];
} ctrnf_patch_state_t;

void patch_state_reset(ctrnf_patch_state_t *st);
bool patch_is_supported_title(const char *title_id, const ctrnf_config_t *cfg);
int  patch_sync_process(ctrnf_patch_state_t *st, pid_t pid, uint64_t eboot_base,
                        const char *title_id, const ctrnf_config_t *cfg);
int  patch_restore_all(ctrnf_patch_state_t *st);

#endif /* CTRNF120_PATCHES_H */
