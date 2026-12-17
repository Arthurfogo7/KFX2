/* Run against the synthetic test fixture from the authoring toolkit.
   No game executable, graphics driver or external application is used. */
#include "kfx2_player.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define MAIN wmain
#else
#define MAIN main
#endif

#define W 1280
#define H 720
#define PITCH (W * 4 + 16)
#define SIZE ((size_t)PITCH * H)

static void background(uint8_t *dst) {
    memset(dst, 0x5a, SIZE);
    for (unsigned y = 0; y < H; ++y) {
        for (unsigned x = 0; x < W; ++x) {
            uint8_t *p = dst + y * PITCH + x * 4;
            p[0] = 100; p[1] = 80; p[2] = 60; p[3] = 255;
        }
    }
}

static void verify(KfxPlayer *p, const Kfx2Path *fixture,
                   uint8_t *buf, uint8_t *expected, int64_t ms) {
    Kfx2Info inf;
    Kfx2 *raw = kfx2_open(fixture, &inf);
    assert(raw);
    Kfx2Frame f;
    int rc = ms < 0 ? KFX2_END : kfx2_at_ms(raw, (uint64_t)ms, &f);
    background(buf);
    background(expected);
    int result = kfx_player_composite(p, ms, buf, SIZE, W, H, PITCH);
    if (rc == KFX2_OK && f.pixels) {
        assert(result == KFX_PLAYER_VISIBLE);
        for (uint32_t y = 0; y < f.height; ++y)
            for (uint32_t x = 0; x < f.width; ++x) {
                uint8_t *pixel = expected + (f.y+y)*PITCH + (f.x+x)*4;
                const uint8_t *src = f.pixels + y*f.stride + x*4;
                for (unsigned c = 0; c < 3; ++c) {
                    unsigned v = (src[c]*255 + pixel[c]*(255-src[3]) + 127)/255;
                    pixel[c] = v > 255 ? 255 : (uint8_t)v;
                }
            }
    } else {
        assert(rc == KFX2_END || (rc == KFX2_OK && !f.pixels));
        assert(result == KFX_PLAYER_IDLE);
    }
    assert(!memcmp(expected, buf, SIZE));
    kfx2_close(raw);
}

int MAIN(int argc, Kfx2Path **argv) {
    assert(argc == 2);
    KfxPlayer *p = kfx_player_create();
    uint8_t *buffer = malloc(SIZE), *expected = malloc(SIZE);
    Kfx2Info f;
    Kfx2Frame sample;
    assert(p && buffer && expected);
    assert(kfx_player_sample(p, 100, &sample) == KFX_PLAYER_IDLE);
    assert(kfx_player_start(p, argv[1], &f) == 1);
    assert(f.width == W && f.height == H && f.fps == 60 && f.frames == 66);

    const int64_t times[] = {-100, 0, 50, 199, 200, 220, 250, 499, 500, 517,
        1000, 1000, 1000, 1099, 1100, 5000, 80, 0, 1000, INT64_MAX};
    for (unsigned i = 0; i < sizeof(times)/sizeof(times[0]); ++i)
        verify(p, argv[1], buffer, expected, times[i]);

    /* Verify every timestamp at or just after a frame boundary. */
    for (unsigned i = 0; i < 66; ++i)
        verify(p, argv[1], buffer, expected, (i*1000+59)/60);

    background(buffer); background(expected);
    assert(kfx_player_composite(p, 0, buffer, SIZE-20, W, H, PITCH) == KFX_PLAYER_ERROR);
    assert(kfx_player_composite(p, 0, buffer, SIZE, W, H, SIZE_MAX) == KFX_PLAYER_ERROR);
    assert(kfx_player_composite(p, 0, buffer, SIZE, W, H, W*4-1) == KFX_PLAYER_ERROR);
    assert(kfx_player_composite(p, 0, buffer, SIZE, 1920, H, PITCH) == KFX_PLAYER_ERROR);
    assert(!memcmp(buffer, expected, SIZE));
    kfx_player_stop(p);
    assert(kfx_player_sample(p, 0, &sample) == KFX_PLAYER_IDLE);
    assert(kfx_player_composite(p, 0, buffer, SIZE, W, H, PITCH) == KFX_PLAYER_IDLE);
    assert(!memcmp(buffer, expected, SIZE));
    assert(kfx_player_start(p, argv[1], &f) == 1);
    assert(kfx_player_start(p, NULL, NULL) == KFX_PLAYER_ERROR);
    assert(kfx_player_sample(p, 0, &sample) == KFX_PLAYER_IDLE);
    kfx_player_destroy(p);
    free(buffer); free(expected);
    puts("[OK] Clock, pause, resume, seek, EOF, bounds, alpha, and stop.");
    return 0;
}
