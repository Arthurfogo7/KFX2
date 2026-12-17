#include "kfx2_player.h"
#include <stdlib.h>

struct KfxPlayer {
    Kfx2 *decoder;
    Kfx2Info info;
    int cached;
    Kfx2Frame frame;
};

KfxPlayer *kfx_player_create(void) {
    return calloc(1, sizeof(KfxPlayer));
}

void kfx_player_stop(KfxPlayer *p) {
    if (!p) return;
    kfx2_close(p->decoder);
    *p = (KfxPlayer){0};
}

void kfx_player_destroy(KfxPlayer *p) {
    if (p) {
        kfx_player_stop(p);
        free(p);
    }
}

int kfx_player_start(KfxPlayer *p, const Kfx2Path *path, Kfx2Info *info) {
    if (info) *info = (Kfx2Info){0};
    if (!p) return KFX_PLAYER_ERROR;
    kfx_player_stop(p);
    p->decoder = kfx2_open(path, &p->info);
    if (!p->decoder) return KFX_PLAYER_ERROR;
    if (info) *info = p->info;
    return 1;
}

int kfx_player_sample(KfxPlayer *p, int64_t music_ms, Kfx2Frame *out) {
    if (!out) return KFX_PLAYER_ERROR;
    *out = (Kfx2Frame){0};
    if (!p) return KFX_PLAYER_ERROR;
    if (!p->decoder || music_ms < 0) return KFX_PLAYER_IDLE;
    uint64_t ms = (uint64_t)music_ms;
    uint64_t length = ((uint64_t)p->info.frames * 1000u + p->info.fps - 1u) / p->info.fps;
    if (ms >= length) return KFX_PLAYER_IDLE;
    uint32_t i = (uint32_t)(ms * p->info.fps / 1000u);
    if (!p->cached || p->frame.index != i) {
        p->cached = 0;
        if (kfx2_read(p->decoder, i, &p->frame) != KFX2_OK)
            return KFX_PLAYER_ERROR;
        p->cached = 1;
    }
    *out = p->frame;
    return out->pixels ? KFX_PLAYER_VISIBLE : KFX_PLAYER_IDLE;
}

static uint8_t over(uint8_t src, uint8_t dst, uint32_t inverse_alpha) {
    unsigned result = src + ((unsigned)dst * inverse_alpha + 127u) / 255u;
    return result > 255u ? 255u : (uint8_t)result;
}

int kfx_player_composite(KfxPlayer *p, int64_t music_ms, uint8_t *dst,
                         size_t capacity, uint32_t width, uint32_t height,
                         size_t pitch) {
    if (!p) return KFX_PLAYER_ERROR;
    if (!p->decoder) return KFX_PLAYER_IDLE;
    if (!dst || width != p->info.width || height != p->info.height ||
        !width || !height || width > 1280 || height > 720)
        return KFX_PLAYER_ERROR;
    size_t row = (size_t)width * 4;
    if (pitch < row || capacity < row ||
        (height > 1u && pitch > (capacity - row) / (height - 1u)))
        return KFX_PLAYER_ERROR;
    Kfx2Frame f;
    int result = kfx_player_sample(p, music_ms, &f);
    if (result != KFX_PLAYER_VISIBLE) return result;
    if (!f.width || !f.height || f.x >= width || f.y >= height ||
        f.width > width - f.x || f.height > height - f.y ||
        f.stride < (size_t)f.width * 4)
        return KFX_PLAYER_ERROR;
    for (uint32_t y = 0; y < f.height; ++y) {
        const uint8_t *s = f.pixels + y * f.stride;
        uint8_t *d = dst + (f.y + y) * pitch + (size_t)f.x * 4;
        for (uint32_t x = 0; x < f.width; ++x, s += 4, d += 4) {
            if (!s[3]) continue;
            uint32_t a = 255u - s[3];
            for (unsigned c = 0; c < 3; ++c) d[c] = over(s[c], d[c], a);
            d[3] = 255;
        }
    }
    return KFX_PLAYER_VISIBLE;
}
