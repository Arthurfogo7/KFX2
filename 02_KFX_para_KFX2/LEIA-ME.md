# KFX2 • Código-fonte do formato

Este pacote guarda o conversor original e o leitor de quadros para reutilizar efeitos pré-renderizados em outros projetos. Para integrar a reprodução, comece por [api/kfx2.h](api/kfx2.h). Para implementar outro leitor, consulte [FORMATO.md](FORMATO.md).

O arquivo contém apenas a imagem dos efeitos e o tempo implícito dos quadros. A engine fornece a música, o momento de início, a posição atual da reprodução e a composição na tela. A preparação do ASS e a geração do KFX1 são etapas externas. Quem já tem um arquivo KFX2 pode abri-lo diretamente.

## Conteúdo

| Arquivo | Função |
|---|---|
| `src/converter.c` | Codificador KFX2, conversão de KFX1 e verificação dos pixels |
| `src/codec2.h` | Índice, leitura, busca e reconstrução de recortes |
| `src/kfx_codec.h` | Estruturas compartilhadas e suporte aos blocos LZ4 da entrada KFX1 |
| `src/sample.inc` | Estimativa do tamanho de saída por amostragem |
| `zstd/` | Zstandard 1.5.6 em C e licença BSD da dependência |
| `api/kfx2.h`, `api/kfx2.c` | Interface C reutilizável, com declaração compatível com C++ |
| `exemplos/ler_quadro.c` | Inspeção por índice ou milissegundos e exportação de pixels |
| `compilar.py`, `testes/testar.py` | Compilação e testes com dados sintéticos temporários |

Os quatro arquivos de `src/`, os fontes do Zstandard e sua licença foram copiados byte a byte do kit de autoria KFX2 1.0. A interface pública, o exemplo, os testes, o auxiliar de compilação e os documentos foram preparados para este pacote. A licença em `zstd/LICENSE` cobre o Zstandard.

## Compilar e testar

Extraia o ZIP e abra o terminal em `KFX2_Fonte`. O auxiliar usa Python 3.8+ e um compilador C. Em Windows x86 ou x64, use Zig no PATH, o módulo Python ziglang ou GCC do MinGW-w64. O Zig usado na verificação foi o 0.13.0. Se precisar instalar o compilador pelo Python, o comando opcional é `python -m pip install ziglang==0.13.0` em um ambiente compatível.

```powershell
python .\compilar.py
python .\testes\testar.py
```

O auxiliar compila localmente em `build/`. No Linux, use `python3 compilar.py` e `python3 testes/testar.py` com GCC. O teste gera suas próprias entradas e verifica os quatro modos, buscas, transparência e rejeição de arquivos inválidos. Python é usado apenas para compilação e testes.

Para escolher o compilador, use `--cc gcc` ou `--cc zig`. Com Zig, `--windows x86` e `--windows x86_64` geram versões Windows em `build-x86/` e `build-x86_64/`. Os testes automáticos usam a compilação nativa de `build/`.

## Converter e inspecionar

Substitua `faixa.kfx` e `faixa.kfx2` pelos caminhos dos arquivos. O conversor exige uma saída nova. O modo 0 mantém os pixels BGRA do KFX1. Os modos 1, 2 e 3 permitem erro máximo de 1, 2 e 3 unidades por canal em uma escala de 0 a 255. A taxa de quadros vem da entrada.

```powershell
.\build\converter_kfx2.exe ".\faixa.kfx" -s
.\build\converter_kfx2.exe ".\faixa.kfx" ".\faixa.kfx2" 0
.\build\ler_quadro.exe ".\faixa.kfx2" 0 30 1500ms
```

Para exportar um quadro inteiro, use uma saída nova. Este exemplo usa o redirecionamento binário do cmd.exe para funcionar também no Windows PowerShell antigo.

```powershell
cmd.exe /d /c ".\build\ler_quadro.exe --bgra faixa.kfx2 1500ms > quadro.bgra"
```

O resultado tem 3.686.400 bytes sem cabeçalho, em linhas de cima para baixo, com BGRA pré-multiplicado. O primeiro quadro pode ser inteiramente transparente.

## Usar em outra engine

Compile `api/kfx2.c` e `zstd/zstd.c` como C11 com `api/`, `src/` e `zstd/` na busca de cabeçalhos. No Linux acrescente `-D_FILE_OFFSET_BITS=64 -pthread` e use o dialeto GNU11. O conversor tem sua própria função main e fica fora do player. Inclua apenas `kfx2.h` no código que consome os quadros.

```c
#include "kfx2.h"

/* Exemplo em C. A engine mantém o leitor aberto durante a música. */
Kfx2Info info;
#ifdef _WIN32
Kfx2 *r = kfx2_open(L"faixa.kfx2", &info);
#else
Kfx2 *r = kfx2_open("faixa.kfx2", &info);
#endif
if (r) {
    Kfx2Frame f;
    int rc = kfx2_at_ms(r, 1500, &f);
    if (rc == KFX2_OK && f.pixels) {
        /* Copie f.height linhas com f.stride bytes cada.
           Desenhe em (f.x, f.y) no canvas de info.width por info.height. */
    } else {
        /* Limpe a camada. KFX2_END indica fim e KFX2_ERROR indica erro. */
    }
    kfx2_close(r);
}
```

- Abra uma vez por faixa. Durante a reprodução, chame `kfx2_at_ms` usando o tempo decorrido na música. Se a música pausar, congele esse tempo. Se houver um atraso antes do início, mantenha a camada vazia até o instante zero.
- Para acesso por índice, use `kfx2_read`. O primeiro índice é 0. A busca pode recuar até o início do grupo atual.
- Os pixels pertencem ao leitor. Faça a cópia antes da próxima leitura ou do fechamento. Use um leitor por reprodução, com acesso serializado.
- Limpe o recorte anterior se estiver usando uma textura persistente. Uma imagem vazia retorna `KFX2_OK` com `pixels == NULL`. Limpe também na troca de cena, no fim e em caso de erro.
- O alpha já está aplicado ao RGB. Na composição use fatores de origem ONE e destino ONE_MINUS_SRC_ALPHA. Para outras resoluções, escale e posicione todo o canvas 16:9 junto com a imagem do jogo.
- O leitor fornecido aceita o perfil 1280×720, de 10 a 60 fps inteiros, em máquinas little-endian. Outros tamanhos de tela podem ser atendidos na composição. A reprodução requer um relógio e um renderizador da engine de destino.
