# Xuse engine: notes on the interpreter (Farthest2015.exe)

Addresses are those of `Farthest2015.exe`, to look them up in a decompiler. [opcodes.md](opcodes.md) is the reference of each opcode, with its uses and
source file. Names in `code style` that are Spanish words are those of our code.
What is marked **(pending)** is not solved: it has to be looked up in the exe, not assumed. No spoilers: no text and no names.

## Checked against the data

| What | Result |
|---|---|
| `0.cd` (labels) and `1.cd` (variables) | every CRC right, no bytes left over (`prueba_base.py`) |
| Jump targets of the tables | 2,862 of 2,862 equal to the label base |
| Text records | 46,578 of 46,578 read completely; none carries ruby |
| Background, sprite, voice, SE and BGM numbers | all exist in the files (`verif_refs.py`) |
| Skeleton: implemented instructions, one by one | 80,269 run, 0 failures, with ASan/UBSan |

**Against the running original** (`tools/comparar`, 2026-12-24): the whole script, instruction by instruction, with continuous clicks, with pauses, with skip and with Ctrl; 0 differences in
returned value, frames taken, PC, stack, skip/cut, live transition, layers (id, image, x, y, order, blend) and variables. The 84 conditional jumps were seen both ways,
and so were the two options of the choice. How it is recorded and what numbers it gives: [tools/comparar/README.md](../tools/comparar/README.md).
Not compared yet: sound, how long text takes to be written (it is taken from the trace), the filters' parameters and auto mode turned on.
Drawing is compared separately, pixel by pixel, with the layers read from the original: section 4.

## 1. CDFiles files

- `NNNN.cd`: counts at +0x124, table at +0x130 with `{u32 scene, u32 label, u32 offset}`, code, pool.
- `0.cd`, labels (`0x4bcbf0`). Encryption: `k = 0x1b; d[i] ^= k; k = ((k ^ 0xa1) >> 1) + i`, on 8 bits.
  `u32 n, u32 offset[n], u16 crc`. At each offset: `u32 m, u32 rel[m], u16 crc` and `m` records
  `{u32 l, name[l], u32 offset, u32 order, u32 id, i32 visited, u16 crc}`. The id can be repeated inside a scene:
  the first label by name order counts (`0x4bd490`).
- `1.cd`, variables (`0x4bbb50`). XOR with `MD5("Farthest_vo_dl" + FF FF FF FF)`, a 16-byte key, repeated.
  `"sVAR", u16 n, u16 crc` and `n` records `{"eVAR", u16 id, u16 l, name[l], u16 crc}`. Bit 0x8000 of the id: local variable
  (21 used, limit 150); without it, global (4 used, limit 20).
- CRC-16/CCITT with initial value 0, stored so that the total is 0 (`0x4a7be0`).

## 2. Frame and tasks

Main loop `0x406f30`: measure time, read input, `tareas_cuadro` (`0x409810`), present, sleep.
`dt` (`0x519098`) is the ms of the previous frame, up to 100. Minimum length of a frame according to option `0x51ed11`:
66, 33, 16 or 1 ms; with skip or Ctrl it does not sleep.

Everything is a task (`tarea_ctor` `0x4ac250`, 0x80 bytes): the script, each transition, the text window, the buttons.
`tareas_actuar` (`0x409970`) goes through them by `orden` and calls `accion`, which returns:

| value | meaning |
|---:|---|
| 2 | call it again in this same frame (more than 2,999 times is an error) |
| 0 | done for this frame |
| 1 | leave the game |
| other | fatal error |

The next task is read **before** running the current one (`0x409986`): if the script creates a task that ends up right behind, it starts in the
next frame. That is why a 500 ms fade at 16 ms per frame lasts one more frame. Measured in the original with every task in view: the script runs
first, then the layers (order 10), and every task created in a frame runs only in the next one (`Tarea.nueva`, `Capa.nueva`).

`accion_sig` (+0x18) is the continuation: the pattern `accion = accion_sig; accion_sig = 0` appears everywhere.
Flags (+0x44): bit 0 alive, 1 visible, 2 suspended, 5 and 6 **(pending)**, 7 has a previous rectangle.
Drawing (`0x409bd0`) goes through another list, by `orden_dibujo` (+0x30), whose high byte is the screen layer.

## 3. Interpreter

There is no `switch`: the handler of the current op **is** the `accion` of the script task. `siguiente_op` (`0x4729c0`) advances the
PC, stores offset and line in the state and sets `accion = opcode_table[op]` (`0x4fb270`). A handler nearly always ends with
`siguiente_op(task); return 2;`. If it returns 0 after advancing, the next op runs only in the next frame: **that 0 matters**.

Instruction: `{u16 op, i16 a, i32 b, u32 line}`. If `b` is a record, it is at `pool + b`, unaligned.
The structures `Estado` (state), `Tarea` (task) and `Capa` (layer), with the original offset of each field, are in `src/xuse.h`.

### Input (`input_actual` `0x52056c`, `input_flanco` `0x520570`)

`input_actual` is what is held; `input_flanco`, what was just pressed (the edge).

| bit | key | bit | key | bit | key |
|---|---|---|---|---|---|
| 0x1 | left click | 0x200 | Alt | 0x40000 | A |
| 0x2 | right click | 0x400 | Home | 0x80000 | Backspace, D |
| 0x4 | middle click | 0x800 | End | 0x100000 | O |
| 0x8 / 0x10 | up / down | 0x1000 | Tab | 0x200000 | X |
| 0x20 / 0x40 | left / right | 0x2000 | Space | 0x400000 | C |
| 0x80 / 0x100 | Page Up / Page Down | 0x4000 / 0x8000 | Enter / Esc | 0x2000000 | Shift |
| | | 0x10000 / 0x20000 | Ctrl / S | 0x4000000, 0x8000000, 0x10000000 | B, N, V |

- `corta` (cut, `0x470450`): wheel (if the option is on), Ctrl held or an edge of `0x20ee007`.
- `avanza` (advance, `0x4704f0`): Ctrl, an edge of `0x4001`, skip on or wheel down (if the option is on).
- `cancelar_skip_auto` (`0x470490`): with `corta`, turns skip and auto off. Both look at the same option, `0x51ed45`.
- `trans_saltada` (`0x51f82e`): the player cut a transition; it cancels the following ones until the next text or wait.

## 4. Images and layers

Image number = `bank * 10,000,000 + index` (`0x40dca0`): 1 = `bg%04d.004` (index>>6, &63), 2 = `bu%04d.004`
(index>>7, &127), 4 = `env.arc`, 0 and 6 = empty surface, 3 = error, 5 = `0x40db80` **(pending)**; negative = whole screen (filters).

Each layer is an AdvObject (`0x4109a0`, 0x234 bytes) with a fixed id: backgrounds 1–10, sprites ("bustups") 11–110 (slot + 10), filters 111–120,
ambient effects 121–130. Op `7a` accepts any id (class 0 = direct; the script uses 1000): it is a list, not a table. In `src/capas.c`,
use `capa_ver`, `capa_tomar` and `capa_quitar`. A new game starts with layer 1 on image 60000000 (`0x421e90(0)`).
Fields: +0x17c id, +0x180 flags (0x30 = blend), +0x184/+0x188 x/y, +0x194 order (24 bits), +0x1a0 image,
+0x1a8/+0x1ac scale in %, +0x1b0 angle in tenths of a degree, +0x1b2 weight 0–256, +0x1b4 blend mode.
The position on screen is x/y minus the anchor and minus the shift +0x18c/+0x190 (`0x40f2b0`). The anchor (`0x40f220`) is bits 0–3 of
+0x180: 1 centre, 2 right; 4 middle, 8 bottom. Background 0, sprite 5.

### Drawing (`src/dibujo.c`, `lienzo.c`, `filtro.c`)

Everything is composed by the CPU at 800x600x32, from back to front by `orden_dibujo`. The MMX routines are the ones used (`0x404110`, table `0x518308`):
0 normal `d + ((s-d)·a >> 8)` per channel, 1 add, 2 multiply, 3 screen, 4 signed add, 5 copy (ignores the weight), 6 dissolve.
Done: 0, 1, 2, 3 (screen, `0x426da0`: `~(~s·~d >> 8)`, used by the cards of Save/Load) and 5. With alpha in the image, `a = weight·alpha >> 8`. If the destination has alpha too there is an integer division (`0x4228e0`).

Filters (op `70`, type + 99 = module): 1 blur, 2 negative, 3 hue/saturation, 4 brightness, 5 grey, 6 monochrome (`pal.arc` palette),
7 rotate, 8 solid colour, 9 inverted brightness, 10 flash, 11 mosaic, 12 zigzag, 13 displacement. They are applied over what is already composed; with weight < 256 or a
blend other than 0 the result is merged with what is below. With blend 5 the weight does not count.

Compared with `comparar_fotos` (4,108 frames, 2026-12-23): 3,815 with something in view, 0 different pixels. The part covered by text and buttons is not
counted: 61.6 % of the screen is seen. It covers backgrounds, sprites, CrossFade and filters 1, 3, 4, 5, 6, 8 and 9.
With the same `orden_dibujo`, the layer created or reused later goes on top (`0x4a7850`, `0x40a530`): `Capa.sec`, set by `capa_tomar`; when reusing a layer without
taking it again, `capa_al_frente` has to be called.
With our interpreter and `pantalla.c` (`comparar_traza -f`): 4,529 frames, 4,287 equal and 5 different. Those 5 are a leftover of the original: a line of
text that goes out of the box (y > 190) stays on screen when it is hidden, until the background changes.

**Transitions** (`src/trans.c`, types of op 0x76, `0x449df0`): 0–3 Wave, 4 Dot4x4, 5–8 SoftEdgeWipe, 9 CrossFade, 10–17 SlideIn, 18–25 SlideOut,
26 Dissolve, 27 Mosaic, 28–31 BoxRolling, 32–35 RollFlip, 36 SmoothCrossFade, 37–40 Zoom, 41–44 Scroll, 45–47 MeltDown, 48 TvPowerSwitch: all of them are there.
RollFlip, Zoom, BoxRolling and 48 use `src/escala.c` (`0x428df0`). Every type the script uses was compared, 0 different pixels: 1,219 frames of the
first 20 and 987 of the last 13 (4–8, 27, 29–31, 36, 46–48). Those the script does not use (11, 13–15, 17–19, 21–23, 25, 28, 41, 43, 45) share code, but
were not compared. Neither were the rotation of `sup_escalar` (always 0 in transitions), its blend with alpha, the third line BoxRolling stretches, nor Dot4x4
always going on top (`0x443460`): removing them changes no recorded frame.
- **Length** (`src/trans_tiempo.h`, shared by `ops_imagen.c` and `pantalla.c`): SoftEdgeWipe lasts longer than the ms asked for (until its 64-pixel edge is out),
  SmoothCrossFade is three stretches of ms/3 and 48 always lasts 700 ms. `Salida.trans_nivel` does not pass the ms: `pantalla.c` counts the steps with `Motor.dt`.
- **Keys** (`0x41e5a0`): in a sequence of absolute times the first key starts at 0 even if it says 1; the length of the second is its own value.
- MeltDown uses `rand()` and the original never calls `srand`. When recording, the hook gives it a series of its own (`gancho_azar`), equal to `Pantalla.azar`; in a
  real game the series depends on what else asked for numbers before, so the columns need not match.
- SmoothCrossFade keeps the new screen of the first frame: that frame has to be composed even if it is not shown (`pantalla_hace_falta`).

**Not checked** in `pantalla.c`: screen layer 0x4000000 (disabling it changes no recorded frame) and that the first frame of the transition only
captures (the fault that was tried did not change the result, so it says nothing). What text, interface and modules not done covered is not compared either:
about 60–65 % of the pixels were seen.
Pending: text and interface. Filters 7, 10 and 11: the script does not use them.

### Layer modules (`src/modulos.c`, `efectos.c`, `pantalla.c`)

Each layer has modules indexed by number (`0x4110e0` creates them by type). Those that do something over time advance with their layer's task (`0x40ea90`):

| type | class | use |
|---:|---|---|
| 1 | PresetModule `0x50581c` | applies the filter set built by op `88`; op `90` sets it |
| 100–112 | filters 1–13 | op `70` |
| 0x6b | solid colour | colour background (`0x412fe0`) |
| 0x72 | noise | ambient 2: `rand()` per recalculated frame, changes every `interval` ms |
| 0x73 | displacement by map | ambient 4; the same core as filter 13 (`0x43d9d0`) |
| 0x74 | tremble | ambient 5: sine, or with flag 1 the 7 points of `0x501300` |
| 0x76 | movement by keys | op `86` |
| 0x77 | animated parts (`.ap`) | op `8b`, 85 uses |

- If the layer has an image, the modules work on a copy of it (`0x40ebf0`). In a whole-screen layer they work on what is already composed and
  **only the first one** draws (`0x40ed5a`); of a set of op `88` only the first is applied too (`0x410520`).
- The vector of displacement and zigzag is (0, r) turned `ang` tenths of a degree (`0x41a39f`): x = -r·sin, y = r·cos.
- An ambient effect reused with the same type keeps the phase (`0x412ec0`). When its time ends it disappears only if its flags ask for it.
- **Drawing order**: a new layer goes above those of equal order after its first drawing, even if another one came to the front in that frame (measured
  in 7:3118; `Capa.recien`). The original does not recompose the screen while nothing changes, so there the new order is seen up to 5 frames later than here.

Compared with `comparar_traza -f` in 149 recordings with modules, nearly all with a real background below: 19,473 frames, 3 different.
One is old text the original leaves for a frame, and two are the case of the order just described. The order of the layers matches in all of them.
With faults put in on purpose, each part of the modules detects them, except where the script does not reach (see below).

**Without uses in the script**, so, written or not, nobody checked them: ambient 1 and 3, filters 7, 10 and 11, banks 4 and 5, repetition of the movement (modes 1 and 2),
two filters in one set, two modules in a whole-screen layer and chained tremble.

## 5. Sound

`0x47aab0(ms, channel, n, play, repeat)`. Channels: 0 BGM `bm0000.bin`, 1 SE `k%04d.bin`, 2 voice `bv%04d.xsa`, 3 CG voice `cgv.bin`.
`n` starts at 1. In SE and voice, file = (n-1)>>8 and entry = (n-1)&255. `n = 0` when stopping means the whole channel.
State of the channel (`0x47abb0`): 1 = quiet, 2 = sounding, 3 = **(pending)**; text treats 2 and 3 the same.

Mixer in `src/mezcla.c`, without SDL (`tools/prueba_mezcla.c`):
- Table of the BIN files: `{u32 size, u32 offset, u32 loop start, u32 samples}`. Samples are 0 in all of them and are calculated when opening (`0x4ae5a0`). 20 of the 23 BGM
  have a loop start; SE and voice, none. At the end it goes back to that sample (`0x4ae850`).
- The buffer is always created at 44,100 Hz, whatever the Ogg: the 2 SE with another rate sound higher or lower, the same as in the original.
- Volume (`0x47e300`): `v = option (0–255) · level (0–0x100) >> 8`, attenuation `4000·log10(v/255)` hundredths of a dB, that is, a gain of `(v/255)²`. By default (`0x46d000`)
  BGM and SE 0x99, voice 0xff; the CG voice uses the option of the voice (`0x47f8b0`). Bits 0–2 of `0x51ed20` set mean that channel sounds.
- Fade (`0x47fce0`, `0x480f50`): `from + ((t << 8) / ms · (to - from) >> 8)`, always from the level it has. On reaching 0 the sound stops.
- Playing something that already sounds does not restart it: it only raises the level. If "repeat" changes it starts again, but keeps the repetition it had (`0x47ffd9`).
- Wait of auto mode (`0x4770bc`): `bytes / 2 · 0x51ed68 (50) + 0x51ed3c (2500)` ms, and also for the voice to end (`0x40aae0`). The bytes are only those of the last line
  of the page (the loop starts at index `+0x34`). When turning it on (`0x4a45b0`) it is the 2500 alone. With skip or auto on, the click cuts them and does not turn the page (`0x4a5230`).
- Save, load and history by key are only attended while a text waits (mask `0x4a5370(0x1ff)`, `0x476780` and `0x476d20`); not in `0x62`, `0x68` and `0x69` (`0x183`).
- Choice (`0x62`): the window hides and the bars stay (`0x470200`). While choosing, `O`, the menu, `S`, `A`, the bar's buttons and hiding (`Esc`) work; hiding ends on releasing the click (`0x520578`, `0x407760`): `guiones/g_eleccion2.txt`.

Checked: the 23 BGM, 3,591 s, equal sample by sample to the Ogg with the loop joined. It was **not** compared with recorded sound of the original.

## 6. The opcodes, by handler

Implemented in `src/ops_*.c`. They return 2 unless stated otherwise. The same, from the script's side, in [opcodes.md](opcodes.md).

**Flow, variables and progress** (`src/ops_flujo.c`)
- `00` / `67` nop (`0x473d20`): advances one instruction and returns **0**.
- `01` assign (`0x473de0`): `var[a] = b` (i32; `variable_puntero` `0x473cb0`: bit `0x8000` local, without it global). Returns 2.
- `02` add (`0x473e10`): `var[a] += b` (i32). Returns 2.
- `08` copy (`0x473f20`): `var[a] = var[(u16)b]`. Returns 2.
- `0d` AND (`0x4740d0`): `var[a] &= var[(u16)b]`. Returns 2.
- `10` label (`0x473d30`): b = id. Marks the label as seen if `visited != -1`. Returns 2.
- `15` jump (`0x4742c0`): a = table index. The target comes from the label base, not from the table's offset. Returns 2.
- `16` / `17` / `1a` conditional jumps (`0x474400`, `0x474460`, `0x474580` -> `0x474340`): a = table index; record `{u32 var_id, i32 value}` (8 bytes). They compare `==`, `!=` and `<=` (signed). They resolve the target in both cases and **always return 0**.
- `22` call (`0x474940`): a = index. Pushes scene and offset **of the 0x22 itself**; limit 20. Returns 2.
- `23` return (`0x475230`): pops, goes back to the 0x22 and advances one. Returns 2.
- `30` computed jump (`0x4751f0` -> `0x474ff0`): record `{u32 var_id, i32 n, u32 dest[n]}` (`n >= 2`). If `1 <= *var < n` it uses `dest[*var - 1]`; out of range, the last entry `dest[n - 1]`. Returns 2.
- `93` memory (`0x478830`): sets bit b (< 600) of `0x51eaa0`, "memory" seen. Returns 2.
- `99` extra flag (`0x478b00`): sets bit `a & 31` in `0x51eb3c`. Returns 2.
- `9d` CG seen (`0x478b30`): if `b != 0`, sets bit `b - 1` in `0x51ea18` (`cg_vista`). Returns 2.

**Text and sub-scenes** (`src/ops_texto.c`; text record: `{u32 voice, u32 size, size bytes}`; with bit 1 of a, a ruby block follows)
- The `size` bytes are `{u32 index, u32 n, n × {u32 length, bytes ^ 0x53}}`. The index is used for "already read".
- Bits of a: 0 = string 0 is the **speaker's name**; 1 = brings a ruby block; 4 always set **(pending)**.
- `3b` state caption (`0x478650`): a = length (limit `0x22`), b = pool offset. Copies the string to `Estado+0x04` (NUL-terminated). Returns 2.
- `40` / `41` (`0x4771c0`, same handler; 41 is with voice): if there is a new voice, cuts the previous one in 400 ms; in the same pass
  it builds the text (`0x475f40`), waits for the writing (`0x476f50`) and for the page's click (`0x476d20`).
- The window's mode decides who waits. `4c` sets it: 0 = the text itself waits and `52`/`53` **do nothing**;
  1 = the text goes on, shows no name, and `52`/`53` wait. With 2, bits 5 and 6 decide, which `4c` cannot set (it stores only 4 bits).
- Voice: character = (voice-1)/100000, with its own mute in the options (`0x51ed34`); number = (voice-1) % 100000 + 1.
- No voice sounds with skip or Ctrl. Skip is cut on reaching an unread text, except with option `0x51ed63`.
- `52` / `53` (`0x476a80`): wait at the end of a line / of a page. b = read index, a = text window.
- `43` (`0x4772a0`): closes the window. Returns 0 if b ≠ 0, otherwise 2.
- `44` ruby (`0x495c10` -> `0x494a60` / `0x494b10`): record `{u16 row, u16 col, u16 length, u16 mode, u32 extra}` (12 bytes) and if `length != 0`, `{u32 size, u8 text[size]}`. Row and column are 1-based and relative to the cursor (`+0x34/+0x36`); `mode` is clamped to 0–3. Returns 2.
- `46` hyperlink (`0x477460` -> `0x492f00`): record `{u16 row, u16 col, u16 length, u32 var_id, i32 table_index, u32 extra}` (18 bytes). Validates the target in the table and the label base and registers the link in `Estado.texto`. Returns 2.
  It is active if its variable is not 0 and its target is not a page already open (`0x464870`: the parent notes scene and label of the followed link in `+0x632`/`+0x63e`, `0x467740`); otherwise it is ordinary text.
  While the **last** text shown brings an active link (`0x4a2180` -> `0x48f7e0`; those of earlier texts of the page do not count): showing it turns skip and auto off
  (`0x46d200`, according to `0x51ed42` and `0x51ed43`), Ctrl held does not pass the wait (`0x475d50`; a click, Enter or pressing Ctrl again does) and advancing makes an autosave (`0x467c60(4)`).
- `47` return from sub-scene (`0x4776c0` -> `0x46f570(1, 0)` + `0x467560`): if `0x51ed42`/`0x51ed43` are on (by default `true`, `0x46d000`) it turns skip/auto off; fails if the depth (`0x519588`) == 0; otherwise it clears windows, layers and text (`0x46f570(1, 0)`), cuts the voice and the sub-scene's sound, pops the parent `Estado`, sets `dt = 0` (`0x519098`), waits `0x51ed7c` (100 ms, `0x477680` returns 0) and restores scene/PC and the parent's looping sounds (`0x46eda0` -> `0x46e6f0` + `0x47d2b0`, returns 2). It does not kill the active transition. The initial handler returns 2. Opening lives in `subescena_abrir` (`0x470cc0` -> `0x470990`, a whole copy of `Estado`, limit 10).
- Text cursor (`Estado.texto +0x34` row, `+0x36` column): updated in `0x475f40` (`0x4b97b0` + `0x487b50`, counting CP932 characters with `0x4b9390`; in mode 1 it is fixed with `0x487bc0`), `0x52` (`0x476780`) adds an empty line to the cursor and fixes it, and it goes back to 0 on turning the page (`0x476d20` -> `0x46f4b0` -> `0x4870c0`) or on clearing everything (`0x46f570`).
- `48` set root (`0x477900` -> `0x467670` -> `0x463d50`): if depth > 0, discards the parent states and leaves the current one at level 0. Returns 2.
- `49` (`0x477990`): `{u16 row, u16 column, u16 length, u16 size, u32 color, u32 color2}`. Row and column from 1, relative
  to the cursor (+0x34, +0x36). Colours 0xFF000000–0xFF000002 = special values (none, default, parameter). Returns 2.
- `4a` default font (`0x477af0`): record `{u16 size_code, u32 color1, u32 color2}` (10 bytes). Decodes the size (`0x491d80`, table `0x4fa850` = `{0, 25..175}`) if it falls in 10–1000 (`Estado+0x58`), and the colours (`0x491e30`) to `Estado+0x5c/+0x60/+0x64`. Returns 2.
- `4e` indent (`0x494750` -> `0x494700`): no pool; `b = {u16 row, u16 col}` (1-based, relative to the cursor). Returns 2.
- `4f` window skin (`0x477be0` -> `0x467b40`): no pool; `b` = skin id in `Estado.texto+0x30`. Returns 2.
- `50` window position (`0x477c90`): no pool; `b = {i16 x, i16 y}` in `Estado.texto+0x20/+0x24`. Returns 2.
- `4c` text mode (above) and `4d` text reveal style in +0x1c: 0 normal, character by character; 1 instant; 2 all lines at the same time (`0x486540`).

**Image**
- `54` background (`0x422380`): removes backgrounds 1–10. b = index + 1 (0 = only remove), goes to id 1 and is marked as a seen CG.
  a = 1–3 adds in id 2 the background image a + 4, with order 1.
- `8e` sprites (`0x4347b0`): a = number of records of 0x2c bytes
  `{u16 flags, u16 slot 1–100, u16 image, u16 order, i16 x, i16 y, char module[32]}`. Flags: bit 0 set (if not, remove),
  bit 1 no fade, bit 2 keep the object. `module` is always empty and what follows its NUL is garbage.
  If some record lacks bit 1, and there is no transition, skip or cut: it creates a 500 ms CrossFade, returns **0** to capture
  the old screen, applies the sprites in the next frame and waits for the end. Otherwise it applies them at once.
- `8f` remove sprites (`0x434900` -> `0x434460`): cancels skip/auto with input and removes all sprites (layers 11–110). Returns 2.
- `90` (`0x434960`): `{u16 slot, u32 order, u32 n}`. Applies to the sprite filter set n - 1 of op `88`; n = 0 removes it.
- `70` filter (`0x415a30`): `{u32 id 0–10, u8 blend, u24 order, u32 type 0–13, u8, u8, u16, parameters}`. id 0 removes all;
  type 0 removes that one. The parameters are converted with table `0x5013e4` (one function per type; they take from 0 to 28 bytes).
- `76` transition (`0x449df0`): `{u32 ms, u32 flags, u8 layer, u24 order}`, a = type. Kills the active transition. Flags bit 0
  hides the window; bit 0 or 1 removes the sprites. It is only created if effects are on and there is no skip or cut. Always returns **0**.
- `71` (`0x449d40`): waits for the end of the transition; if the player cuts, kills it and sets `trans_saltada`. At the end returns **0**.

| type of `76` | class | function | type | class | function |
|---|---|---|---|---|---|
| 00–03 | Wave | 448fd0 | 1c–1f | BoxRolling | 4427a0 |
| 04 | Dot4x4 | 443460 | 20–23 | RollFlip | 4465f0 |
| 05–08 | SoftEdgeWipe | 4481e0 | 24 | SmoothCrossFade | 447760 |
| 09 | CrossFade (3,368 of 3,670 uses) | 442c70 | 25–28 | Zoom | 449800 |
| 0a–19 | Slide | 446f10, 447120 | 29–2c | Scroll | 446be0 |
| 1a | Dissolve | 442f30 | 2d–2f | MeltDown | 445e50 |
| 1b | Mosaic | 446160 | 30 | TvPowerSwitch | 448960 |

CrossFade: ms between 1 and 30,000; level = t·256/ms; the old image is drawn on top with weight 256 - level. It loses one frame before
starting (`0x40aac0`).

**Layers and effects** (`src/ops_capas.c`). All return 2 except the waits. Most start with `{u8 class, u32 n}`, which gives the id: class 0 and 1 direct,
2 = +10, 3 = +0x6e, 4 = +0x78.
- `7a` create or reuse (`0x414590`): `{class, n, u8 band, u32 order, i16 x, y, u16 w, h, u8 blend, u16 weight, u8 visible}`. On reuse, scale, rotation and anchor stay.
- `7b` delete (`0x414820`). One property each: `7c` visible, `7d` anchor, `7f` place, `80` scale, `82` weight, `83` blend, `84` image `{.., u8 bank, u32 n, u8 frame}`.
- `86` move (`0x413540`): `{.., u32 mode, u32 flags, keys}`; the flags say which fields each key brings (`0x501380`). `87` waits for it to end.
- `88` filter set (`0x415b50`): `{u32 set, filter, order, type; u16 blend, weight; parameters}`. Set 0 removes all, filter 0 removes that set.
- `8b` animated parts, with the name of the `.ap` (32 bytes). `8a` waits for a module to end.
- `8c` ambient (`0x4153c0`): `{u32 n, u8 band, u24 order, u32 type, parameters}`. n = 0 removes all, type 0 removes that one. `8d` (`0x4155c0`) waits for it.

**Loose backgrounds and whole-screen effects** (`src/ops_efectos.c`; the drawing, in `pantalla.c`)
- `55` background n (`0x422440`): `{u8 n 1–10, u8 band, u32 order, u32 image + 1, u8 mark}`. n = 0 removes all, image 0 removes that one. Returns 2.
- `56` colour background (`0x4224a0`): `{u8 n, u8 band, u32 order, u32 color}`, red in the low byte. Returns 2.
- `6d` shake (`0x442000`): `{u32 speed, x, y}`. Four points of `0x500b30` at full strength and then it goes down at speed/4 per second (minimum 50).
- `6e` flash (`0x441550`): b = colour; 100 ms at half weight, added. It is the only one that does not look at the effects option, and the only wait that cuts neither skip nor auto.
- `6f` punch (`0x441a00`): `{u32 ms, i32 type 0–8}`, table `0x500b68`. Enlarges a copy of the screen along half a sine and comes back.
- `72` / `74` close to black / to white (`0x44a2f0`): b = ms. It advances the PC right away and leaves the next op in `accion_sig`; at the end (`0x44a1f0`) it hides the
  window, removes all layers and sets, and sets background 1 to that colour. b >> 16 chooses a closing by brightness that the script does not use: it gives an error.
- `77` mask transition (`0x444090`): `{u32 mask, i32 edge, u32 ms, u32 flags, u8 layer, u24 order}`. Like `76`, but the old one goes away following the grey of the
  mask. The blend is another routine (`0x4296b0`), which rounds differently from the normal one. Mask 0 and |edge| < 2 are not used: they give an error.
- `6d`, `6e`, `6f`, `72`, `74` and `77` return 0. Without effects, or with skip or a cut, they advance without creating anything (`72` and `74` close anyway).

Compared in 64 more recordings (7,292 frames, 2 different: the menu screen left from before recording, in 6:17, and the case of the order in 7:3121).
Of 21 faults put in on purpose, 19 are detected. The other two: with the script's edges (-80, -30, 10 and 30) the mask never gives alpha 1, so no
difference is possible there; and the drawing order of an effect never equals that of a layer, so which goes on top in that case is **not checked**.

**Sound** (`src/ops_sonido.c`)
- `57` BGM (`0x473530`): a = fade in ms (limit 30,000), b = track. It repeats. `58` (`0x4735a0`): stops it; b = 0, the whole channel.
- `59` BGM crossing (`0x473610`): record `{i32 ms, u16 old, u16 new}` (8 bytes). Limit 30,000 ms (0 with skip, Ctrl or `ms < 1`). Starts `new` (repeating) and turns `old` off (if `old == 0`, turns off 1–23 except `new`). Returns 2.
- `5a` SE (`0x4736f0`): `{u32 ms, u8 repeat, u32 n}`, unaligned (9 bytes). With skip only those that repeat start.
- `5b` (`0x4737a0`): stops SE b with fade a.
- With skip or Ctrl the fades of `57`, `58`, `59` and `5a` become 0; that of `5b` does not.

**Chapters, waits and interface** (`src/ops_sistema.c`)
- `36` start chapter (`0x475460` -> `0x4753b0`): record `{u32 label_id, u32 label_order}` (8 bytes). Looks up by id (`0x4bd490`) and by order (`0x4bd400`). In `modo_juego` 1 or 2 it only advances (returns 2). In normal mode it requires `cap_id == -1`, marks `etiqueta_vista`, sets `cap_id = label_order`, advances the PC in `accion_sig` and returns 2; the continuation `0x4753b0` stores the history point and returns **0**.
- `37` end chapter (`0x475780`): record `{u32 label_id, u32 label_order}` (8 bytes). In normal mode it requires `cap_id != -1`, clears it to `-1`, marks `etiqueta_vista` and jumps to the target of `label_order` (`0x4bd400`). Returns 2.
- `38` clear chapter (`0x475970`): record `{u32 label_id, u32 label_order}` (8 bytes). Clears the active chapter (`cap_id = -1`) and marks `etiqueta_vista`. Returns 2.
- `39` clear the chapter history (`0x475af0`): no arguments. In normal mode it requires `cap_id == -1` and clears the history list (`0x464a40`). Returns 2.
- `62` choice (`0x472d10` -> `0x472ba0` -> `0x472bd0`): a = number of options (1–5), b = pool with `a × {u32 length, bytes ^ 0x53}`. Hides the window (`0x470200`), turns skip/auto off if `0x51ed42`/`0x51ed43`, clears `trans_saltada`, opens the choice screen (`0x47a960`) and returns **0**. When one is chosen (`0x4793b0`), it turns skip/auto off if `0x51ed42`/`0x51ed43`, stores the 1-based index in variable `"rv"` (`0x8000`, `vars_local[0]`) and advances (returns **0**).
- `66` wait for time (`0x475cd0` -> `0x475bf0`): no pool; `b = {u16 ms, u16 skippable}`. The start returns 2; each frame (`0x475bf0`) cancels skip/auto with input, subtracts `dt`, cuts if `skippable != 0` and there is a cut or `trans_saltada` (setting `trans_saltada` if it was a cut), and advances on reaching 0; it always returns **0**.
- `68` wait for click (`0x4784b0` -> `0x478370` -> `0x4783a0`): no pool; if `b == 0` turns skip and auto off; clears `trans_saltada` and returns 2. It goes through `0x478370` (returns **0**) and in `0x4783a0` advances with an advance input, skip or auto (except Ctrl held without an edge when `b == 0`); returns **0**.
- `69` wait for the end of SE (`0x473940` -> `0x473810`): no pool; hides the window, clears `trans_saltada` and returns 2. In `0x473810`, if the SE channel (`0x47abb0`) stopped sounding it advances; if it still sounds and there is skip or a cut it stops it (`0x46e3f0`); returns **0**.
- `91` credits (`0x4788d0` -> `0x454a60` -> `0x4788a0`): `b` = index of the staff roll (0 or 1). Clears `trans_saltada`, calls `0x46f570(1, 1)` (hides windows, removes layers/sets and cuts all sound), hands over to `0x454a60` and returns **0**; at the end it advances and returns 2, with skip and auto off (`0x46e6f0`).
- `94` end of extra mode (`0x4789a0`): with `modo_juego == 0` it only advances (returns 2); in mode 1 or 2 it goes to `0x46f150` / `0x46f320` (`0x46f570(1, 1)` + extra screen `0x450720`) and returns 2.
- `96` end of the game (`0x478330` -> `0x45b6f0` -> `0x45b690`): turns skip/auto off, calls `0x46f570(1, 1)` and goes to `0x45b6f0` (returns 2), which goes to the title screen `0x45b690` (returns 2).
- `97` video (`0x478ab0` -> `0x409090` -> `0x408ed0` -> `0x478a80`): no pool; `b = {u16 id, u16 skippable}` (`mv%04u.bin`). Calls `0x46f570(1, 1)`, clears `trans_saltada`/skip/auto, starts the video and returns 2; at the end it advances and returns 2.
  A black background stays below and, if it is cut, the last frame stays as the background (`0x409046`, `0x408d50`).

## 7. What is known of the rest

The 82 opcodes used by the script are implemented. The entries of `ops_tabla.c` still `NULL` are opcodes that the engine defines in `0x4fb270` but the script of 最果てのイマ COMPLETE never uses (0 occurrences).

## 8. Letters and text layout (`src/letra.c`, `src/texto.c`)

- **Font table** (`0x4fa870`, `0x488040`): only two fonts registered in the game: id `0` (`MS Gothic`, face 0 of `msgothic.ttc`) and id `1` (`MS PGothic`, face 1). The font file is configured by path (it is not copied to the repo); FreeType is optional (`FREETYPE=0` compiles with fallback metrics).
- **Glyph rasterizing** (`0x49c5d0` modes 0–3, `0x49c8f0` + `0x49c420` modes 4–6; initial setting `0x51ed40 = 6` in `0x46d000`):
  - Mode 6 scales the `MAT2` matrix by 2×, gets `GGO_GRAY8_BITMAP` (`0..64` with `(v * 65) >> 8`), reduces 2×2 → 1×1 (`0x49c420`, `(a+b+c+d) >> 2` and odd edges `>> 1` / `>> 2`), and expands to `0..255` with `(q * 0xff) >> 6`.
  - With FreeType and `msgothic.ttc` (`FT_LOAD_NO_BITMAP`): for weight `< 550` (400) the 2× box comes from even coordinates (1× scaled by 2×); for weight `>= 550` (600, semi-bold) it applies `FT_Outline_Embolden` with strength `FT_MulFix(upem, y_scale) / 24`, advance `+1` and a 2× box not rounded to even. The vertical clipping of `GetGlyphOutlineA` clips the outline to `[-(tm_height - tm_ascent) * scale, tm_ascent * scale]`. The cell advance `gmCellIncX` (`+0xe4`, used by ruby in `0x48b3f0` / `0x48cb50`) is `(adv1x * 2 + bold) >> 1` at 2×.
- **Shadow and outline** (`0x4897d0`, `0x489a90`, `0x489b80`, `0x489c50`, `0x489f20`, `0x489990`): the outline dilates the mask in `[-|bx|, +|bx|] × [-|by|, +|by|]` adding `src / 3` saturated to 255; shadow/outline/glyph are composed on the letter's RGBA surface with `0x428b50` -> `0x432320` -> `0x431220` (`((c - d) * a) / na + d`, an exact integer division different from `0x4228e0`).
- **Layout** (`0x48bac0` -> `0x48bd00`, `0x48bfc0`, `0x48c520`, `0x48c5a0`): line break when passing the field's width or at `\n`; verified in `0x48bd00` that the original engine has **no** kinsoku table (rules for the start/end of a line). It supports indent per logical row (`0x4e` / `0x48e730`), format by range (`0x49` / `0x4a` / `0x492000`), ruby (`0x44` / `0x48c880` / `0x48a0a0` modes 0–3 with inherited colour and `gmCellIncX`), hyperlinks (`0x46` / `0x48e840` / `0x492bb0` with the active check `0x48e5b9` and underline with shadow `0x48a3a0`) and substitution of the player's name (`0x4a3110`).

## 9. Dialogue window and the UI tasks (`src/ventana.c`)

The resources live in `wnd.arc` (`TextWnd0.004`–`TextWnd8.004`, `WaitIcon.004`, `SysTray.004`, `BlogStackBar.004`, `ChapterBar.004`). The drawing tasks of the original are interleaved with the layers and effects in `pantalla_componer` according to `orden_dibujo`:

1. `0x4a4da0` (`0x0600272e`, `WindowIconTray`): draws nothing (`return 0`).
2. `0x4a1b70` (`0x06002738`, `TextWindow`): table of 9 skins in `0x517678` (step `0xb0`), initial position `(67, 50)` (`0x486e3c`/`0x486e43`). Each skin composes on an RGBA surface cell 0 with alpha `0x80` (`DAT_0051ed12`) + cell 1 with `0x100` (and cells 2+3 for the name box in skins 0 and 6), drawn with 4-slice (`0x4a3560` / `0x49c350`).
3. `0x486d00` (`0x0600274c` body / `0x06002756` name, `AdvText`): reveal (`0x486100` / `0x486540` / `0x4866a0`) with `retardo = 2` frames and `vel_ms = 20` (`DAT_0051ed38`), styles 0/1/2 (`op 0x4d`). On creation (`0x485f10` -> `tarea_enlazar(0)`), it does not draw in the frame it is created. Inactive hyperlinks (`*var == 0` or target already in `sub_pila`, `0x492bb0 case 0xb` + `0x48e5b9`) are left out.
4. `0x4a57a0` (`0xfe0003e8`, `WindowWaitIcon`): `WaitIcon.004` cells 0–6 (`0x4fa4cc`, `0x4fa504`, `0x4fa53c`), 150 ms per frame, modes 0–5 and 7 (hidden), anchors 0 (screen), 1 (window) and 2 (end of the last character `0x48f690`). `ventanas_ocultar` (`0x46fd80`) only hides `T_VISIBLE` without clearing `wait_mode`; `0x43` (`0x4772a0`) also sets `espera = 0` (`0x4a1940`); `0x66` (`0x475bf0`), `0x68` (`0x4783a0`) and `0x69` (`0x473810`) call `0x4a5850`/`0x4a5960` directly; `0x40` (`0x4a59f0`) links the task again, skipping that frame's step. `0x4f` also calls `0x4a59f0` if the window exists, even hidden: the positions become those of the new skin.
5. `0x4a4e60` (`0xfe002738`, `WindowIconTray`): `SysTray.004` at `(304, 581)`, cell 0 with `0x80` + cell 1 with `0x100` + 8 buttons (`0x4fa558`).
6. `0x497d10` (`0xfe002774`, `BlogStackBar`): `BlogStackBar.004` top bar at `(416, 0)`, text `"root scene"` (or `titulo`, `+0x5e8`, in sub-scenes: what follows `'?'` in the name of the label it was entered by, up to 64 bytes, `0x492e20`) in MS PGothic 14/400 at `(531, 6)` and expand button, cells 2/3, at `(778, 5)`.
7. `0x497d50` (`0xfe00277e`, `BlogStackBar`): drawer at `(610, 30)`, cells 13/14, graphic counters (`0x488f30`, cell 15, widths `0x4fa780`) aligned bottom-right at `(669, 47)` and `(690, 47)`, and 3 buttons (`0x4fa720`–`0x4fa768`).
8. `0x49b800` (`0xfe002788`, `ChapterBar`): `ChapterBar.004` at `(0, 0)`, cells 0/1 and chapter name (`0x475310`, taken from the label name in `0.cd` after `'?'` up to `'|'`) in MS PGothic 12/400 at `(73, 6)`.
9. `0x47a940` (`0xfe000005`, `Dest2` / choice `0x62`): `Dest.004` cells 0 (`0x80`) + 1 (`0x100`), 4 vertical states of height `0x29` (41), 4-slice `{0x4a, 0x29, 0x4a, 0}` (`0x479e10`, `0x49bca0`, `0x49bda0`, `0x49c1c0`), width `max_w + 0x78` in `[148, 619]`, vertical step `0x31` (49), centred in 800×600 (`0x4796d0`). State machine `0x47a900` (table `0x565698`, states 1–10): entrance scaled in X with `sqrt(t/300)` (delay `i*100 ms`), navigation by keyboard (`E_ARRIBA`/`E_ABAJO`/`E_IZQ`/`E_DER`/`E_ENTER`) and mouse (`mx, my`, `E_CLIC`, `0x4793b0` / `0x479fe0`), blinking `11×50 ms` (`0x47a320`–`0x47a350`), exit with `1 - sqrt(t/300)` and alpha fade in the chosen option (`0x47a420`–`0x47a570`). Text in MS Gothic 24/600 at `(x+60, y+7)` (shadow at `+1, +1`), colour `0xffffff` normal and `0x80ffff` highlighted (`0x47a700`).
- **Click on hyperlinks (`0x477d90` -> `0x470cc0` -> `0x46ee20`)**: during `esperar_brn` (`0x476780`) and `esperar_p` (`0x476d20`), before the normal advance, the mouse over an active hyperlink (`0x46`) updates its visual state (`ENLACE_HOVER` / `ENLACE_PULSO`) and opens the sub-scene (`subescena_abrir`) when the button is released. A frame goes by (`0x40aac0`) and only then `0x46ee20` clears the page like `0x4870c0` (flags, cursor and links). The voice is not cut.
- **Returning from a link (`0x47` -> `0x46e6f0`)**: the original stores the whole text of the page in the state and rebuilds the window. We store which instructions built it (`texto.pag`, up to 96) and `pagina_rehacer` repeats them without voice or waits. In mode 0, that of all the script's links, the instruction it returns to is the `0x40` itself: it runs again and the text comes out whole, without being written again.
- **Differences left in the first 213 recordings** (26,765 frames, 355 different). 215 from `e1/0i0-c30`: Wine's `_mbsstr` is a jump to `strstr` and cuts the chapter title at a second byte `0x7c`; imitating that cut gives 0. It is not the code page (the prefix has ACP 932) and it does not happen on Windows. 133 from `e1/6i17-c30`: the scene captures the screen from before the jump, which we do not have when starting cold. The other 7 are those of before: 4 in `m2/125i91-c12`, 2 in `m4/7i3108-c150` and 1 in `e2/7i3104-c30`.
- Choice `0x62` comes out equal (`guiones/g_eleccion.txt`). So do returning from a sub-scene and loading inside one (`guiones/g_enlace.txt`).

### Map of `0x477d90` (`espera_teclas_comunes`), base of the screens and yes/no dialog

During the player's waits (`0x476780` `esperar_brn`, `0x476d20` `esperar_p`, `0x472bd0` `op62`, `0x4783a0` `op68`, `0x473810` `op69`), `0x477d90` asks the bars (`0x498160` top, `0x49bab0` chapter, `0x4a5230` bottom) and dispatches screens or actions before the normal click. The mask of `0x4a5370` enables bits in `SysTray` (`0x1ff` in `esperar_brn`/`esperar_p`; `0x183` in `0x68`/`0x69`, which turns off history, save and load).

| Function | What it opens / does | Trigger (key / button) | When it is disabled |
|---|---|---|---|
| `0x408860` (`0x407690(0)` → `0x407760`) | **Hide window**: stores in `0x51e9f0` which UI tasks were visible and hides them; any click, Enter, Esc or Shift restores them (`0x407690(1)`) | **Esc** (`0x8000`), **middle click** (`0x4`), **Shift** (`0x2000000`, code `9`) or button 6 of `SysTray` | If `auto` or `skip` is on (`0x477d90`); `0x4a5230` turns `auto` off first with Esc/right click |
| `0x4088e0` (`0x4080b0` → `0x46bf80` → `0x469850(1)`) | **Save**: `0x407690(0)`, 300 ms crossfade, Save screen (`0x469850(1)`); on closing restores the UI | Key **`X`** (`0x200000`, code `2`), button 3 of `SysTray` or menu `0x9c48` | With `modo_juego == 1` (`0x467390() & 1 == 0`) and when `0x4a5370` turns off bit `0x08` (`0x183`) |
| `0x408950` (`0x407e90` → `0x46c0d0` → `0x469850(0)`) | **Load**: `0x407690(0)`, 300 ms crossfade, Load screen (`0x469850(0)`); if cancelled restores the UI | Key **`C`** (`0x400000`, code `3`), button 4 of `SysTray` or menu `0x9c47` | With `modo_juego == 1` (`0x467390() & 2 == 0`) and when `0x4a5370` turns off bit `0x10` (`0x183`) |
| `0x408830` (`0x408800` → `0x408130`) | **Context menu**: in the exe it opens `TrackPopupMenuEx` with Save (`0x9c48`), Load (`0x9c47`), Options (`0x9c59` → `0x4810f0` → `0x4840f0`), Hide (`0x9c4a`), History (`0x9c5e`), Back to title (`0x9c49`, with yes/no dialog), Chapter jump (`0x9d05`), mutes and Quit (`0x9d04`) | **Right click** (`0x2`) or **Space** (`0x2000`, code `10`) | If `auto` or `skip` is on (`0x477d90`) |
| `0x4089c0` (`0x407ed0` → `0x4691a0` → `0x4682a0`) | **Chapter jump (`ChapterJump`)** | Key **`V`** (`0x10000000`) or button of `ChapterBar` (`0x49bab0` → `2`) | Outside `modo_juego == 0` or without a visible `ChapterBar` |
| `0x476550` (`0x476510` → `0x4764e0` → `0x420840`) | **History (`Backlog`)**: turns `skip` and `auto` off, 200 ms crossfade, `ventanas_ocultar()`, opens the history | **Wheel up**, **`Backspace`/`D`** (`0x80000`, code `8`), button 2 of `SysTray` or menu `0x9c5e` | When `0x4a5370` turns off bit `0x04` (`0x183`) |
| `0x467560` / `0x4675e0` | **Go back 1 sub-scene / jump to level `0..sub_prof`** (restores the target `Estado` and enters through `0x46eda0`) | Buttons 1–3 and drop-down list of `BlogStackBar` (`0x498160`: `2` up 1, `3` next, `4` root `0`, `5..14` level `code - 4`) | `0x467560` requires `sub_prof > 0`; `BlogStackBar` requires `modo_juego == 0` |
| code `0xb` of `0x4a3fd0` | **Options** (in the original, a Windows dialog that stops the game) | Button 5 of `SysTray` or key **`O`** (`0x100000`) | When `0x4a5370` turns off bit `0x80` |
| `0x4a3fd0` (inside `SysTray`) | Button 0 / **`A`** (`0x40000`, code `6`): toggles `auto`; button 1 / **`S`** (`0x20000`, code `7`): toggles `skip`; button 7 (code `13`): toggles pinning the bars (`DAT_0051ed61`) | Keys `A`/`S` or click on buttons 0, 1 and 7 | `A`/`S` respect bits `0x01`/`0x02` of `0x4a5370` |

- **Common base of the screens** (`src/pant_ui.c`): `SubModeCommon.004` lives in `gd.arc` (`0x4563f0`, `0x456440`, up to 55 cells); `SubModeInterface` (`0x456c70`) and `SubModeThumbnail` (`0x457b80`/`0x458af0`) share the handling of buttons and darkened backgrounds (`0x436510`, `-20`).
- **Background of the screens** (`0x46bee0`, `0x4a74c0`): the window is hidden (`0x407690(0)`) and what is left is blurred with `0x43e670` (radii 2 and 1) and darkened by 20. The dialog does the same with whatever is below it. Thumbnails are taken from before hiding.
- **Bars that hide** (`0x51ed61`, button 7 of `SysTray`): `SysTray` goes down 22 px in 200 ms (`0x4a4ab0`); the other two fade in 300 ms (`0x497ab0`, `0x49b590`) after 6 s in view. They come back in 100 ms with the mouse over them (the area of `SysTray` is `304..`/`581..` with a 10 px margin, `0x4a3f50`) or when the title changes.
- **Yes/no dialog** (`YesNoDialog.cpp`: `0x4a7060`, `0x4a6410`, `0x4a6120`, `0x4a6270`, `0x4a6770`, `0x4a6920`, `0x4a6b40`): uses `YesNoDialog.004` from `wnd.arc` — frame cells 0 (`bg_alfa`) + 1 (`0x100`), 4-slice `{74, 14, 74, 10}`, max. `520×91`; button cells 2 + 3, 4 states side by side every `142 px`, 4-slice `{7, 6, 7, 7}`, max. `142×28`. Font MS PGothic 16/600 with shadow `(1, 1)`, 1 or 2 lines split at `'\n'`; Esc/right click cancel as No when `cancelable` is on.

## 10. Code

- `src/guion.c` scenes and labels, `tareas.c` scheduler, `interp.c` PC and jumps, `ops_*.c` opcodes, `ops_tabla.c` the table.
- To add an op: function in `ops_*.c`, declaration in `ops.h`, pointer in `ops_tabla.c`.
- Drawing, sound and text are asked for through the `Salida` interface; the engine does not know SDL. `src/pantalla.c` composes the frame from `Estado.capas` and connects through `trans_capturar` and `trans_nivel`.
- `tools/prueba_guion.c` has two tests without a window: each implemented instruction separately, and the 172 scenes with simulated clicks.
  Today 147 reach their end, 14 are subroutines (they stop at their `23`), 2 close a previous chapter when started cold (they stop at `37`) and 9 go around scene 4, which waits for clicks on its hyperlinks (`46`) to break the loop of scenes 21 and 22.
- `tools/prueba_ops.c` tests in memory the ops of groups A, B, C and E, including both branches of each comparison, `30` out of range, the sub-scene stack up to its limit, chapters `36`–`39` and the ops with external screens.

## 11. The program (`programa/`)

`programa/` puts the window, input, sound and saves around the interpreter, with SDL3; `programa.h` says what is in each file. `make programa`; `./xuse-rt FOLDER`, the one with `HD/` and `CD/`.
- Click, Enter or wheel down advance; Ctrl skips while held; S skip, A auto; F5 saves and F9 loads the quick save (they ask, according to the options); F11 or Alt+Enter, full screen.
  Like the original, by default it runs at 30 frames per second and stops when it loses focus: both are changed in the options. S and A are only attended
  while there is text, a choice or a wait (`0x4a5230`). On quitting it saves `al_salir.xrt`; `--seguir` starts from there.
- **Saves** (`src/partida.c`): a format of our own. While the script waits for the player that moment is saved, with the waiting op as the place (`0x46ba30`); if something is moving (only F5
  and on quitting) the picture taken at the start of each page is saved. The original does not save the page's text (`estado + 0x48` comes back empty): on loading, `0x46e6f0` repeats the saved op and the text is
  written again, with its voice. It is written to a temporary file that is then renamed; a truncated or damaged save gives a message and changes nothing. Global variables, read text and CGs go separately, in `sistema.xrt`. If a field is added to `Estado`, compilation fails until it is added to `CAMPOS`.
- **Video**: MPEG-1 + MP2 with `terceros/pl_mpeg.h` (MIT). It loses the last frame.
- **Font**: `--fuente msgothic.ttc` (or the variable `XUSE_FUENTE`). It is remembered in `fuente.txt`, next to the saves. `msgothic.ttc` is also looked for next to the saves and in the game folder. On Windows the system's is used. With another font (`fuente_es_sustituta`) the measures are those of MS Gothic: ascent 220/256 and fixed width, `(size + 1) / 2` for half-width.
- **Touch screen and Android** ([android.md](android.md)): `src/gestos.c` translates fingers into the usual buttons, without SDL; `programa/movil.c` says what is under the finger and handles the background; what is only Android's is in `programa/android.c`.
- **Screens and bars** (`src/pant_ui.c`, `pant_guardar.c`, `pant_opciones.c`, `pant_historial.c`, `pant_titulo.c`, `ventana.c`):
  - **Entrance** (`0x4508d0` → `0x450870` → `0x44f7b0`, `gd.arc/Entrance.004`): the first thing on opening the game (except with `--escena`, `--seguir` or `--prueba`); with Ctrl held it goes straight to the title. Background (cell 0), sign (3) at `(0x71,0xa6)`, counter (13x16 digits, cell 1, right-aligned at `(0x1ec,0xad)`) and button (2) at `(0x120,0x1be)`. The counter (`0x51eb50`) adds `rand() % 10000` per visit and is saved (block `sENT`). On accepting (button or Ctrl): black in 1000 ms (`0x44f720`), video `mv0000.bin`, which can be cut (`0x44f6b0`), and title.
  - **Title** (`0x459320`, `gd.arc/Title.004`): the music is `sonido_tocar(0xd)`, which counts from 0; the music op subtracts 1 (`0x47aab0`), so in `mezcla_sonar` it is **14**. It is reached after the entrance, by op `0x96` and by *Back to title*, always with the animation (`0x45b6f0`, state 1). States (table `0x561ee0`, filled in `0x4f0a7c`): 2000 ms fade to the background, 1000 pause, wave behind the logo 2000 (`0x4599a0`: mask = grey of cell 11, random angle, amplitude up to 50 pixels), logo 2000, and the buttons in 500 ms each, with 0/200/400/600 of delay. Any key (`0x216e07f`), the wheel or Ctrl skips it. Buttons `0x4fb808`: Start `(626,221)`, Load `(626,250)`, Extra `(626,300)`, Quit `(626,369)`. Start fades to the blurred title and then to black (1000 ms each, music in 1000); Quit, 2000 ms. O, right click and Space open the options; in the original they are Windows dialogs (`0x481250` and the menu of `0x408130`).
  - Against the original: the entrance is equal except for the counter's number, and the logo animation is equal pixel by pixel once its random angle is found. The title of the original starts about 5 frames after cutting the video.
  - **Bars**: `SysTray` (`0x4a5230`), `BlogStackBar` (`0x498160` + `subescena_ir` `0x467560`/`0x4675e0` back/forward/root/drop-down) and `ChapterBar` (`0x49bab0`); a click on a bar never advances the text.
  - **Save and load** (`0x469850`, `wnd.arc/Save.004`): 10 pages × 5 slots (`ranura_01.xrt`..`ranura_50.xrt`) with date and thumbnails `100×75` + `400×300` (`0x4603e0`), yes/no confirmation (`YesNoDialog.004`) on overwriting/loading/deleting, and safe detection of damaged files. F5/F9 (`rapida.xrt`) and `--seguir` (`al_salir.xrt`) are ours: the original has no quick save (its only accelerator key is Alt+Enter; the «クイック…» resources have no code) and no script uses op `0x92`.
  - **Options and context menu** (`0x4840f0`, `0x408130`): the dialogs and the menu are read from the exe and drawn here; each control, what it changes and how it is tested, in [options.md](options.md).
  - **History** (`0x41f0f0`..`0x4213d0`, `wnd.arc/LogWnd.004`): exact limit of `500` lines (`0x4213d0`) split at `72` CP932 bytes (`0x41f0f0`), `15` visible, draggable bar, wheel/keys, voice playback on click (`0x41f080`), and it is cleared on loading a save (`0x46bb40`/`0x46ea80` → `0x420ec0`).
  - **Saving**, details: it opens on the page of the last slot used (`0x51ed48`, block `sULT`; the NEW badge is `0x51ed4c`), with no slot chosen; a click chooses, and the button, Enter on the chosen one or a double click (`0x52057c`) execute (`0x46b8a0`); Esc/right click/X/C release the chosen one or close (`0x46a060`); saving or deleting releases the chosen one; loading an empty one offers to start from the beginning (`0x46a6c0`). The card's text is not smoothed; its second line is `estado + 4`, set by ops `0x36` (`0x4672d0`, up to 34 bytes) and `0x3b`. The preview is only repainted if the highlight changes (`0x46b200`) or with the whole screen: right after saving with a double click the previous one stays, the same as in the original. The history puts an empty line before each text (`0x421250`).
  - **Save and load, frame by frame** (`pant_guardar.c` by states, table `0x565430`; `paso_gc` in `programa/partidas.c`). Asked for in frame k: in k+1 the windows hide, in k+2 the screen appears with sound 3 and one row is read per frame (from the title, everything one frame earlier). The sign comes in and out in 200 ms. On closing, the game fades in 300 ms and the windows come back at the end. On loading: those 300 ms, 1000 ms to black (cuts the voice and turns SE and BGM off in 1000, `0x407b10`), 1500 ms to the save without windows and only then the page is written (`0x46ec30`, `0x46ea80`); the history and the autosave stack are emptied, and one of type 0 is pushed. A click cuts the entrance fades, not the one to black (`0x4077b0`). `0x477d90` attends X and C also with skip or auto and during `0x62`, `0x68` and `0x69`.
  - **Compared with the original** (`tools/comparar/guion.py` and `xuse-rt --entrada`, the same input file): Save, Load (empty, full, dialogs and back to the game), history, bars, sub-scenes and title. Equal except for the cut of the chapter name made by Wine (114 pixels), the phase of the wait icon, the thumbnails (up to 19 of difference because of the reducer) and ±1 in the title.
- **Extra submenu and Extra screens** (`src/pant_titulo.c`, `src/pant_extra.c`; the content is read from `Farthest2015.exe` with `src/exe.c`: groups, pages, titles, music, voices and credits, and each scene is located by the name in the header of its `.cd` and the label in `0.cd`):
  - The Extra button (`626,300`) goes to the submenu (`0x4597c0` state `0xf` → `0x45a710`, background `Title.004` cell 1, 5 buttons in `0x4fb8a8`, unlocking `0x517eec` + `0x457970` + `0x4fba5c`). Coming back from any screen enters through state 9 (`0x45b720` → `0x45a200`) without repeating the logo animation.
  - The 4 screens launched by `0x45b470`: **CGMode** (`0x44cbd0`, table `0x500110`, 5 characters, 9 pages, 113 groups + **CgModeViewer** `0x44d010`, `CgViewer.004`), **BgmMode** (`0x44b490`, `BgmMode.004`, 22 tracks, table `0x5001d0`/`0x500540`; track 21 requires bit 0 of `0x51eb3c`), **ReminiscencesPart** (`0x4524c0` + `RmSceneList` `0x4529c0`, `SceneList.004`, table `0x4fe200` with 418 entries resolved against `0.cd`, plays with `modo_juego = 1` and comes back by op `0x94`) and **VoiceMode** (`0x45dd50`, `VoiceMode.004` + `wss.bin`, tables `0x4fbc00`/`0x4fb7a8`/`0x4fb620`). **Credits** (op `0x91`, `0x454a60` / `0x453e20` / `0x454220`, `0x517f30`, 2 types): backgrounds by key frames with interpolated crop, shift and weight (`0x453990`), text that comes in from below at `t_entra` and leaves at `t_sale`, and at the end it darkens subtracting brightness (`0x436510`). They are equal to the original in the three input scripts `creditos*`. `ExtraMode` (`0x450720`) is empty in `Farthest2015.exe` (`0x450070` launches no scenario).
  - The two buttons on the right of the voice screen (`programa/voces.c`): **save** (`0x45e520`) writes `who-line.wav` (`0x4fb534`, `0x4fb568`): 46-byte header (18-byte `fmt`, `0x4ae400`) and what `ov_read` gives at 16 bits, without padding; the original asks for a folder (`SHBrowseForFolder`) and ours for the file. **Windows sound** (`0x45d6f0`, `0x45e420`): asks, saves in `Documents\Xuse\最果てのイマ COMPLETE\システムボイス` (or in the folder chosen, with option `0x41b`) and sets the value of `HKCU\AppEvents\Schemes\Apps\<name>\.current` (names in `0x517e78`, which one in `0x4fb620 + 28 * line + 8`; it opens the first that exists, creates none). `0x45b890` does not receive the path and writes what was left on the stack: measured, the path of `wss.bin`. Ours writes that of the WAV. Outside Windows the button stays off.
  - **Global unlocks** (`0x45ee00`–`0x45fd90`, kept in `sistema.xrt` without breaking old files):
    - `0x51ea18` (`cg_vista`, `sBIT` 2): 0-based bits set by `op 0x54`, `op 0x55` (`mark != 0`) and `op 0x9d` (`b - 1`); they unlock groups and variants in `CGMode`/`CgModeViewer`.
    - `0x51eaa0` (`memoria`, `sBIT` 3): bits `0..599` set by `op 0x93`; they unlock scenes and characters 8–12 in `ReminiscencesPart`.
    - `0x51eaec` (`memoria_vista`, `sBIT` 4): set on playing a scene (`0x453780`), turns the NEW badge off.
    - `0x51eb38` (`voz_vista`, `sVOZ`, initially `0x67f`): bits `0..15` per character `(voice - 1) / 100000` on playing a voice (`0x45ffe0`).
    - `0x51eb3c` (`banderas_extra`, `sEXT`): set by `op 0x99` (`|= 1 << (a & 31)`). Bit 0: track 21 of `BgmMode`; bit 1 (`0x44cc60`): unlocks `CGMode`; bit 2 (`0x4579e0`): unlocks `VoiceMode`; bit 3: second page of characters in `VoiceMode`; bits 4..31: single characters in `VoiceMode` (`0x4fbc00[ch] + 4`).
- **Chapter jump** (`src/pant_capitulos.c`, `0x4691a0`, `wnd.arc/ChapterHistory.004`): history of up to 60 snapshots (`0x5195a8`, optional block `"mCPH"` in saves), pushed in `op 0x36` and cleared in `op 0x39`. 3×20 grid, current marker (cell 4), white/grey text according to the cursor, and a forced mode without cancel when there are future chapters (`0x4753b0`).
- **Autosave A/B/C** (`AutoPila` in `src/partida.c`, `0x5195dc`): circular stack of 3 entries in RAM (types: 0 on starting/loading, 1 after choice `0x62`, 4 before advancing a page with hyperlinks `0x46`), including the chapter history. The original does not show them on the load screen but in the context menu, submenu オートセーブ (`0x9c5b`..`0x9c5d`, with a question according to `0x51ed1c` bit 5; `0x407f50` -> `0x467e70`), and they load with the same fades; they do not go to disk.
- **Comment on saving** (`0x46b840`, dialog `0xa3` in `src/pant_guardar.c`): up to 64 CP932 bytes (32 full-width characters), kept in optional block `"mCOM"` and shown in the third line of the card (`0x46b4d0`).
- **Logo and start** (`0x450a70` → `0x450a40` → `0x421b70` → `0x450a10` → `0x4509b0` → `0x450970` → `0x4508d0` → `0x450870`, `src/pant_entrada.c`):
  - **Logo**: `1000 ms` fade to image `10000002` (`bg0000.004` cell 2), `3000 ms` still (`0x450a10`, in `Farthest2015.exe` it plays no voice on channel 2; `0x4508d0` stops channel 2 in `1000 ms` anyway if it were sounding) and `1000 ms` fade to black. Each phase is cut independently with a click (`edge & 0x20ee007`), the wheel or Ctrl (`0x449c40`). With Ctrl held when the logo ends it jumps straight to the title (`0x450870`).
  - **Entrance** (`0x44f7b0` → `0x44f770` → `0x44f720` → `0x44f6e0` → `0x44f6b0`): during the entrance fade (`1000 ms`) the button does not respond and a click only cuts the fade; releasing the button starts `1000 ms` to black, where a click only cuts that fade and goes on to the video (`mv0000.bin`) without cutting it.
- **Text for mining vocabulary and image filters** (not in the original): [texthooker.md](texthooker.md).
- `make probar_programa JUEGO=...` runs it without a window or sound card, with random clicks, links and choices.
