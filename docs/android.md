# Android

APK for arm64-v8a and x86_64, Android 7 (API 24) or newer. It carries nothing of the game: you need your own copy.

**Status**: it builds for both processors and the engine passes its tests with Android's libc (see [Tests](#tests)), and it runs on one phone so far. At the end is the list of what to look at.

## Building

You need the NDK r27, the SDK (build-tools 35.0.0 and platforms/android-35), Java, `cmake` and `zip`. The paths go in `tools/local.sh` (see `tools/local.sh.example`).

```sh
. tools/local.sh
tools/deps_android.sh      # once: downloads SDL3, ogg, vorbis, FreeType and shaderc, checks the SHA-256 sums and builds them in terceros/android/
make android               # leaves dist/xuse-rt.apk
```

`SHADERC=0 tools/deps_android.sh` leaves out shaderc, which takes the longest: only the linear and nearest filters remain. The signature is a test key that
is created the first time in `terceros/android/prueba.keystore`. Another key does not update the installed application: it has to be uninstalled, so it is worth keeping.

## Installing and adding the game

1. Copy `dist/xuse-rt.apk` to the phone and open it, or `adb install dist/xuse-rt.apk`.
2. Open xuse-rt once. It asks for "All files access" and creates the folder `xuse-rt/` in the internal storage.
3. Copy the game folder (the one with `HD`, `CD` and `bin`) inside `xuse-rt/juego/`. Upper and lower case in the names do not matter. If it is already somewhere else, for example
   on the card, choose "Elegir..." and tap any file inside it: it is remembered.

| In `xuse-rt/` | What it is |
| --- | --- |
| `juego/` | the game; it is only read |
| `partidas/` | saves, options and `xuse-rt.ini`, in the same format as on Linux and Windows: it can be synced (Syncthing) with `--datos` on the PC |
| `partidas/msgothic.ttc` | the font, if you add it (the game folder works too) |
| `args.txt` | optional: command-line parameters, for example `--escena 4` |
| `xuse-rt.log` | the messages of the last run |

Without the permission it works the same, with everything in the application's private folder (`Android/data/io.github.fran_co_f.xusert/files/juego`): the saves stay inside and cannot be synced.
When the permission is given later they are copied to `partidas/`, if there are no others there. It is not a good idea to have the game open on two devices that sync at the same time.

## Font

The original uses MS Gothic (`msgothic.ttc`), which belongs to Windows and cannot be redistributed. It is in `C:\Windows\Fonts` of a PC with Windows. If it is missing, Android's Japanese font (Noto Sans CJK) is used
and a notice appears at the start: each letter takes the same space as in the original, so lines break in the same places, but the letters look different.

## Gestures

| Gesture | What it does |
| --- | --- |
| tap | click: it acts on lifting the finger, where it is lifted |
| press, move and lift | in menus, correct before releasing |
| hold half a second, or tap with two fingers | context menu (right click) |
| swipe up | history; inside, the text follows the finger |
| swipe down | hide the window; a tap brings it back |
| two fingers resting | skip text while they are there (Ctrl) |
| three fingers | next image filter; some phones keep this gesture for screenshots |
| Back | closes what is open, like Esc; with nothing open, in the game or in the title, asks whether to quit, even if that question is off in the options |

In the options and in Extra, dragging moves the sliders. With the bars that hide themselves, the first tap in their place shows them for a few seconds and the second one presses. The
bars' buttons accept a tap slightly outside, and the menu's rows are taller than with a mouse. A connected mouse, keyboard or gamepad also works.

## What changes

- Always landscape and full screen, with black bars at the sides: the picture is 4:3. Tapping on the bars counts.
- On going to the background the game and the sound stop and `al_salir.xrt` is saved. If Android closes the application meanwhile, next time it goes on from there instead of going to the title.
- The texthooker is off by default; the `xuse-rt` page of the options turns it on.
- It draws with OpenGL ES, with the linear and nearest filters. The Vulkan box on the `xuse-rt` page of the options (`render=gpu` in `xuse-rt.ini`) adds bicubic and Anime4K. It is not the default because not every phone runs it well.

## Tests

- `make probar_gestos`: the translation of gestures (`src/gestos.c`), the paths (`programa/rutas.c`) and the Japanese font against MS Gothic. It is part of `make test`.
- `make probar_movil JUEGO=...`: the whole program with simulated fingers, background, lost textures and keyboard. It is part of `make test JUEGO=...`.
- `make probar_bionic JUEGO=...`: the engine's tests compiled for Android x86_64 and run on the PC with Android's libc, without an emulator. arm64 is only compiled.

What no test touches is `programa/android.c` (permission, choosing the folder, closing) and what the system adds. On the phone, look at:

1. First time: it asks for the permission, opens the setting, and goes on when coming back; `xuse-rt/juego/` appears. "Ahora no" (not now) must let you go on too.
2. Without the game: the notice; "Elegir..." with a file of the game and with one that is not.
3. That the logo, the title, a video and the game start, with sound and without breaks; that Android's bars do not stay visible.
4. Each gesture of the table, and the bars pinned and hidden: whether 10 pixels are enough for the finger.
5. Saving with a comment: that the keyboard does not cover the line, and typing in Japanese.
6. Going home and coming back in the game, in a video and with the comment open: sound stopped, picture right on return. Then force the application to stop from the background and open it again.
7. Quitting from the menu and opening again right away. Turning the phone 180 degrees. A call or pulling down the notifications.
8. With and without `msgothic.ttc`: the notice and the text. There should be no messages in `xuse-rt.log`.
9. `render=gpu`: whether it opens, the filters from the options and at how many frames it runs.
