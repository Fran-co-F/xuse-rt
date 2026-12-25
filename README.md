# xuse-rt

A reimplementation in C of the **Xuse** engine for the visual novel **最果てのイマ COMPLETE** (2015), with SDL3. It runs natively on Linux, and there are Windows and Android builds.

**It ships none of the game's files**: images, text, audio and video are read from your own copy while you play.

> **Made with AI.** The code, the reverse engineering and the test tools were written with an AI assistant (Claude), directed and tested by a person. That is why every behaviour cites the
> address of the original function it comes from and is compared with the real game: it can be reviewed without trusting whoever wrote it.

The documentation is in English. The code, its comments and the commit messages are in Spanish.

**[Download for Windows and Android](https://github.com/Fran-co-F/xuse-rt/releases/latest)**. On Linux, [build it](#quick-start-linux).

## Guides

| | |
|---|---|
| [Installing and playing](docs/installing.md) | what you need, each system, controls, settings, problems |
| [Building](docs/building.md) | Linux, Windows, Android, and the tests |
| [Mods and translations](docs/mods.md) | replacing files, and translating the script in UTF-8 |
| [Editing the script](docs/script.md) | adding and changing lines, choices, pictures and whole scenes, with the game open and showing each change |
| [Opcodes](docs/opcodes.md) | the script format and every instruction |

## Status

Playable from start to finish: automatic games go from the title to the end and back to the title.

- **Everything in the original**: all 82 opcodes the script uses, text with ruby and links, transitions, filters, sound, videos, saves, options, history, chapter jumps, the Extra menu and the credits.
- **Added here**: mods, scripts in UTF-8, quick save, continuing from the title with one tap, joining the saves of two synced devices, image filters (Anime4K), a texthooker for Yomitan and touch controls.
- **Tried by hand** on Linux, Windows and an Android phone, with a gamepad, and with yomiocr on the texthooker.

It is compared with the original running under Wine:

| | |
|---|---|
| Script | 84,698 of the 84,713 instructions (99.98 %), in all 172 scenes, leave the same state as in the original |
| Pictures | 2,092 of 2,169 frames taken all over the script are identical, pixel by pixel. Most of the others differ in one letter that Wine cuts wrong |

Sound, typing speed and auto mode are only compared in short recordings. The small differences that remain are listed in
[tools/comparar/README.md](tools/comparar/README.md).

## Quick start (Linux)

```sh
make programa
./xuse-rt --fuente /path/to/msgothic.ttc /path/to/game     # the folder that contains HD and CD
```

## Code

| Folder | |
|---|---|
| `src/` | the engine: file readers, interpreter, drawing, text, sound and screens. It knows nothing about SDL or the operating system |
| `programa/` | the program around it: window, input, sound output, saves, videos, texthooker and what is specific to each system |
| `tools/` | tests, the script translator and the comparison with the original |
| `android/`, `win/` | packaging |
| `shaders/`, `terceros/` | third-party code |

Engine notes: [engine.md](docs/engine.md) (everything known about the engine, with addresses), [options.md](docs/options.md) (each option), [texthooker.md](docs/texthooker.md) (texthooker protocol and image filters),
[sharp-text.md](docs/sharp-text.md) (letters at the resolution of the window), [android.md](docs/android.md) and [windows.md](docs/windows.md).

## Credits

- The key scheme and decryption of GAF4 and XARC are based on [GARbro](https://github.com/morkt/GARbro) (Copyright (c) 2014-2020 morkt, MIT licence).
- Videos are decoded with [pl_mpeg](https://github.com/phoboslab/pl_mpeg) (Dominic Szablewski, MIT licence), in `terceros/`.
- The shaders in `shaders/` are from [Anime4K](https://github.com/bloc97/Anime4K) (bloc97, MIT licence, `shaders/LICENSE-Anime4K`).

## License

GPL-3.0; see [LICENSE](LICENSE). The third-party code listed above keeps its own licence.

最果てのイマ belongs to its authors. This project is not related to them.
