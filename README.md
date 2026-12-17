# KFX2

**A pre-rendered animated overlay format and karaoke authoring toolkit for visual novels.**

KFX2 was originally developed for the Brazilian Portuguese fan translation of *Aiyoku no Eustia* (BGI/Ethornell engine). Its initial purpose was to display synchronized karaoke effects and translated lyrics over the game's ending credits, including scenes rendered in real time by the engine.

The original runtime integration is specific to *Aiyoku no Eustia*. The authoring tools, binary format, compression and decoder can be reused in other projects. Supporting another visual novel engine requires adapting the rendering backend, playback synchronization and scene or music triggers.

## Features

- Pre-rendered ASS animations using VSFilterMod.
- 1280 × 720 transparent overlays at up to 60 FPS.
- Premultiplied BGRA pixels, preserving alpha, gradients, borders, shadows and particle effects.
- Temporal compression, cropped frame regions and Zstandard compression.
- Lossless conversion from KFX1 in quality mode 0.
- Indexed frame access, a reusable C decoder API and a reference playback module.
- Segmented processing of large, pre-applied ASS files.

Rendering complex subtitle effects takes place during authoring. During playback, the runtime only needs to decode the prepared frames and composite them over the game.

## Authoring pipeline

```mermaid
flowchart LR
    A["Applied ASS"] --> B["V9 renderer"]
    B --> C["KFX1 (.kfx)"]
    C --> D["KFX2 converter"]
    D --> E["KFX2 (.kfx2)"]
```

## Quick start

The included authoring executables target Windows x64, with a 32-bit ASS rendering stage. Apply any karaoke templates in Aegisub first and install the fonts used by the ASS file. Python 3.8 or later is required for the combined conversion script.

Run the bundled 12-second example from the repository root.

```powershell
python .\converter.py ".\01_ASS_para_KFX\demo.ass" 12000
```

To convert your own karaoke, supply the complete track duration in milliseconds, including any instrumental introduction.

```powershell
python .\converter.py ".\song.ass" 265050 --fps 60 --modo 0
```

The default settings are 60 FPS and lossless KFX2 conversion. The intermediate KFX1 file and the final KFX2 file are saved in `saida/`. Existing output files are preserved.

## Repository structure

| Path | Purpose |
| --- | --- |
| [`01_ASS_para_KFX/`](01_ASS_para_KFX/) | V9 ASS renderer, CSRI bridge, KFX1 encoder and source code |
| [`02_KFX_para_KFX2/`](02_KFX_para_KFX2/) | KFX2 converter, decoder, Zstandard sources and tests |
| [`03_Runtime_Referencia/`](03_Runtime_Referencia/) | Portable reference player, software compositing and tests |
| [`converter.py`](converter.py) | Complete authoring pipeline |
| [`LEIA-ME.txt`](LEIA-ME.txt) | Detailed authoring and compilation instructions in Portuguese |
| [`FORMATO.md`](02_KFX_para_KFX2/FORMATO.md) | Binary format specification in Portuguese |
| [`api/kfx2.h`](02_KFX_para_KFX2/api/kfx2.h) | Reusable C decoder interface |

## Integration with other engines

A port must provide an appropriate playback clock, detect when an overlay should start or stop, and draw the decoded BGRA frames with their transparency and positioning intact. The current KFX2 file profile is 1280 × 720 at integer frame rates from 10 to 60 FPS. The game can scale the overlay to its display resolution.

The [reference runtime](03_Runtime_Referencia/README.md) provides track lifetime management, frame selection from the host audio clock, frame caching and a software compositing example. It can serve as a starting point for new engine integrations. The original game-specific executable and native rendering backend are outside the scope of this repository.

## Third-party dependencies

The authoring renderer uses VSFilterMod 2.5.2.2 through CSRI. VSFilterMod is included as a prebuilt dependency. Its source code is not included here. Zstandard 1.5.6 is bundled with its [BSD license](02_KFX_para_KFX2/zstd/LICENSE).

The respective third-party components remain subject to their own licensing terms.
