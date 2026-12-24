# Mining vocabulary and image filters

None of this is in the original game. The code comes from `ccrt`, another engine by the same author, adapted; each file says from which one.

## `xuse-rt.ini`

In the data folder, next to the saves (`~/.local/share/xuse-rt/` on Linux, or that of `--datos`). Lines are `key=value`; what is missing keeps its default
value. The program only writes `filtro`, when it is changed with F8, and leaves the rest as it was. Command-line options are valid for that run.

| Key | Option | Default | |
|---|---|---|---|
| `texthooker` | `--texthooker PORT` | `6677` | port on 127.0.0.1; `0` = off |
| `capturas_historial` | `--capturas N` | `16` | pages kept with their picture to search them (0 to 64; 1.4 MB each) |
| `filtro` | `--filtro NAME` | `lineal` | `lineal` (linear), `cercano` (nearest), `bicubico` (bicubic) or the name of a shader without `.glsl` |
| `texto_nitido` | | `1` | `1` = the letters are drawn at the resolution of the window and the filter does not touch them; `0` = with the picture, as in the original ([sharp text](sharp-text.md)) |
| `shaders` | `--shaders FOLDER` | | another folder with mpv shaders, besides those below |

With `--prueba`, `--entrada` and `--probar-*` the texthooker stays off unless it is asked for on the command line.

## Text

A WebSocket server that only listens on this machine, with the same protocol as ccrt (version 2): yomiocr, texthooker-ui and Yomitan work without changes.
As the port is the same too, the game opened second gives a message on the console and goes on without a texthooker.

- **`ws://127.0.0.1:6677/`**: each line as UTF-8 text, without line breaks.
- **`ws://127.0.0.1:6677/ccrt`**: JSON messages with a field `tipo` (type). On connecting, the greeting arrives and, if there is one, the last line:

```json
{"tipo":"hola","protocolo":2,"juego":"最果てのイマ COMPLETE"}
{"tipo":"linea","n":3,"texto":"…","hablante":"…","voz":123456,"escena":3}
```

- `voz` (voice): the script's number, `-1` if there is none. It carries both things: the bank is `(voz - 1) / 100000` and the sound, `(voz - 1) % 100000 + 1` (`0x41f080`).
  If the line has several, `voz` is the first and `"voces":[…]` is added with all of them, up to 16 (it never happens in the script; ccrt does not have it; whoever does not know it ignores it).
- `hablante` (speaker): the name in the window, `""` if there is none. `escena`: scene number. `n`: counts since the program was opened.

Requests, with an optional numeric `ref` that comes back in the answer:

| Request | Answer |
|---|---|
| `{"pedir":"captura"}` | `{"tipo":"captura","ruta":"….png","ancho":800,"alto":600}`: the screen right now, without filter or notices |
| `{"pedir":"voz","id":123456}` | `{"tipo":"voz","id":123456,"ruta":"….wav"}`: 16-bit WAV, as it is on disk, without the game's volume |
| `{"pedir":"linea"}` | the last `linea` |
| `{"pedir":"buscar","antes":"…","texto":"…","despues":"…","archivos":1}` | `{"tipo":"encontrada","texto":"…","voz":…,"atras":3,"coincide":24,"ruta_voz":"…","ruta_captura":"…"}` |

If it cannot be done: `{"tipo":"error","pedido":"…"}`. `buscar` (search) looks at the last 1024 pages, including those that were skipped, and picks the one with the most bytes of
context equal on each side (among equals, the newest). `texto` is the whole page; `voz`, that of the piece where the word is; `atras`, how many pages
ago. `ruta_captura` is the screen when that page finished appearing, `""` if it is no longer there. Loading a save or going back to the title empties it, like the history.

The files go to `$XDG_RUNTIME_DIR/xuse-rt/` (or `tmp/` in the data folder). The last 8 captures and 32 voices are kept: copy them soon.

### What a line is (`programa/mineria.c`)

- It is sent when the text is complete and the script waits for a click (ops `0x40` in mode 0, `0x52`, `0x53`, `0x62`, `0x68`); in auto mode, as soon as it is complete. If the script closes the page
  without waiting, on closing. After `0x52` the page goes on: only what is new is sent.
- The script's lines are joined with nothing in between and their indent (`U+3000`) is removed. Ruby (`0x44`) and links (`0x46`) go in separate records, so they are never mixed in.
- In text modes without a place for the name (`0x4679d0`) the name is drawn as the first line, and that is how it goes in `texto`, with an empty `hablante`.
- While skipping (S or Ctrl) nothing is sent. If the skip ends on a page, that page goes whole.
- On returning from a sub-scene the page is built again (`0x46e6f0`): that is not new text and is not repeated. Nothing is sent on loading either; the page where the save starts is written again on
  screen and goes when it ends, like any other.
- Each option of a choice (`0x62`) is a line.

### Inside

`programa/texthooker.c` runs in its own thread. The game's thread leaves it the line or the picture and goes on: it never waits for a client, nor for a PNG to be written or a voice to be decoded. For each
client up to 1 MB unread is kept, and after that it is cut off; so is one that does not greet within 5 s. `src/mineria.c` (record and search), `src/protocolo.c` (WebSocket and JSON) and `src/grabar.c` (PNG and WAV) use neither SDL nor sockets.

## Filters

F8 goes to the next one and Shift+F8 to the previous one; they can also be chosen on the `xuse-rt` page of the options (the original uses no function key, `0x406550`). They are applied when taking the 800x600 frame, or the video's, to the window.

- `lineal`: the usual one, the same drawing call as before. `cercano`: sharp pixels. `bicubico`: Catmull-Rom.
- The mpv `.glsl` files of fragment type (`//!HOOK MAIN`; without `COMPUTE`, `TEXTURE` or `BUFFER`, up to 16 textures per pass) in the `shaders` folder of the data or the one next to the program. Those of
  [Anime4K](https://github.com/bloc97/Anime4K) (bloc97, MIT licence, `shaders/LICENSE-Anime4K`) are included. They are compiled when chosen, which stops the picture for 0.2 to 1 s.
- `bicubico` and the shaders need a build with `libshaderc` (detected by itself; `make programa SHADERC=0` leaves it out), SDL 3.4 and SDL's `gpu` renderer with SPIR-V. If something is missing, `lineal` and `cercano` remain.

## Tests

- `make test` and `make asan` run `tools/prueba_mineria.c`: text, record, search, JSON, WebSocket, PNG and WAV; with `JUEGO`, also every text of the script.
- `make probar_mineria JUEGO=...`: `tools/probar_texthooker.py` (a client against `xuse-rt` without a window; it compares the text with that of the `.cd` files, read on its own, and only prints counts and sums) and
  `xuse-rt --probar-filtros WIDTHxHEIGHT` (SDL's `offscreen` driver: size, edges, difference from the linear one, F8 and milliseconds; the binary in `build/asan` has to be given `--shaders`).
