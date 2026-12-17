/* Exemplo de leitura sem engine ou biblioteca gráfica. Um ou mais índices,
   ou tempo relativo à música com sufixo ms. Exporte o canvas com --bgra. */
#include "kfx2.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#define MAIN wmain
#define PARSE wcstoull
#define TEXT(x) L##x
#define EQ(a,b) (wcscmp((a), TEXT(b)) == 0)
#else
#define MAIN main
#define PARSE strtoull
#define TEXT(x) x
#define EQ(a,b) (strcmp((a),(b)) == 0)
#endif

int MAIN(int argc, Kfx2Path **argv) {
    int raw = argc > 1 && EQ(argv[1], "--bgra");
    if (argc < 2 + raw || (raw && argc != 4)) {
        fprintf(stderr, "ler_quadro faixa.kfx2 [0 1 1500ms ...]\n"
                        "ler_quadro --bgra faixa.kfx2 1500ms > quadro.bgra\n");
        return 1;
    }
    Kfx2Info info;
    Kfx2 *r = kfx2_open(argv[1 + raw], &info);
    if (!r) { fprintf(stderr, "Erro ao abrir o KFX2.\n"); return 1; }
    int status = 0;
    if (!raw) printf("%ux%u fps=%u frames=%u\n", info.width, info.height, info.fps, info.frames);
    for (int a = 2 + raw; a < argc; ++a) {
        Kfx2Path *end = NULL;
        errno = 0;
        uint64_t n = PARSE(argv[a], &end, 10);
        int ms = EQ(end, "ms");
        if (errno || *argv[a] < '0' || *argv[a] > '9' || (*end && !ms) || (!ms && n > UINT32_MAX)) {
            fprintf(stderr, "Use indice inteiro ou tempo em ms.\n");
            status = 1; break;
        }
        Kfx2Frame f;
        int result = ms ? kfx2_at_ms(r, n, &f) : kfx2_read(r, (uint32_t)n, &f);
        if (result != KFX2_OK) {
            fprintf(stderr, "%s\n", result == KFX2_END ? "Fora da faixa." : "Erro de decodificacao.");
            status = 1; break;
        }
        if (!raw) {
            printf("frame=%u x=%u y=%u w=%u h=%u stride=%zu\n",
                   f.index, f.x, f.y, f.width, f.height, f.stride);
            continue;
        }
        /* Exporte o canvas completo para facilitar o uso de pixels transparentes. */
        size_t pitch = info.width * 4u;
        unsigned char *canvas = calloc(info.height, pitch);
        if (!canvas) { status = 1; break; }
        if (f.pixels) {
            for (uint32_t y = 0; y < f.height; ++y)
                memcpy(canvas + (f.y + y) * pitch + 4 * f.x, f.pixels + y * f.stride, f.stride);
        }
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) status = 1;
#endif
        if (!status && (fwrite(canvas, pitch, info.height, stdout) != info.height || fflush(stdout))) status = 1;
        free(canvas);
    }
    kfx2_close(r);
    return status;
}
