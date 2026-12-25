#include "videoout.h"
#include "notify.h"

#include <stdio.h>
#include <string.h>

#ifdef __PROSPERO__
#include <dlfcn.h>

#define SCE_VIDEO_OUT_BUS_TYPE_MAIN              0
#define SCE_VIDEO_OUT_DEVICE_CAPABILITY_120HZ    (1ULL << 1)
#define SCE_VIDEO_OUT_REFRESH_RATE_59_94HZ       3
#define SCE_VIDEO_OUT_REFRESH_RATE_119_88HZ      6

typedef struct {
    uint64_t capability;
    uint8_t  reserved[56];
} sce_video_out_device_cap_t;

typedef struct {
    uint32_t full_width;
    uint32_t full_height;
    uint32_t pane_width;
    uint32_t pane_height;
    uint64_t refresh_rate;
    float    screen_size_in_inch;
    uint16_t flags;
    uint16_t reserved0;
    uint32_t reserved1[3];
} sce_video_out_res_status_t;

typedef struct {
    uint32_t size;
    uint32_t flags;
    uint32_t output_mode;
    uint32_t color_space;
    uint32_t reserved[12];
} sce_video_out_config_opt_t;

typedef int32_t (*fn_vo_open_t)(int32_t user_id, int32_t bus_type, int32_t index, const void *param);
typedef int32_t (*fn_vo_close_t)(int32_t handle);
typedef int32_t (*fn_vo_set_flip_rate_t)(int32_t handle, int32_t rate);
typedef int32_t (*fn_vo_get_res_status_t)(int32_t handle, sce_video_out_res_status_t *status);
typedef int32_t (*fn_vo_get_dev_cap_t)(int32_t handle, sce_video_out_device_cap_t *cap);
typedef int32_t (*fn_vo_config_mode_ex_t)(int32_t handle, const sce_video_out_config_opt_t *opt);

static void                  *g_vo_lib = NULL;
static fn_vo_open_t           g_vo_open = NULL;
static fn_vo_close_t          g_vo_close = NULL;
static fn_vo_set_flip_rate_t  g_vo_set_flip_rate = NULL;
static fn_vo_get_res_status_t g_vo_get_res_status = NULL;
static fn_vo_get_dev_cap_t    g_vo_get_dev_cap = NULL;
static fn_vo_config_mode_ex_t g_vo_config_mode_ex = NULL;

static int refresh_enum_to_hz(uint64_t r) {
    switch (r) {
        case SCE_VIDEO_OUT_REFRESH_RATE_119_88HZ: return 120;
        case SCE_VIDEO_OUT_REFRESH_RATE_59_94HZ:  return 60;
        default:                                  return 60;
    }
}
#endif

void videoout_init(ctrnf_videoout_state_t *vo) {
    if (!vo) {
        return;
    }
    memset(vo, 0, sizeof(*vo));
    vo->video_handle = -1;
    vo->current_refresh_hz = 60;
    snprintf(vo->status_text, sizeof(vo->status_text), "Initializing libSceVideoOut...");

#ifdef __PROSPERO__
    if (!g_vo_lib) {
        g_vo_lib = dlopen("libSceVideoOut.sprx", RTLD_LAZY);
        if (!g_vo_lib) {
            g_vo_lib = dlopen("/system/common/lib/libSceVideoOut.sprx", RTLD_LAZY);
        }
    }

    if (!g_vo_lib) {
        snprintf(vo->status_text, sizeof(vo->status_text),
                 "libSceVideoOut.sprx unavailable (fallback to game patch only)");
        log_msg("WARN: %s", vo->status_text);
        return;
    }

    g_vo_open           = (fn_vo_open_t)dlsym(g_vo_lib, "sceVideoOutOpen");
    g_vo_close          = (fn_vo_close_t)dlsym(g_vo_lib, "sceVideoOutClose");
    g_vo_set_flip_rate  = (fn_vo_set_flip_rate_t)dlsym(g_vo_lib, "sceVideoOutSetFlipRate");
    g_vo_get_res_status = (fn_vo_get_res_status_t)dlsym(g_vo_lib, "sceVideoOutGetResolutionStatus");
    g_vo_get_dev_cap    = (fn_vo_get_dev_cap_t)dlsym(g_vo_lib, "sceVideoOutGetDeviceCapabilityInfo");
    g_vo_config_mode_ex = (fn_vo_config_mode_ex_t)dlsym(g_vo_lib, "sceVideoOutConfigureOutputModeEx");

    vo->initialized = (g_vo_open != NULL && g_vo_close != NULL);
    if (!vo->initialized) {
        snprintf(vo->status_text, sizeof(vo->status_text),
                 "Failed to resolve core sceVideoOutOpen/Close symbols");
        log_msg("WARN: %s", vo->status_text);
        return;
    }

    videoout_probe_display(vo);
#else
    snprintf(vo->status_text, sizeof(vo->status_text), "Host stub (non-PS5 build)");
#endif
}

void videoout_probe_display(ctrnf_videoout_state_t *vo) {
    if (!vo || !vo->initialized) {
        return;
    }

#ifdef __PROSPERO__
    int32_t handle = vo->video_handle;
    bool temp_open = false;

    if (handle < 0 && g_vo_open) {
        handle = g_vo_open(0xFF /* SCE_USER_SERVICE_USER_ID_SYSTEM */,
                           SCE_VIDEO_OUT_BUS_TYPE_MAIN, 0, NULL);
        if (handle >= 0) {
            temp_open = true;
        }
    }

    if (handle < 0) {
        vo->last_sce_result = handle;
        snprintf(vo->status_text, sizeof(vo->status_text),
                 "VideoOut handle owned by foreground app (rc=0x%08x); PS5 120Hz Auto required",
                 (unsigned)handle);
        log_msg("INFO: %s", vo->status_text);
        return;
    }

    if (g_vo_get_dev_cap) {
        sce_video_out_device_cap_t cap;
        memset(&cap, 0, sizeof(cap));
        int32_t rc = g_vo_get_dev_cap(handle, &cap);
        if (rc == 0) {
            vo->display_supports_120hz = (cap.capability & SCE_VIDEO_OUT_DEVICE_CAPABILITY_120HZ) != 0;
        }
    }

    if (g_vo_get_res_status) {
        sce_video_out_res_status_t st;
        memset(&st, 0, sizeof(st));
        if (g_vo_get_res_status(handle, &st) == 0) {
            vo->current_refresh_hz = refresh_enum_to_hz(st.refresh_rate);
            if (vo->current_refresh_hz >= 120) {
                vo->display_supports_120hz = true;
                vo->mode_120hz_active = true;
            }
        }
    }

    snprintf(vo->status_text, sizeof(vo->status_text),
             "Display probed: %dHz active, 120Hz capable=%s",
             vo->current_refresh_hz, vo->display_supports_120hz ? "yes" : "unknown/no");
    log_msg("INFO: %s", vo->status_text);

    if (temp_open && g_vo_close) {
        g_vo_close(handle);
    }
#endif
}

int videoout_apply(ctrnf_videoout_state_t *vo, bool enable_120hz, int target_flip_rate) {
    if (!vo) {
        return -1;
    }
    vo->mode_120hz_requested = enable_120hz;

    if (!vo->initialized) {
        return 0;
    }

#ifdef __PROSPERO__
    if (vo->video_handle < 0 && g_vo_open) {
        vo->video_handle = g_vo_open(0xFF, SCE_VIDEO_OUT_BUS_TYPE_MAIN, 0, NULL);
    }

    if (vo->video_handle < 0) {
        vo->last_sce_result = vo->video_handle;
        snprintf(vo->status_text, sizeof(vo->status_text),
                 "Foreground game owns VideoOut (0x%08x); rely on PS5 120Hz Auto + eboot fliprate patch",
                 (unsigned)vo->video_handle);
        log_msg("INFO: %s", vo->status_text);
        return 0;
    }

    if (enable_120hz && g_vo_config_mode_ex) {
        sce_video_out_config_opt_t opt;
        memset(&opt, 0, sizeof(opt));
        opt.size = sizeof(opt);
        /* Request 120Hz high-refresh container; PS5 falls back cleanly if unsupported */
        opt.flags = 1;
        opt.output_mode = SCE_VIDEO_OUT_REFRESH_RATE_119_88HZ;

        int32_t rc = g_vo_config_mode_ex(vo->video_handle, &opt);
        vo->last_sce_result = rc;
        if (rc == 0) {
            vo->mode_120hz_active = true;
            vo->current_refresh_hz = 120;
            snprintf(vo->status_text, sizeof(vo->status_text),
                     "120Hz VideoOut negotiated (flipRate=%d)", target_flip_rate);
            log_msg("INFO: %s", vo->status_text);
        } else {
            vo->mode_120hz_active = false;
            snprintf(vo->status_text, sizeof(vo->status_text),
                     "120Hz VideoOut request returned 0x%08x (60Hz fallback active; check PS5 120Hz Auto)",
                     (unsigned)rc);
            log_msg("WARN: %s", vo->status_text);
        }
    } else if (!enable_120hz) {
        vo->mode_120hz_active = false;
        vo->current_refresh_hz = 60;
        snprintf(vo->status_text, sizeof(vo->status_text),
                 "120Hz mode disabled (standard 60Hz output)");
    }

    if (g_vo_set_flip_rate && target_flip_rate >= 0) {
        (void)g_vo_set_flip_rate(vo->video_handle, target_flip_rate);
    }

    return 0;
#else
    (void)target_flip_rate;
    return 0;
#endif
}

int videoout_restore(ctrnf_videoout_state_t *vo) {
    if (!vo) {
        return 0;
    }
    vo->mode_120hz_requested = false;
    vo->mode_120hz_active = false;

#ifdef __PROSPERO__
    if (vo->video_handle >= 0 && g_vo_close) {
        if (g_vo_set_flip_rate) {
            (void)g_vo_set_flip_rate(vo->video_handle, 0);
        }
        g_vo_close(vo->video_handle);
        vo->video_handle = -1;
    }
    vo->current_refresh_hz = 60;
    snprintf(vo->status_text, sizeof(vo->status_text), "VideoOut restored to system default");
    log_msg("INFO: %s", vo->status_text);
#endif
    return 0;
}

void videoout_shutdown(ctrnf_videoout_state_t *vo) {
    videoout_restore(vo);
#ifdef __PROSPERO__
    if (g_vo_lib) {
        dlclose(g_vo_lib);
        g_vo_lib = NULL;
    }
#endif
}
