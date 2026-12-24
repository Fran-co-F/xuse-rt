# xuse-rt on Windows

A single 64-bit program (`xuse-rt.exe` and `SDL3.dll`) for Windows 10 or newer, cross-compiled from Linux with mingw-w64. The automatic tests run in Wine, and
it has been played on Windows (below, what nobody has looked at in detail).

## Building

You need `x86_64-w64-mingw32-gcc` and `g++` (with UCRT), `cmake`, `curl` and `python3`. Nothing is installed in the system.

```sh
tools/deps_win.sh     # once, a few minutes: downloads and builds the dependencies in terceros/win64/ (outside git)
make windows          # leaves dist/xuse-rt-windows/, ready to copy
make probar_windows JUEGO=/path/to/game      # with Wine, without a window
```

`tools/deps_win.sh` uses fixed versions, checked by their SHA-256: SDL3 (the official dll) and, linked inside the exe, zlib, ogg, vorbis, FreeType
and shaderc. With `SHADERC=0` it does not download shaderc, which takes the longest: the linear and nearest filters remain, without bicubic or Anime4K.

The folder has `xuse-rt.exe`, `SDL3.dll`, `shaders/`, `licenses/` and `README.txt`. Nothing of the game.

## Using it

Copy everything to the game folder (the one with `HD` and `CD`) and double-click, or drag that folder onto `xuse-rt.exe`, or
`xuse-rt.exe "D:\path\to\game"`. The options are the same as on Linux.

- **Saves and `xuse-rt.ini`**: in `%APPDATA%\xuse-rt`. The format is the same as on Linux: they can be copied from one to the other.
- **Font**: `C:\Windows\Fonts\msgothic.ttc`. If Windows does not have it, it is in the "Japanese Supplemental Fonts" (Optional features),
  or another one is given with `--fuente` (it is remembered).
- **Improving the picture (upscaler)**: F8 goes to the next filter (Shift+F8, to the previous one) and it is remembered. Bicubic and Anime4K need Vulkan; if the
  graphics card does not have it, only linear and nearest appear. See [texthooker.md](texthooker.md#filters).
- **Messages**: they go to the console it was opened from; with a double click, to `%TEMP%\xuse-rt.log`. As it is a windowed program, `cmd` does not wait for it to
  end: `start /wait xuse-rt.exe ...`.

## What changes compared with Linux

Everything specific to Windows is in `programa/windows.c`, `programa/red.c` (sockets), `programa/voces.c` (system sounds) and `win/`.

- **Paths**: the code uses the ordinary `fopen`, `rename`, `remove` and `getenv` with UTF-8 text. When linking, `--wrap` sends them to `programa/windows.c`,
  which calls the wide versions; that way it works for FreeType and for new code too, without touching anything. Other file functions
  (`opendir`, `stat`, `mkdir`) do not go through there: in `programa/` it is better to use SDL's, which are already UTF-8.
- **`fopen`** always opens in binary. **`rename`** replaces the destination in one step and insists for 200 ms if another program (an antivirus) has it open.
- **`long` is 32 bits**: for numbers that can go over 2^31, `long long` or `int64_t`.
- An 8 MB **stack**, as on Linux.
- The manifest (`win/xuse-rt.manifest`) asks for UTF-8 for the parameters and the real size of the screen (without blurry enlargement).

## The test with Wine

`tools/probar_windows.py` runs the same thing on Linux and in the exe and demands the same result: the tests of `make test`, 8 random games, the input
scripts with their pictures and sounds, saves of one opened in the other, paths with spaces and Japanese, a translation as a mod, the texthooker, the
filters with Vulkan, the window on Wine's "null" driver, and the original's traces if `TRAZAS` is set. It uses its own prefix (`build/win/prefijo`),
without screen, sound or gamepads. A part can be asked for (`python3 -I tools/probar_windows.py rutas`), and with `PARES=1` it takes half the machine.
`filtros` uses the graphics card.

Slot saves carry the time, which is also seen on screen: those differences are counted separately, and the two times have to be nearly the
same. Their thumbnails are compared uncompressed: zlib (Windows) and zlib-ng (Linux) compress differently.

## Not checked in detail on Windows

The game runs there, with a gamepad too. Nobody has gone through these one by one:

- The window on a screen: opening, F11, changing the size, screens with a scale of 125 % or more, two monitors.
- Sound through the sound card and videos in sync; Japanese keyboard (IME) when typing a save's comment.
- Bicubic and Anime4K with Windows' Vulkan drivers.
- "Save the voice" (Windows dialog) and "set it as a system sound" (it writes to the registry; simulated in the tests).
- That the maths functions of Microsoft's library give the same last decimal as Wine's: some pixel could change by 1.
- Texthooker: that the connection of a client that asks and never reads is cut. With Wine 11 `closesocket` ends well, but the connection stays alive.
- Antivirus and SmartScreen: the exe is not signed, so Windows may warn the first time.
