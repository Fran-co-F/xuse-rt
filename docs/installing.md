# Installing and playing

xuse-rt is only the engine: **you need your own copy of 最果てのイマ COMPLETE**. Nothing of the game is included.

- [What you need](#what-you-need)
- [Linux](#linux), [Windows](#windows), [Android](#android)
- [Controls](#controls)
- [Saves and settings](#saves-and-settings)
- [Problems](#problems)

## What you need

**The game folder.** The one that contains `HD` and `CD`, either copied from the disc or installed. `Farthest2015.exe` should be in it too, or in `bin/` inside it:
the options screen, the Extra menu and the credits are read from there. Without it the game can still be played, but those stay off. The folder is only read, never
written.

**The font.** The original uses MS Gothic (`msgothic.ttc`), which comes with Windows and cannot be redistributed. It is in `C:\Windows\Fonts`. Copy it next to the
saves or into the game folder and it is found by itself; or give it once with `--fuente /path/msgothic.ttc`, and it is remembered. With another Japanese font lines break
in the same places, but the letters look different.

## Linux

Build it as in [building.md](building.md#linux). Then:

```sh
./xuse-rt --fuente /path/to/msgothic.ttc /path/to/game     # first time
./xuse-rt /path/to/game                                    # from then on
```

It runs on Wayland and X11. The window opens at 800x600 real pixels, the size of the game, whatever the scale of the desktop, and it can be enlarged. To follow the
desktop's scale on Wayland, start it with `SDL_VIDEO_WAYLAND_SCALE_TO_DISPLAY=0`.

## Windows

64-bit Windows 10 or newer. Unpack `xuse-rt-windows-x64.zip` from the [releases](https://github.com/Fran-co-F/xuse-rt/releases/latest), or [build it](building.md#windows), and do one of these:

- copy the contents of its folder into the game folder and double-click `xuse-rt.exe`;
- drag the game folder onto `xuse-rt.exe`;
- run `xuse-rt.exe "D:\path\to\game"`.

If the text does not appear, install the Japanese Supplemental Fonts (Settings, Optional features). The program is not signed, so Windows may warn the first time.

## Android

Android 7 or newer, 64-bit.

1. Install `xuse-rt.apk` from the [releases](https://github.com/Fran-co-F/xuse-rt/releases/latest), or [build it](building.md#android), and open it once. It asks for access to all files and creates the folder `xuse-rt/` in the internal storage.
2. Copy the game folder's contents into `xuse-rt/juego/`. If the game is somewhere else, such as the SD card, choose "Elegir..." and tap any file inside it.
3. **Font**: copy `msgothic.ttc` from a PC with Windows (`C:\Windows\Fonts`) into `xuse-rt/partidas/`. Without it the game uses Android's Japanese font and says so at the start.
4. **Anime4K and bicubic** (optional): they need Vulkan, so on Android they start off. In the game's options, on the `xuse-rt` page, tick the Vulkan box, accept, and open the
   game again; then choose the filter on the same page. If it is slow, use the one ending in `S`. If the game stops opening, delete the line `render=gpu` from
   `xuse-rt/partidas/xuse-rt.ini`.

If you refuse the permission it still works, but saves stay inside the application and cannot be synced.

> The APK builds and the engine passes its tests with Android's C library, and it runs on one phone so far. The list of what to check is in
> [android.md](android.md).

## Controls

| Key | Action |
|---|---|
| Click, Enter, wheel down | advance |
| Ctrl (hold) | skip text while held |
| S / A | skip mode / auto mode, while there is text on screen |
| Right click, Space | menu |
| Wheel up, D, Backspace | history; click a line to hear its voice again |
| V | chapter jump |
| X / C | save / load |
| O | options |
| Esc, Shift, middle click | hide the text window; Esc also closes a screen |
| F5 / F9 | quick save / quick load |
| F11, Alt+Enter | full screen |
| F8 / Shift+F8 | next / previous image filter |

F5, F9, F8 and F11 are not in the original. As in the original, by default the game runs at 30 frames per second and stops when the window loses focus; both are in the last
page of the options.

A gamepad works after turning it on in the options and restarting: A advances, B is Esc, X is Ctrl, Y opens the history, and the stick or the D-pad move around.

**Touch**

| Gesture | Action |
|---|---|
| Tap | click, when the finger is lifted |
| Hold, or tap with two fingers | menu |
| Swipe up / down | history / hide the text window |
| Keep two fingers down | skip text |
| Tap with three fingers | next image filter. Some phones keep this gesture for themselves (screenshots): use the options |
| Back | closes what is open; with nothing open, asks whether to quit |

## Saves and settings

| System | Folder |
|---|---|
| Linux | `~/.local/share/xuse-rt/` |
| Windows | `%APPDATA%\xuse-rt` |
| Android | `xuse-rt/partidas/` in the internal storage |

`--datos FOLDER` uses another one; it has to exist. The format is the same everywhere, so the folder can be copied or synced (with Syncthing, for example). The saves of the original engine are not
compatible.

**Playing on two devices.** If both saved before syncing, Syncthing keeps the other version as `NAME.sync-conflict-….xrt`, and the program joins them the next time it starts:

- Read text, unlocked extras and heard voices: those of both. The options stay as they were on this device.
- A slot saved on both: the newest one stays, and the other goes to the next free slot.
- Quick save and the save made when quitting: the same.
- If no slot is free, or both are identical, the leftover copy is moved to `fusionados/`. Nothing is deleted.

If the other device's progress arrives while the game is open, it is also added before saving. Still, close the game on one before playing on the other: a slot that arrives
while the save screen is open is not shown until it is opened again. Tell Syncthing to ignore `*.nuevo`, `*.vieja`, `*.tmp` and `fusionados`.

The folder holds `ranura_01.xrt` to `ranura_50.xrt` (the slots), `rapida.xrt` (quick save), `al_salir.xrt` (made when quitting) and `sistema.xrt` (options, read text and
unlocked extras).

**`xuse-rt.ini`**, in the same folder, holds what the original does not have. The filter, the sharp text, the text size, the texthooker, its pictures, the continue button, the mods and Vulkan are also in the game's options, on the
`xuse-rt` page. Lines are `key=value`, and missing ones keep their default:

| Key | Option | Default | |
|---|---|---|---|
| `filtro` | `--filtro NAME` | `lineal` | image filter: `lineal`, `cercano`, `bicubico` or a shader's name |
| `texto_nitido` | | `1` | the letters are drawn at the resolution of the window, without the filter ([sharp text](sharp-text.md)); `0` turns it off |
| `tam_texto` | | `100` | size of the dialogue and of the choices, from 100 to 150 % ([text size](options.md#text-size)) |
| `shaders` | `--shaders FOLDER` | | another folder with mpv shaders |
| `texthooker` | `--texthooker PORT` | `6677` | port for the text; 0 turns it off. On Android it is off by default |
| `capturas_historial` | `--capturas N` | `16` | pages kept with their picture, 0 to 64 |
| `continuar` | | `1` | 0: no continue button in the title |
| `usar_mods` | | `1` | 0: load no mods |
| `mods` | `--mods FOLDER` | | use only the mods in that folder |
| `mods_registro` | `--mods-registro` | `0` | print each file as it is read |
| `fuente_respaldo` | | | font for the letters the main one lacks |
| `render` | | | Android only: `gpu` uses Vulkan, and adds the bicubic and Anime4K filters |

Other options: `--seguir` starts from the save made when quitting, and `--fuente FILE` sets the font.

**Continue.** When there is a save, the title shows *continue* above *first start*. It loads the newest one, whether it is a slot, the quick save or the one made when quitting. It
works like the other buttons, and there are two shortcuts: C on the keyboard and the top button of a gamepad. It can be hidden in the options.

**Image filters.** The game is drawn at 800x600 and enlarged to the window, so they are noticeable with a window larger than that. Besides linear, nearest and bicubic there are four
versions of [Anime4K](https://github.com/bloc97/Anime4K), from `S` (light) to `VL` (best). Bicubic and Anime4K need Vulkan; without it only the first two appear.

**Text for Yomitan.** While the game is open, each line goes out through `ws://127.0.0.1:6677`, only on this machine. Open
[texthooker-ui](https://github.com/Renji-XD/texthooker-ui) with Yomitan and it connects by itself. The JSON channel with voices and screenshots is described in
[texthooker.md](texthooker.md).

## Problems

| What happens | What to do |
|---|---|
| "No se encontraron los datos del juego" | The folder given is not the one that contains `HD` and `CD` |
| The options, the Extra menu or the credits do nothing | `Farthest2015.exe` is missing, or is from another version |
| Notice about the font at startup | Give `msgothic.ttc` as explained in [What you need](#what-you-need) |
| Bicubic and Anime4K do not appear | They need Vulkan, SDL 3.4 and a build with shaderc |
| No text arrives at the texthooker | Another program, such as another game with a texthooker, is using port 6677 |

Messages go to the terminal; on Windows, when opened with a double click, to `%TEMP%\xuse-rt.log`; on Android, to `xuse-rt/xuse-rt.log`.
