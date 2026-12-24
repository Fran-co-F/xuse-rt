# Xuse opcodes

The script instructions of **最果てのイマ COMPLETE** (`Farthest2015.exe`, 2015), as understood from the executable and checked
against the running game. Addresses are those of the original handlers, so every statement here can be looked up.

To edit the script without dealing with any of this, see [script.md](script.md).

- [Script files](#script-files)
- [How instructions run](#how-instructions-run)
- [All opcodes](#all-opcodes)
- Reference: [flow](#flow), [variables](#variables), [chapters](#chapters), [text](#text), [images](#images),
  [layers and modules](#layers-and-modules), [transitions and screen effects](#transitions-and-screen-effects),
  [sound](#sound), [waits and choices](#waits-and-choices), [system](#system)
- [Opcodes the game never uses](#opcodes-the-game-never-uses)

**Status.** The opcode table (`0x4fb270`) has 158 entries, `00` to `9d`. The game's script uses 82 of them in 84,713 instructions,
and all 82 are implemented (`src/ops_*.c`). What is not known is marked *unknown*; nothing here is a guess. The full engine notes,
with drawing, sound and every screen, are in [engine.md](engine.md).

## Script files

Scripts are in `HD/CDFiles`. All numbers are little-endian.

**`NNNN.cd`: one scene.**

| Offset | Content |
|---|---|
| `0x00` | `MD5("Farthest_vo_dl" + u32 scene number)`. The original checks it (`0x4ba190`, `0x4bb930`) |
| `0x10` | 16 bytes, different in every scene. The original only compares them with those of the scene already loaded; how they are made is *unknown* |
| `0x20` | internal name, XOR `0x16`, NUL-terminated, in `0x104` bytes. The Extra menu finds its scenes by it (`0x4fe200`) |
| `0x124` | `u32` jump table entries, `u32` code size in bytes, `u32` pool size |
| `0x130` | jump table: `{u32 scene, u32 label, u32 offset}` per entry |
| after the table | code: 12 bytes per instruction |
| after the code | pool: the records instructions point to, unaligned |
| last 16 bytes | MD5 of everything before. The original does not check it |

An instruction is `{u16 op, i16 a, i32 b, u32 line}`. `a` and `b` are the operands; `line` is a position in debug data (`.sdb`) that
never shipped (`0x4ba9b0`), not a source line; nothing else uses it. When an opcode takes a record, `b` is its offset in the pool. Text bytes in the pool are CP932, XOR `0x53`.

**`0.cd`: labels.** Decryption, on 8 bits: `k = 0x1b`, then for each byte `d[i] ^= k; k = ((k ^ 0xa1) >> 1) + i`. It holds, per
scene, records `{u32 length, name, u32 offset, u32 order, u32 id, i32 visited, u16 crc}`. Jumps are resolved by label here, not by
the offset in the jump table (`0x4bd490`).

**`1.cd`: variables.** XOR with `MD5("Farthest_vo_dl" + FF FF FF FF)`, repeated. It holds variable ids and names.

Checksums are CRC-16/CCITT with initial value 0, stored so that the total is 0 (`0x4a7be0`).

## How instructions run

There is no `switch`: the script is a task whose action **is** the handler of the current opcode. `0x4729c0` moves to the next
instruction and installs its handler. What the handler returns matters:

| Returns | Meaning |
|---:|---|
| 2 | keep going in this same frame |
| 0 | done for this frame; the next instruction runs in the next one |
| 1 | leave the script (back to the title, or quit) |

In the reference, **yields** means the opcode returns 0, and **waits** that it stays until something finishes. The others return 2.

Terms used below:

- **Cut**: the player clicks, turns the wheel (if that option is on) or holds Ctrl (`0x470450`). Cutting a transition also skips the
  following ones until the next text or wait (`0x51f82e`).
- **Skip** and **auto**: the two reading modes. Most opcodes that show something turn them off when the player cuts, if the option
  says so (`0x470490`).
- **Variable id**: bit `0x8000` set is a local variable (up to 150), clear is a global one (up to 20).
- **End of a scene**: after the last instruction comes the first one again (`0x4baa10`).
- **Band and order**: where something is drawn. The band picks a group and the order, 24 bits, the position inside it. With the
  same order, the newest goes on top.

## All opcodes

The source file names come from the debug strings of the executable; when there are several, the handler reaches code of all of them.

| Op | Name | Uses | Handler | Name in the code | Original source file | Section |
|---|---|---:|---|---|---|---|
| `00` | nop | 1 | `0x473d20` | `op00_nop` |  | [Flow](#flow) |
| `01` | set variable | 49 | `0x473de0` | `op01_var_poner` |  | [Variables](#variables) |
| `02` | add to variable | 3 | `0x473e10` | `op02_var_sumar` |  | [Variables](#variables) |
| `08` | copy variable | 1 | `0x473f20` | `op08_var_copiar` |  | [Variables](#variables) |
| `0d` | AND variables | 3 | `0x4740d0` | `op0d_var_and` |  | [Variables](#variables) |
| `10` | label | 895 | `0x473dd0` | `op10_etiqueta` |  | [Flow](#flow) |
| `15` | jump | 442 | `0x4742c0` | `op15_saltar` |  | [Flow](#flow) |
| `16` | jump if equal | 82 | `0x474400` | `op16_si_igual` |  | [Flow](#flow) |
| `17` | jump if not equal | 1 | `0x474460` | `op17_si_distinto` |  | [Flow](#flow) |
| `1a` | jump if less or equal | 1 | `0x474580` | `op1a_si_menor_igual` |  | [Flow](#flow) |
| `22` | call | 3,094 | `0x474940` | `op22_llamar` |  | [Flow](#flow) |
| `23` | return | 46 | `0x475230` | `op23_retornar` | ScriptStd.cpp | [Flow](#flow) |
| `30` | computed jump | 1 | `0x4751f0` | `op30_saltar_var` | ScriptStd.cpp | [Flow](#flow) |
| `36` | chapter start | 251 | `0x475460` | `op36_cap_inicio` | ScriptStd.cpp | [Chapters](#chapters) |
| `37` | chapter end | 251 | `0x475780` | `op37_cap_fin` | ScriptStd.cpp | [Chapters](#chapters) |
| `38` | chapter clear | 251 | `0x475970` | `op38_cap_limpiar` | ScriptStd.cpp | [Chapters](#chapters) |
| `39` | clear chapter history | 4 | `0x475af0` | `op39_cap_borrar_hist` | ScriptStd.cpp | [Chapters](#chapters) |
| `3b` | state caption | 2 | `0x478650` | `op3b_etiqueta_texto` |  | [Text](#text) |
| `40` | text | 30,958 | `0x4771c0` | `op40_texto` |  | [Text](#text) |
| `41` | text (same handler) | 15,620 | `0x4771c0` | `op40_texto` |  | [Text](#text) |
| `43` | close text window | 578 | `0x4772a0` | `op43_cerrar` |  | [Text](#text) |
| `44` | ruby | 37 | `0x495c10` | `op44_ruby` | TextRuby.cpp | [Text](#text) |
| `46` | hyperlink | 214 | `0x477460` | `op46_hipervinculo` | ScriptText.cpp | [Text](#text) |
| `47` | return from sub-scene | 160 | `0x4776c0` | `op47_volver_sub` | ScriptText.cpp, SoundObject.cpp | [Text](#text) |
| `48` | make current level the root | 2 | `0x477900` | `op48_fijar_raiz` | ScriptText.cpp | [Text](#text) |
| `49` | font over a range | 565 | `0x477990` | `op49_fuente` | ScriptText.cpp | [Text](#text) |
| `4a` | default font | 2 | `0x477af0` | `op4a_fuente_def` |  | [Text](#text) |
| `4c` | text mode | 9 | `0x476610` | `op4c_modo` |  | [Text](#text) |
| `4d` | reveal style | 276 | `0x4766c0` | `op4d_estilo` |  | [Text](#text) |
| `4e` | indent | 24 | `0x494750` | `op4e_sangria` | TextIndent.cpp | [Text](#text) |
| `4f` | window skin | 9 | `0x477be0` | `op4f_aspecto` |  | [Text](#text) |
| `50` | window position | 9 | `0x477c90` | `op50_posicion` |  | [Text](#text) |
| `52` | wait, same page | 1,117 | `0x476cb0` | `op52_espera` | Make01_Sound.cpp, ScriptText.cpp | [Text](#text) |
| `53` | wait, new page | 501 | `0x476cd0` | `op53_espera_pag` | Make01_Sound.cpp, ScriptText.cpp | [Text](#text) |
| `54` | background | 2,195 | `0x422380` | `op54_fondo` | LocalSaveUtility.cpp | [Images](#images) |
| `55` | background slot | 252 | `0x422440` | `op55_fondo_n` |  | [Images](#images) |
| `56` | solid background | 3 | `0x4224a0` | `op56_fondo_color` | LocalSaveUtility.cpp | [Images](#images) |
| `57` | play music | 542 | `0x473530` | `op57_bgm` |  | [Sound](#sound) |
| `58` | stop music | 579 | `0x4735a0` | `op58_bgm_parar` |  | [Sound](#sound) |
| `59` | cross-fade music | 47 | `0x473610` | `op59_bgm_cruce` |  | [Sound](#sound) |
| `5a` | play sound effect | 2,633 | `0x4736f0` | `op5a_se` |  | [Sound](#sound) |
| `5b` | stop sound effect | 890 | `0x4737a0` | `op5b_se_parar` |  | [Sound](#sound) |
| `62` | choice | 1 | `0x472d10` | `op62_seleccion` | ScriptSelection.cpp | [Waits and choices](#waits-and-choices) |
| `66` | wait for time | 205 | `0x475cd0` | `op66_esperar_ms` |  | [Waits and choices](#waits-and-choices) |
| `67` | nop (same handler as 00) | 2 | `0x473d20` | `op00_nop` |  | [Flow](#flow) |
| `68` | wait for click | 84 | `0x4784b0` | `op68_esperar_clic` | BlogStackBar.cpp, ChapterBar.cpp, WindowIconTray.cpp, WindowWaitIcon.cpp | [Waits and choices](#waits-and-choices) |
| `69` | wait for sound effect | 32 | `0x473940` | `op69_esperar_se` | BlogStackBar.cpp, ChapterBar.cpp, WindowIconTray.cpp, WindowWaitIcon.cpp | [Waits and choices](#waits-and-choices) |
| `6d` | shake | 198 | `0x442000` | `op6d_sacudida` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `6e` | flash | 88 | `0x441550` | `op6e_destello` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `6f` | punch zoom | 87 | `0x441a00` | `op6f_golpe` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `70` | filter | 457 | `0x415a30` | `op70_filtro` | AdvObjectScript_Filter.cpp, LocalSaveUtility.cpp | [Images](#images) |
| `71` | wait for transition | 3,908 | `0x44a1c0` | `op71_esperar` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `72` | fade to black | 217 | `0x44a360` | `op72_cerrar` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `74` | fade to white | 11 | `0x44a390` | `op74_cerrar_blanco` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `76` | transition | 3,670 | `0x449df0` | `op76_transicion` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `77` | mask transition | 234 | `0x444090` | `op77_mascara` |  | [Transitions and screen effects](#transitions-and-screen-effects) |
| `7a` | create layer | 91 | `0x414590` | `op7a_capa` | AdvObject.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `7b` | delete layer | 89 | `0x414820` | `op7b_borrar` | AdvObjectScript.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `7c` | layer visibility | 6 | `0x414460` | `op7c_visible` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `7d` | layer anchor | 5 | `0x413940` | `op7d_ancla` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `7f` | layer position | 12 | `0x413bb0` | `op7f_lugar` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `80` | layer scale | 1 | `0x413cd0` | `op80_escala` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `82` | layer weight | 38 | `0x413f10` | `op82_peso` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `83` | layer blend mode | 1 | `0x414050` | `op83_mezcla` | AdvObject.cpp, AdvObjectScript.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `84` | layer image | 10 | `0x414180` | `op84_imagen` | AdvObjectScript.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `86` | keyframed movement | 19 | `0x413540` | `op86_mover` | AdvObjectScript.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `87` | wait for movement | 9 | `0x413820` | `op87_esperar_mover` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `88` | filter set | 45 | `0x415b50` | `op88_preset` | AdvObjectScript_Filter.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `8a` | wait for module | 73 | `0x416200` | `op8a_esperar_modulo` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `8b` | animated parts | 85 | `0x416310` | `op8b_partes` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `8c` | ambient effect | 240 | `0x4153c0` | `op8c_ambiente` | AdvObjectScript_Env.cpp, LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `8d` | wait for ambient effect | 1 | `0x4155c0` | `op8d_esperar_ambiente` | LocalSaveUtility.cpp | [Layers and modules](#layers-and-modules) |
| `8e` | sprites | 10,271 | `0x4347b0` | `op8e_bustup` | LocalSaveUtility.cpp | [Images](#images) |
| `8f` | remove all sprites | 414 | `0x434900` | `op8f_bustup_borrar` | LocalSaveUtility.cpp | [Images](#images) |
| `90` | apply filter set to a sprite | 651 | `0x434960` | `op90_modulo` | LocalSaveUtility.cpp | [Images](#images) |
| `91` | credits | 2 | `0x4788d0` | `op91_creditos` |  | [System](#system) |
| `93` | unlock scene replay | 418 | `0x478830` | `op93_memoria` |  | [System](#system) |
| `94` | end of scene replay | 418 | `0x4789a0` | `op94_fin_extra` | ExtraMode.cpp | [System](#system) |
| `96` | end of game | 1 | `0x478330` | `op96_fin_juego` | ExtraMode.cpp, LocalSaveUtility.cpp | [System](#system) |
| `97` | video | 5 | `0x478ab0` | `op97_video` |  | [System](#system) |
| `99` | unlock flag | 8 | `0x478b00` | `op99_bandera_extra` |  | [System](#system) |
| `9d` | mark CG as seen | 6 | `0x478b30` | `op9d_cg_vista` |  | [System](#system) |

## Flow

| Op | Operands | What it does |
|---|---|---|
| `00`, `67` | | Nothing. Yields |
| `10` | `b` = label id | Marks the label as visited, if it is one that is tracked |
| `15` | `a` = jump table index | Jumps |
| `16`, `17`, `1a` | `a` = jump table index, `b` → `{u32 var, i32 value}` | Jumps if the variable is `==`, `!=` or `<=` (signed) the value. Yields, whether it jumps or not |
| `22` | `a` = jump table index | Calls: pushes the scene and the offset of this very instruction. 20 levels |
| `23` | | Returns to the `22` and moves on to the next instruction |
| `30` | `b` → `{u32 var, i32 n, u32 dest[n]}`, `n` ≥ 2 | Jumps to `dest[var - 1]` if 1 ≤ `var` < `n`, and to the last entry otherwise |

## Variables

| Op | Operands | What it does |
|---|---|---|
| `01` | `a` = variable, `b` = value | `a = b` |
| `02` | `a` = variable, `b` = value | `a += b` |
| `08` | `a`, `b` = variables | `a = b` |
| `0d` | `a`, `b` = variables | `a &= b` |

## Chapters

`36`, `37` and `38` take `b` → `{u32 label id, u32 label order}`. While replaying a scene from the Extra menu they only move on.

| Op | What it does |
|---|---|
| `36` | Opens a chapter: marks its label, takes its title from the label name (after `?`, up to the vertical bar) and saves a chapter-history snapshot. Yields |
| `37` | Ends the open chapter and jumps to the second label |
| `38` | Forgets the open chapter without jumping |
| `39` | Empties the chapter history. An error inside a chapter |

## Text

### `40`, `41`: text

Both have the same handler; in this script `41` always has a voice and `40` never does. `b` → `{u32 voice, u32 size, size bytes}`; the bytes are `{u32 read index, u32 n}` followed by `n` strings
`{u32 length, bytes XOR 0x53}`, one per line.

| Bit of `a` | Meaning |
|---|---|
| 0 | string 0 is the speaker's name |
| 1 | a ruby block follows. It is always empty in this game: ruby comes from `44` |
| 4 | always set in this script; *unknown* |

- **Voice**: speaker = `(voice - 1) / 100000`, clip = `(voice - 1) % 100000 + 1`; 0 means no voice. A new voice fades the previous one
  out in 400 ms. There is no voice while skipping or holding Ctrl.
- **Read index**: remembers which texts were read. Skip stops at an unread one, unless the option allows it.
- In text mode 0 the text itself waits for the click and then starts a new page. In mode 1 it does not wait: `52` and `53` do.

### Decoration

Rows and columns are 1-based and count characters from where the text cursor is. These opcodes go **before** the text they affect.

| Op | Operands | What it does |
|---|---|---|
| `44` | `b` → `{u16 row, col, length, mode; u32 extra}`, then `{u32 size, text}` if length is not 0 | Ruby over a range. Mode 0–3 |
| `46` | `b` → `{u16 row, col, length; u32 var; i32 jump table index; u32 extra}` | Makes a range a link. Clicking it opens a sub-scene |
| `49` | `b` → `{u16 row, col, length, size; u32 color, color2}` | Size and colours of a range |
| `4a` | `b` → `{u16 size; u32 color, color2}` | Default size and colours |
| `4e` | `b` = `{u16 row, u16 col}` | When that row wraps, the lines that follow start at that column |

Colours are `0x00BBGGRR`. `0xFF000000` to `0xFF000002` mean none, default and parameter.

Font sizes are encoded in 16 bits (`0x491d80`): with the top four bits 0, the low 10 bits are a signed percentage, added to 100 if bit 11 is
set (minimum 5); with `0x1000`, a step from 1 to 7 of 25 % each, added to or subtracted from 100 if bit 11 is set.

### Window and pages

| Op | Operands | What it does |
|---|---|---|
| `3b` | `a` = length (up to 34), `b` → text | Caption stored in the state; it is what save slots show |
| `43` | `b` | Hides the text window. Yields if `b` is not 0 |
| `4c` | `b` = mode 0–2 | Text mode: 0 the text waits by itself, 1 `52` and `53` wait and names are not shown in their box. The script never uses 2 |
| `4d` | `b` = 0–2 | Reveal: letter by letter, all at once, or every line at the same time (`0x486540`) |
| `4f` | `b` = skin | Look of the text window |
| `50` | `b` = `{i16 x, i16 y}` | Position of the text window |
| `52` | `b` = read index | Waits for the click and goes on below, on the same page. Nothing in mode 0 |
| `53` | `b` = read index | Waits for the click and starts a new page. Nothing in mode 0 |

### Sub-scenes

Clicking a link (`46`) saves a whole copy of the state, up to 10 levels, and jumps to the destination.

| Op | What it does |
|---|---|
| `47` | Goes back to the page with the link: clears the screen, stops the sub-scene's sound, waits 100 ms, restores the state, rebuilds the page and resumes looping sounds |
| `48` | Discards the levels below, so that there is nowhere to go back to |

## Images

An image number is `bank × 10,000,000 + index` (`0x40dca0`). Bank 1 is backgrounds (`bg%04d.004`, 64 per file), 2 sprites
(`bu%04d.004`, 128 per file), 4 `env.arc`, and 0 and 6 an empty surface. A negative number means the whole screen.

| Op | Operands | What it does |
|---|---|---|
| `54` | `b` = background + 1, `a` | Removes all backgrounds and sets this one; 0 only removes. Marks it as seen in the gallery. `a` from 1 to 3 adds background `a + 4` on top |
| `55` | `b` → `{u8 slot, u8 band, u32 order, u32 background + 1, u8 mark}` | Background in a slot from 1 to 10. Slot 0 removes all; background 0 removes that slot |
| `56` | `b` → `{u8 slot, u8 band, u32 order, u32 color}` | The same with a solid colour, red in the low byte |
| `8e` | `a` = count, `b` → records of 44 bytes | Sets or removes sprites; see below |
| `8f` | | Removes all sprites |
| `90` | `b` → `{u16 slot, u16 –, u32 order, u32 set}` | Applies filter set number `set` (opcode `88`) to a sprite. 0 removes it |
| `70` | `b` → `{u32 id, u8 band, u24 order, u32 type, u8 blend, u8 –, u16 weight, parameters}` | Filter over what is already drawn, id 1 to 10. Id 0 removes all; type 0 removes that one |

**Sprites (`8e`).** Each record is `{u16 flags, u16 slot 1–100, u16 image, u16 order, i16 x, i16 y, char module[32]}`.
Flag bit 0 sets the sprite (clear, it removes it), bit 1 means no fade, and bit 2 keeps the existing object with its effects. `module` is
always empty in this game. If some record allows the fade and nothing prevents it, there is a 500 ms cross-fade that the opcode waits for.

**Filters (`70`, `88`).**

| Type | Filter | Type | Filter | Type | Filter |
|---:|---|---:|---|---:|---|
| 1 | blur | 6 | monochrome (`pal.arc` palette) | 11 | mosaic |
| 2 | negative | 7 | rotate | 12 | zigzag |
| 3 | hue and saturation | 8 | solid colour | 13 | displacement |
| 4 | brightness | 9 | inverted brightness | | |
| 5 | grey | 10 | flash | | |

The game never uses 7, 10 and 11, so nobody has compared them with the original.

## Layers and modules

A layer is anything drawn: backgrounds are layers 1–10, sprites 11–110, filters 111–120 and ambient effects 121–130. These opcodes reach any
of them. Except `88`, `8c` and `8d`, their record starts with `{u8 class, u32 n}`, which gives the layer: class 0 and 1 is `n` itself, 2 a sprite,
3 a filter and 4 an ambient effect. If the layer does not exist they do nothing.

| Op | Record after `{class, n}` | What it does |
|---|---|---|
| `7a` | `{u8 band, u32 order, i16 x, y, u16 w, h, u8 blend, u16 weight, u8 visible}` | Creates the layer, or resets it keeping scale, rotation and anchor |
| `7b` | | Deletes it |
| `7c` | `{u8 visible}` | Shows or hides it |
| `7d` | `{u8 horizontal, u8 vertical}` | Anchor, 0–2: left, centre, right; top, middle, bottom |
| `7f` | `{i32 x, i32 y}` | Position |
| `80` | `{i32 x, i32 y}` | Scale, in % |
| `82` | `{u16 weight}` | Opacity, 0–256 |
| `83` | `{u8 mode}` | Blend, 0–6: normal, add, multiply, screen, signed add, copy, dissolve |
| `84` | `{u8 bank, u32 n, u8 frame}` | Image `n` (from 1) of a bank |
| `86` | `{u32 slot, u32 flags, keys}` | Movement by keyframes in a slot from 1 to 9. Slot 0 stops all of them. The flags say which fields each key has (`0x501380`) |
| `87` | `{u32 slot, u8 skippable}` | Waits for that movement |
| `8a` | `{u32 module, u8 skippable}` | Waits for that module |
| `8b` | `{u32 module, u32, char name[32]}` | Animated parts, from an `.ap` file |

| Op | Operands | What it does |
|---|---|---|
| `88` | `b` → `{u32 set, u32 filter, u32 order, u32 type, u16 blend, u16 weight, parameters}` | Adds a filter to a set, for `90`. Set 0 empties all of them, filter 0 empties that set, and type 0 removes that filter |
| `8c` | `b` → `{u32 n, u8 band, u24 order, u32 type, parameters}` | Ambient effect, `n` 1–10: type 2 noise, 4 displacement by a map, 5 tremble. `n` 0 removes all; type 0 removes that one |
| `8d` | `b` → `{u32 n, u8 skippable}` | Waits for an ambient effect |

## Transitions and screen effects

They all yield. With effects turned off in the options, while skipping or after a cut, they end at once.

| Op | Operands | What it does |
|---|---|---|
| `76` | `a` = type, `b` → `{u32 ms, u32 flags, u8 band, u24 order}` | Keeps the current screen on top and makes it go away over what comes next. Flag bit 0 hides the text window; bit 0 or 1 removes the sprites |
| `77` | `b` → `{u32 mask, i32 edge, u32 ms, u32 flags, u8 band, u24 order}` | The same, following the greys of a mask image |
| `71` | | Waits for the transition |
| `6d` | `b` → `{u32 speed, u32 x, u32 y}` | Shake that dies down. Waits |
| `6e` | `b` = colour | 100 ms flash. Waits. It ignores the effects option |
| `6f` | `b` → `{u32 ms, i32 type 0–8}` | The screen grows and comes back. Waits |
| `72`, `74` | `b` = ms | Fades to black or white, then removes the window and every layer. Waits |

Types of `76`, with the class names of the original:

| Type | Class | Type | Class | Type | Class |
|---|---|---|---|---|---|
| `00`–`03` | Wave | `1a` | Dissolve | `25`–`28` | Zoom |
| `04` | Dot4x4 | `1b` | Mosaic | `29`–`2c` | Scroll |
| `05`–`08` | SoftEdgeWipe | `1c`–`1f` | BoxRolling | `2d`–`2f` | MeltDown |
| `09` | CrossFade | `20`–`23` | RollFlip | `30` | TvPowerSwitch |
| `0a`–`19` | Slide | `24` | SmoothCrossFade | | |

CrossFade is 3,368 of the 3,670 uses.

## Sound

Numbers start at 1. Fades are in milliseconds, and become 0 while skipping or holding Ctrl, except in `5b`.

| Op | Operands | What it does |
|---|---|---|
| `57` | `a` = fade (up to 30,000), `b` = track | Plays music, looping |
| `58` | `a` = fade (up to 30,000), `b` = track | Stops it; 0 stops all music |
| `59` | `b` → `{i32 ms, u16 old, u16 new}` | Starts one track while the other fades out; `old` = 0 is every other track |
| `5a` | `b` → `{u32 fade, u8 loop, u32 number}` | Plays a sound effect. While skipping, only looping ones start |
| `5b` | `a` = fade, `b` = number | Stops it; 0 stops all |

## Waits and choices

They all yield.

| Op | Operands | What it does |
|---|---|---|
| `62` | `a` = options (1–5), `b` → strings `{u32 length, bytes XOR 0x53}` | Shows a choice and stores the answer, from 1, in local variable `0x8000` |
| `66` | `b` = `{u16 ms, u16 skippable}` | Waits for a time |
| `68` | `b` | Waits for a click. With `b` = 0 it turns skip and auto off first, and Ctrl held from before does not count |
| `69` | | Hides the text window and waits for the sound effects to end. A cut stops them |

## System

| Op | Operands | What it does |
|---|---|---|
| `91` | `b` = 0 or 1 | Clears everything and rolls the credits. Waits |
| `97` | `b` = `{u16 number, u16 skippable}` | Clears everything and plays `mvNNNN.bin`. Waits |
| `93` | `b` = 0–599 | Unlocks a scene in the Extra menu |
| `94` | | When replaying a scene, goes back to the Extra menu; otherwise nothing |
| `96` | | End of the game: back to the title |
| `99` | `a` = bit 0–31 | Turns on a flag that unlocks parts of the Extra menu |
| `9d` | `b` = CG + 1 | Marks a CG as seen, without showing it |

## Opcodes the game never uses

The engine defines 73 more, with the handlers below, that no script of this game runs. They are not implemented and their meaning
has not been studied, so running one is an error. Entries `73`, `75`, `98` do not exist.

| | | | | | |
|---|---|---|---|---|---|
| `03` `0x473fc0` | `04` `0x473e40` | `05` `0x473e80` | `06` `0x473ec0` | `07` `0x473ef0` | `09` `0x473f70` |
| `0a` `0x473fc0` | `0b` `0x474010` | `0c` `0x474070` | `0e` `0x474120` | `0f` `0x475d10` | `11` `0x473dd0` |
| `12` `0x474170` | `13` `0x4741e0` | `14` `0x474250` | `18` `0x4745e0` | `19` `0x474520` | `1b` `0x4744c0` |
| `1c` `0x474640` | `1d` `0x4746c0` | `1e` `0x4748c0` | `1f` `0x4747c0` | `20` `0x474840` | `21` `0x474740` |
| `24` `0x474ab0` | `25` `0x474b10` | `26` `0x474c90` | `27` `0x474bd0` | `28` `0x474c30` | `29` `0x474b70` |
| `2a` `0x474cf0` | `2b` `0x474d70` | `2c` `0x474f70` | `2d` `0x474e70` | `2e` `0x474ef0` | `2f` `0x474df0` |
| `31` `0x475200` | `32` `0x475210` | `33` `0x475220` | `34` `0x4787c0` | `35` `0x478800` | `3a` `0x473d20` |
| `3c` `0x4786c0` | `3d` `0x478740` | `3e` `0x478790` | `3f` `0x478bc0` | `42` `0x4772f0` | `45` `0x495db0` |
| `4b` `0x4765e0` | `51` `0x476c90` | `5c` `0x4734f0` | `5d` `0x473520` | `5e` `0x473b70` | `5f` `0x473bf0` |
| `60` `0x473c80` | `61` `0x472b10` | `63` `0x472e40` | `64` `0x4730b0` | `65` `0x472f00` | `6a` `0x473b40` |
| `6b` `0x478a50` | `6c` `0x478bf0` | `78` `0x4441a0` | `79` `0x445040` | `7e` `0x413a90` | `81` `0x413df0` |
| `85` `0x414330` | `89` `0x415f50` | `92` `0x478950` | `95` `0x478a00` | `9a` `0x478b70` | `9b` `0x473320` |
| `9c` `0x4734a0` | | | | | |
