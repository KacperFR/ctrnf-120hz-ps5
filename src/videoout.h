#ifndef CTRNF120_VIDEOOUT_H
#define CTRNF120_VIDEOOUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool     initialized;
    bool     display_supports_120hz;
    bool     mode_120hz_requested;
    bool     mode_120hz_active;
    int32_t  video_handle;
    int32_t  current_refresh_hz;
    int32_t  last_sce_result;
    char     status_text[160];
} ctrnf_videoout_state_t;

void videoout_init(ctrnf_videoout_state_t *vo);
void videoout_shutdown(ctrnf_videoout_state_t *vo);
void videoout_probe_display(ctrnf_videoout_state_t *vo);

/*
 * Attempt to negotiate 120Hz display output and configure flip-rate cadence.
 * target_flip_rate:
 *   0 -> flip every VBlank (120 FPS at 120Hz, 60 FPS at 60Hz)
 *   1 -> flip every 2nd VBlank (60 FPS at 120Hz, 30 FPS at 60Hz)
 */
int  videoout_apply(ctrnf_videoout_state_t *vo, bool enable_120hz, int target_flip_rate);
int  videoout_restore(ctrnf_videoout_state_t *vo);

#endif /* CTRNF120_VIDEOOUT_H */
