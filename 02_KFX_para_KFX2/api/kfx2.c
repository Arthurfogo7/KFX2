#include "kfx2.h"
#include "codec2.h"

_Static_assert(sizeof(KHeader) == 32 && sizeof(KFrame) == 28 && sizeof(K32) == 4,
               "KFX2 requires 32-bit unsigned int and packed 32/28-byte records");

struct Kfx2 { Reader impl; };

Kfx2 *kfx2_open(const Kfx2Path *path, Kfx2Info *info) {
    if (info) *info = (Kfx2Info){0};
    const uint32_t marker = 1;
    if (!path || *(const unsigned char *)&marker != 1) return NULL;
    Kfx2 *r = calloc(1, sizeof(*r));
    if (!r) return NULL;
    if (!open2(&r->impl, path, 0)) {
        free(r);
        return NULL;
    }
    KHeader h = r->impl.h;
    if (info) *info = (Kfx2Info){h.w, h.h, h.fps, h.frames};
    return r;
}

void kfx2_close(Kfx2 *r) {
    if (!r) return;
    close2(&r->impl);
    free(r);
}

int kfx2_read(Kfx2 *r, uint32_t index, Kfx2Frame *out) {
    if (!out) return KFX2_ERROR;
    *out = (Kfx2Frame){0};
    if (!r) return KFX2_ERROR;
    if (index >= r->impl.h.frames) return KFX2_END;
    if (!get2(&r->impl, index)) {
        /* Descarte o cache parcial para uma busca futura independente. */
        r->impl.last = -1;
        memset(r->impl.canvas, 0, KFX_PIX * 4u);
        return KFX2_ERROR;
    }
    const KFrame f = r->impl.idx[index];
    out->index = index;
    if (f.mode) {
        out->x = f.x;
        out->y = f.y;
        out->width = f.w;
        out->height = f.h;
        out->stride = (size_t)f.w * 4;
        out->pixels = r->impl.raw;
    }
    return KFX2_OK;
}

int kfx2_at_ms(Kfx2 *r, uint64_t ms, Kfx2Frame *out) {
    if (!out) return KFX2_ERROR;
    *out = (Kfx2Frame){0};
    if (!r) return KFX2_ERROR;
    const KHeader h = r->impl.h;
    /* Evite multiplicar um tempo arbitrariamente grande pela taxa. */
    if (ms >= ((uint64_t)h.frames * 1000 + h.fps - 1) / h.fps)
        return KFX2_END;
    return kfx2_read(r, (uint32_t)(ms * h.fps / 1000), out);
}
