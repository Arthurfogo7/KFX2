# KFX2 • Estrutura binária do perfil 1.0

Referência da implementação em `src/codec2.h` e `src/converter.c`. Os inteiros do cabeçalho e do índice são de 32 bits sem sinal em ordem little-endian. Os offsets são absolutos em bytes. Os quadros são numerados a partir de zero.

## Cabeçalho

| Offset | Campo | Valor ou significado |
|---|---|---|
| 0 | magic | Bytes ASCII `KFX2` ou inteiro 0x3258464B |
| 4 | header | 32 |
| 8 | w | 1280 |
| 12 | h | 720 |
| 16 | fps | Inteiro de 10 a 60 |
| 20 | frames | De 1 a 3600 × fps |
| 24 | index | 32 |
| 28 | data | 32 + 28 × frames |

O limite do arquivo é 0xF0000000 bytes. O quadro no instante t em milissegundos é floor(t × fps / 1000). A duração em segundos é frames / fps. O formato não armazena áudio, nome de rota, arquivos de fonte, conteúdo ASS ou pontos de disparo.

## Índice

Cada entrada ocupa 28 bytes. A entrada i começa em 32 + 28 × i.

| Offset na entrada | Campo | Significado |
|---|---|---|
| 0, 4 | x, y | Canto superior esquerdo no canvas |
| 8, 12 | w, h | Dimensões do recorte em pixels |
| 16 | off | Início do bloco comprimido |
| 20 | n | Tamanho comprimido em bytes |
| 24 | mode | 0 vazio, 1 independente, 2 dependente |

- No modo 0, todos os campos são zero. O canvas fica transparente e nenhum bloco é gravado.
- Os modos 1 e 2 usam recortes de dimensões positivas inteiramente dentro do canvas, com largura múltipla de 16. A coordenada x pode ser qualquer inteiro válido.
- O primeiro quadro visível, cada quadro visível depois de um vazio e cada quadro visível cujo índice é múltiplo de 30 são independentes. Um quadro dependente usa o canvas do quadro imediatamente anterior. Para uma busca sem cache, recue enquanto o modo for 2 e decodifique em ordem crescente. São no máximo 30 quadros contando o solicitado.
- Os blocos ocupam a região a partir de data em ordem, sem lacunas, sobreposição ou bytes extras no fim. Cada bloco é uma sequência Zstandard independente. O codificador usa nível 7 e habilita checksum. O índice e o cabeçalho ficam fora dessas sequências.

## Reconstrução de um quadro visível

Descomprima o bloco com Zstandard. Seja M = w × h / 16. Os primeiros M bytes formam o mapa. Cada entrada descreve uma faixa horizontal de 16 pixels, da esquerda para a direita e de cima para baixo, sem cruzar uma linha. Os dados das faixas ficam depois de todo o mapa, na mesma ordem.

| Valor do mapa | Dados consumidos | Operação |
|---|---:|---|
| 0 | 0 | Escrever 16 pixels transparentes |
| 1 | 0 | Copiar os 16 pixels anteriores nas mesmas coordenadas absolutas |
| 2 | 64 | Reconstruir valores absolutos |
| 3 | 64 | Reconstruir diferenças e somá-las aos pixels anteriores |

Os valores 1 e 3 só são válidos em quadros dependentes. Um valor fora de 0 a 3 indica erro. O tamanho descomprimido esperado é M + 64 × número de faixas com valor 2 ou 3. O limite máximo para o canvas completo é 3.744.000 bytes.

Cada grupo de 64 bytes armazena quatro planos de 16 bytes. Para o pixel k, entre 0 e 15, faça as operações abaixo em aritmética módulo 256.

```text
G = grupo[k]
B = G + grupo[16 + k]
R = G + grupo[32 + k]
A = G + grupo[48 + k]
```

No valor 3, some depois o B, G, R e A do pixel de referência aos canais correspondentes, também módulo 256. A referência está na posição absoluta (x + coluna, y + linha). Fora do recorte anterior, o pixel de referência é zero.

Só depois de reconstruir o recorte inteiro, apague o recorte anterior e copie o novo para o canvas. Esse detalhe evita rastros quando o texto muda de posição. A ordem em memória é B, G, R, A, com alpha pré-multiplicado e 4 bytes por pixel.

## Codificação e compatibilidade

O conversor parte de um KFX1 com recortes alinhados em largura. Para cada faixa escolhe transparente, cópia, valores absolutos ou diferenças. No último caso compara a soma das diferenças absolutas com a soma dos valores dos canais. O código exato está em `encode`, em `src/converter.c`.

A opção de qualidade 0, 1, 2 ou 3 pertence ao conversor e independe dos modos do índice e do mapa. A quantização, quando solicitada, ocorre antes da compressão. A qualidade escolhida não é um campo do arquivo. O conversor reabre o resultado e compara os recortes decodificados com a entrada. No modo 0 essa comparação é byte a byte.
