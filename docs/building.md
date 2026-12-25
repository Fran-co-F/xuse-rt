# Building

- [Linux](#linux)
- [Windows](#windows), cross-compiled from Linux
- [Android](#android), cross-compiled from Linux
- [Tests](#tests)

No build needs the game, and none of them includes anything of it. Only some tests use it.

## Linux

You need a C11 compiler, GNU make, `pkg-config` and:

| Library | |
|---|---|
| zlib | required |
| SDL3 | required by the game. 3.4 or newer for the shader filters |
| vorbisfile (libvorbis) | required by the game |
| FreeType | without it the game compiles, but does not draw text |
| shaderc | optional: bicubic and Anime4K filters |

On Arch and derivatives:

```sh
sudo pacman -S --needed base-devel sdl3 libvorbis freetype2 zlib shaderc
```

On other distributions, install the development packages of the same libraries. If yours does not have SDL3 yet, build it from
[its repository](https://github.com/libsdl-org/SDL).

```sh
make programa
./xuse-rt --fuente /path/to/msgothic.ttc /path/to/game
```

The libraries are detected by themselves. `make programa SHADERC=0` or `FREETYPE=0` leaves one out. The Anime4K shaders are read from the `shaders/` folder next to the
program. How to play is in [installing.md](installing.md).

`make` alone builds the tools and the tests, which do not need SDL.

## Windows

From Linux, with mingw-w64 (`x86_64-w64-mingw32-gcc` and `g++`, with UCRT), `cmake`, `curl` and `python3`. Nothing is installed in the system.

```sh
tools/deps_win.sh     # once, a few minutes: downloads and builds the dependencies in terceros/win64/
make windows          # leaves dist/xuse-rt-windows/, ready to copy
```

The versions are fixed and checked by SHA-256. `SHADERC=0 tools/deps_win.sh` leaves shaderc out, which is what takes longest.

## Android

From Linux, with the NDK r27, the SDK (build-tools 35.0.0 and platforms/android-35), Java, `cmake` and `zip`.

```sh
cp tools/local.sh.example tools/local.sh      # and set ANDROID_NDK_HOME and ANDROID_HOME
. tools/local.sh
tools/deps_android.sh                         # once: downloads and builds the dependencies in terceros/android/
make android                                  # leaves dist/xuse-rt.apk (arm64-v8a and x86_64)
```

The first build creates a test signing key in `terceros/android/prueba.keystore`. **Keep it**: an APK signed with another key does not update the installed application, and it has
to be uninstalled first. Never commit it.

## Tests

None of them opens a window or plays sound, and they only print numbers, never the game's text.

```sh
make test                        # what can be tested without the game
make asan                        # the same with AddressSanitizer and UBSan
make test JUEGO=/path/to/game    # adds the tests that need it
make probar_programa JUEGO=...   # the whole program, with random clicks and choices
make probar_vivo JUEGO=...       # the live script editor and its page (with a Chromium-like browser, if there is one)
make probar_mineria JUEGO=...    # texthooker and image filters; uses the graphics card
make comparar                    # against recordings of the original engine
make probar_windows JUEGO=...    # the Windows build, under Wine
make probar_bionic JUEGO=...     # the engine with Android's C library
```

`tools/cobertura.py` measures how much of the script runs without errors. `tools/comparar/` compares with the original game running under Wine, instruction by instruction and
frame by frame; see [its README](../tools/comparar/README.md).

Copy `tools/local.sh.example` to `tools/local.sh` for the paths of your machine. It is ignored by git.
