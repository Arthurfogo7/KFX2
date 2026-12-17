# KFX2 reference runtime

This module demonstrates how to play and composite an existing KFX2 file in an application that owns its audio clock and drawing surface. It is a portable C reference based on the existing KFX2 decoder. It does not contain the game-specific native rendering backend from Aiyoku no Eustia.

## Components

- `kfx2_player.h/.c` — track lifetime, frame selection using the host's audio position, frame caching and an optional software compositor.
- `test_player.c` — regression tests of playback, seek, pause, EOF, bounds and premultiplied alpha using synthetic data.
- `testar.py` — build the existing codec and run the tests locally.

The existing decoder and compression sources stay in [`02_KFX_para_KFX2/`](../02_KFX_para_KFX2/). This module uses [`api/kfx2.h`](../02_KFX_para_KFX2/api/kfx2.h). The authoring pipeline is unchanged.

## Integrating the player

Compile `kfx2_player.c`, `../02_KFX_para_KFX2/api/kfx2.c` and `../02_KFX_para_KFX2/zstd/zstd.c` with the corresponding include directories. Use the existing compiler settings for your platform. All calls for a player instance must be serialized.

Create a player when your application initializes. Call `kfx_player_start` when an ending or other overlay starts. Supply the matching file path (UTF-16 on Windows). Stop the player when the scene exits and destroy it when your application shuts down.

On each render update, pass the music's **current playback position in milliseconds**, relative to the KFX2 timeline. The reference player uses the framerate stored in the file. For pre-roll, pass a negative position. During an audio pause, pass the same position. After a seek or a background suspension, pass the actual new position.

```c
Kfx2Frame overlay;
int status = kfx_player_sample(player, music_position_ms, &overlay);
```

If the result is `KFX_PLAYER_VISIBLE`, upload or copy the crop described by `overlay.x`, `overlay.y`, `overlay.width`, `overlay.height`, `overlay.stride` and `overlay.pixels`. The pointer is borrowed from the decoder and is only valid until another reading operation, stop or destruction. The scene should be rendered afresh before compositing.

If the result is `KFX_PLAYER_IDLE`, there is no visible overlay. This includes empty frames and times outside the track. Clear any old overlay texture or omit that draw. The decoder remains open to permit seeking. If the result is `KFX_PLAYER_ERROR`, omit the overlay and handle the error. Call `kfx_player_stop` at the end of the session.

## Graphics backend

The file's pixels are premultiplied BGRA. For color blending use source factor ONE, destination factor ONE_MINUS_SRC_ALPHA, and ADD. Preserve the crop's position in the full 1280 × 720 canvas. The engine must handle the destination viewport and any scale or letterbox.

The optional `kfx_player_composite` performs source-over blending on a freshly rendered opaque 1280 × 720 BGRA surface. It respects row pitch, validates destination capacity and leaves transparent pixels untouched. It is a reference software compositor without scaling. Use `kfx_player_sample` for a hardware render backend, applying the appropriate graphics API's texture upload, scaling and state management. Repeated samples reuse decoded pixels, but the overlay must still be drawn each time the game redraws its background.

Do not run the authoring renderer during gameplay. The decoder reconstructs the pre-rendered images without requiring VSFilterMod, ASS scripts or fonts.

## Engine-specific responsibilities

| Reference runtime | Host integration |
| --- | --- |
| Decode KFX2 and select the current frame | Detect scene entry and choose a KFX2 file |
| Cache the current decoded frame | Provide the live music position and actual pause state |
| Report empty frames, end and decoding errors | Stop the player on scene exit and handle errors |
| Reference premultiplied alpha blending | Composite using the host's rendering API and viewport |
| Decode after a time jump | Manage device loss, graphics resources and host lifetime |

## Tests

Place this directory beside the existing authoring directories at the repository root. With Python 3.8+ and the same GCC or Zig toolchain used for the codec, run

```powershell
python .\03_Runtime_Referencia\testar.py
```

The script compiles the codec using the existing authoring build script, generates a small synthetic KFX1 fixture, converts it to KFX2 mode 0 and validates the reference player. The fixture is temporary. No game files are needed.

Passing these tests verifies the standalone playback and software composition logic. A port must still be tested inside the target engine, including timing, fullscreen, pauses, seeks and graphics resource changes.
