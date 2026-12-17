#ifndef KFX2_API_H
#define KFX2_API_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* O caminho usa UTF-16 no Windows e os bytes do sistema nos demais ambientes. */
#ifdef _WIN32
typedef wchar_t Kfx2Path;
#else
typedef char Kfx2Path;
#endif

typedef struct Kfx2 Kfx2;
typedef struct {
    uint32_t width, height, fps, frames;
} Kfx2Info;

typedef struct {
    uint32_t index;
    uint32_t x, y, width, height;
    size_t stride;
    /* BGRA pré-multiplicado. NULL se o quadro for transparente.
       Válido até a próxima leitura deste leitor ou até kfx2_close. */
    const uint8_t *pixels;
} Kfx2Frame;

enum {
    KFX2_ERROR = -1,  /* argumentos inválidos, falha de leitura ou dados inválidos */
    KFX2_END   =  0,  /* índice ou tempo depois do último quadro */
    KFX2_OK    =  1   /* também para os quadros transparentes */
};

/* Uma instância por reprodução. Não compartilhe a instância entre threads sem travas. */
Kfx2 *kfx2_open(const Kfx2Path *path, Kfx2Info *info);
void kfx2_close(Kfx2 *reader);
int kfx2_read(Kfx2 *reader, uint32_t index, Kfx2Frame *out);
int kfx2_at_ms(Kfx2 *reader, uint64_t elapsed_ms, Kfx2Frame *out);

#ifdef __cplusplus
}
#endif
#endif
