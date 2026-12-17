#ifndef KFX2_PLAYER_H
#define KFX2_PLAYER_H

#include "kfx2.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Reference runtime. All calls on one serialized thread. */
typedef struct KfxPlayer KfxPlayer;

enum {
    KFX_PLAYER_ERROR = -1,
    KFX_PLAYER_IDLE = 0,
    KFX_PLAYER_VISIBLE = 1
};

KfxPlayer *kfx_player_create(void);
void kfx_player_destroy(KfxPlayer *p);

/* Replace the current track. Failure leaves the player stopped. */
int kfx_player_start(KfxPlayer *p, const Kfx2Path *path, Kfx2Info *info);
void kfx_player_stop(KfxPlayer *p);

/* music_ms is supplied by the host audio or scene clock.
   Negative times, empty frames, and end of track return IDLE.
   Pause = pass the same music_ms. Seek = pass the new position.
   The returned pixels belong to the decoder. Copy or consume immediately. */
int kfx_player_sample(KfxPlayer *p, int64_t music_ms, Kfx2Frame *out);

/* Optional software renderer for a freshly rendered, opaque 1280x720 BGRA
   game surface. No scaling. For a GPU backend, use kfx_player_sample instead.
   Validate destination length and pitch before writing. */
int kfx_player_composite(KfxPlayer *p, int64_t music_ms, uint8_t *dst,
                         size_t capacity, uint32_t width, uint32_t height,
                         size_t pitch);

#ifdef __cplusplus
}
#endif
#endif
