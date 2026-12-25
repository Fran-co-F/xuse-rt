# Options and context menu

The original uses Windows dialogs. Here the dialogs are read from the user's exe at startup (`src/exe_rec.c`: menu `0x65`, dialogs `0x8a 0xa0 0x8d 0xae 0xac 0x97`
and the frame `0xaa`) and drawn with the game's font (`src/pant_opciones.c`, `src/pant_menu.c`): positions, labels, letters and help are its own. Without the exe
there is nowhere to take them from: `O` gives a message and opens nothing, and the menu uses labels of our own.

Changes apply on accepting (`0x4822d0`), are saved in `sistema.xrt` and are still there on reopening. Cancel leaves everything as it was (`0x482750`). Only the volumes are heard while
they move (`0x482f40`). `sistema.xrt` has the earlier values in block `sOPT`, unchanged, and the new ones in `sOP2`: old files open here and
new ones open in old versions.

`make probar_opciones JUEGO=...` (part of `make test` and `make asan`) touches each control with the pointer in the whole program and looks at what changes: the strength of what
leaves the mixer, the pixels, the frames it takes, the dialog that appears. It fails if a control that can be touched is not tested.

## All the controls

"Exe" is the variable it changes; `bit n` is of `0x51ed1c`. Test: function of `tools/prueba_opciones.c`. Marked with *: in the original they exist, with their code, but are hidden.

### 1. サウンド (`0x4830a0`)

| Control | Exe | Where it is used here | Test and what it looks at | Status |
|---|---|---|---|---|
| `0x407` Windows volume | Windows mixer | nothing | that it cannot be touched | disabled: it belongs to Windows |
| `0x422` device | Windows mixer | nothing | same | disabled: it belongs to Windows |
| `0x408` device volume | Windows mixer | nothing | same | disabled: it belongs to Windows |
| `0x402` `0x403` `0x404` `0x405` volume of BGM, effects, voice and system | `0x51ed24` `28` `2c` `30` | `Mezcla.volumen` | `pagina1`: strength of the output with 255, 100 and 0; live; Cancel | works |
| `0x423` `0x424` `0x425` `0x427` mute each one * | `0x51ed20` bits 0–3 | `Mezcla.mudo` | `pagina1`: silence and back | works |

### 2. 音声 (`0x483c60`)

| Control | Exe | Where it is used here | Test and what it looks at | Status |
|---|---|---|---|---|
| `0x41c` the voice goes on when the text advances | `0x51ed5d` | `esperar_clic` (`ops_texto.c`) | `pagina2`: whether it sounds after advancing | works |
| `0x419` voice on opening an Extra image | `0x51ed5b` | `PantExtra.auto_voz_cg` | `pagina2`: opens images with voice and looks at the channel | works |
| `0x461` `0x462` `0x459`–`0x460` `0x465`–`0x467` voice per character (13; numbers 0, 1, 3–13 of `0x4fae70`) | `0x51ed34` | `cfg.voces_mudas` (`0x4761a8`), history (`0x41f080`) | `pagina2`: each one turned off does not sound and another does | works |

The names come from the exe. That of someone who has not spoken yet in the game is shown as ？？？ (`0x51eb38`, `0x50bb40`), as in the original; that is tested too.

### 3. テキスト (`0x4831f0`)

| Control | Exe | Where it is used here | Test and what it looks at | Status |
|---|---|---|---|---|
| `0x408` window opacity | `0x51ed12` | `Ventana.bg_alfa`, dialogs | `pagina3`: lightness of the window over white | works |
| `0x40a` text speed | `0x51ed38` | `Ventana.vel_ms` | `pagina3`: frames it takes to write | works |
| `0x424` auto mode wait, per text | `0x51ed3c` | `s_listo`, `cfg.auto_base` | `pagina3`: frames until the next text | works |
| `0x485` auto mode wait, per letter | `0x51ed68` | `s_listo` | same | works |
| `0x461` preview (`0x481d10`) | — | `pant_opciones.c` | `pagina3`: how many squares in 50 frames | works |
| `0x413` letter smoothing | `0x51ed40` | `Ventana.calidad` | `pagina3`: different tones in the text | works |
| `0x415` letter shadow | `0x51ed41` | `Ventana.sombra` | `pagina3`: lightness of the text; what is already written changes on accepting | works |
| `0x416` `0x417` choosing cuts skip / auto | `0x51ed42` `43` | `0x472bd0`, `0x472d10` | `pagina3`: whether it goes on alone after choosing | works |
| `0x418` `0x419` a click cuts skip / auto | `0x51ed44` `45` | `0x476f50`, `cancelar_skip_auto` | `pagina3`: whether it goes on alone after the click | works |
| `0x483` skip unread text too | `0x51ed63` | `cfg.skip_no_leido` (`0x4761a8`) | `pagina3`: whether skip goes through new text | works |

On reaching new text a click cuts skip even with `0x418` off: the original does not look at the option there either (`0x475f40`).

### 4. マウス (`0x483fd0`)

| Control | Exe | Where it is used here | Test and what it looks at | Status |
|---|---|---|---|---|
| `0x44b` the wheel advances the text | `0x51ed5a` | `cfg.rueda_avanza` | `pagina4`: whether it goes to the next text | works |
| `0x443` wheel sensitivity | `0x51ed58` | `rueda_girar` (`0x405700`) | `pagina4`: marks per step, and that they are forgotten after a second still | works |
| `0x41d` the wheel closes the history | `0x51ed59` | `PantHistorial.rueda_cierra` | `pagina4`: whether it closes on reaching the bottom | works |

### 5. 確認メッセージ (`0x483e60`)

| Control | Exe | Where it is used here | Test (`pagina5`) and what it looks at | Status |
|---|---|---|---|---|
| `0x47a` overwrite a save | bit 1 | `pant_guardar.c` | whether it asks | works |
| `0x41a` load | bit 2 | `pant_guardar.c`, `pant_capitulos.c` | whether it asks or loads | works |
| `0x424` delete | bit 6 | `pant_guardar.c` | whether it asks, and whether the file is still there | works |
| `0x41f` load an autosave | bit 5 | `paso_menu` | whether it asks or loads | works |
| `0x425` new chapter with others further on | bit 13 | `cb_cap_inicio` (`0x475460`) | whether it asks; both answers | works |
| `0x480` / `0x482` overwrite / go to another, without asking | `0x51ed62` | same | what is left in the history and which screen opens | works |
| `0x426` tell what was done | bit 14 | same | whether the notice appears | works |
| `0x420` accept the options | bit 9 | `pant_opciones.c` | whether it asks | works |
| `0x421` discard the options | bit 10 | `pant_opciones.c` | whether it asks | works |
| `0x479` unread text notice | bit 0 | `cb_no_leido` (`0x4761d6`) | whether the dialog appears and closes | works |
| `0x422` back to the title | bit 7 | `paso_menu` | whether it asks; yes and no | works |
| `0x423` quit | bit 8 | `pedir_salir` (`0x405760`) | closing the window and the menu item; yes and no | works |
| `0x41b` quick save * | bit 3 | `tecla_rapida` (F5) | whether it asks and whether the file is there | works |
| `0x41e` quick load * | bit 4 | `tecla_rapida` (F9) | whether it asks or loads | works |

`0x480`, `0x482` and `0x426` are enabled only with `0x425` off (`0x483e10`). The original has no quick save: nobody reads bits 3 and 4; here they belong to F5 and F9.

### 6. その他 (`0x4836a0`)

| Control | Exe | Where it is used here | Test (`pagina6`) and what it looks at | Status |
|---|---|---|---|---|
| `0x45d`–`0x460` 15, 30, 60 frames per second or no limit | `0x51ed11` (`0x4fb4e8`: 66, 33, 16, 1 ms) | `falta_cuadro` | clock time of 10 waits; with skip, none | works |
| `0x405` `0x406` `0x407` menu at the bottom right, top left, at the pointer | `0x51ed50` | `menu_abrir` | where it is drawn | works |
| `0x414` screen effects | `0x51ed14` | `cfg.efectos`, `fundir_pant` | whether a screen opens gradually or at once | works |
| `0x446` animations * | `0x51ed18` bit 2 | `cfg.partes` (`modulos.c`) | different images in 60 frames of a scene that has them | works |
| `0x45c` picture of the save when saving | `0x51ed5f` | `PantGuardar.mostrar_prev` | whether it is seen | works |
| `0x461` keys in the menu | `0x51ed60` | `menu_abrir` | whether they are drawn | works |
| `0x484` go on without focus | `0x51ed64` | `vuelta` (`0x405760`) | whether the text keeps being written | works |
| `0x486` gamepad | `0x51ed6c` | `mando.c` (`0x4adb90`) | simulated events: whether Enter advances | works, also with a real gamepad |
| `0x41b` choose where the system voice is saved | `0x51ed5c` | `voz_sistema` (`0x45d320`) | the simulated answer of the folder dialog | works; only Windows has that button |

`0x446` is enabled with `0x414`. The gamepad is looked for at startup: if the option is turned on, it works from the next time.
`0x41b` is read only by the button that sets a voice as a Windows sound (`programa/voces.c`): on, it asks for the folder instead of asking whether to go on; off, it uses `Documents`.

## The `xuse-rt` page

The seventh page is not in the original. It holds what goes in `xuse-rt.ini` (`programa/propias.c`), and accepting only writes what changed:

| Row | Key | When it applies |
|---|---|---|
| Image filter | `filtro` | when chosen; cancelling goes back to the previous one |
| Sharp text | `texto_nitido` | when chosen; cancelling goes back. Only noticeable with the window larger than 800×600 ([sharp text](sharp-text.md)) |
| Text size | `tam_texto` | when chosen; cancelling goes back ([below](#text-size)) |
| Draw with Vulkan (only on Android) | `render` | next time the program is opened |
| Texthooker | `texthooker` | on accepting. The port is the one in the file, or 6677 |
| Pictures in the texthooker's history | `capturas_historial` | on accepting |
| Continue button in the title | `continuar` | on accepting |
| Use mods | `usar_mods` | next time the program is opened |

Each row with arrows goes to the previous value on its left half and to the next one on its right half; with the keyboard, left and right.

### Text size

100, 115, 130 or 150 %, for the dialogue, with its ruby and links, and for the options of a choice. The file takes any number from 100 to 150. At 100 everything is the original's,
pixel for pixel, and the comparisons against the original are always made there. The game hides the dialogue window while the options are open, so the row shows its own value at that size;
the open page is made again at once, and is already changed when the dialog closes.

- **The window grows.** The one at the bottom of the screen has room for three lines of 24 pixels and no more. With larger letters it is 26, 79 or 108 pixels taller, upwards, and always the
  same for each size: neither the window nor the letters jump from one page to the next. The other windows already take most of the screen and stay as they are.
- **A page that does not fit** at the chosen size gets the largest one that does, never smaller than the original's: first the lines get closer together, then the letters shrink one pixel at a time.
  Fitting means that no letter is cut, leaves the window or touches the waiting icon.
- **The size does not change in the middle of a page.** When a page starts, the script is read ahead up to its end (`motor_pagina` in `src/ops_texto.c`), without running it. If there is a
  condition, a call or a change of window before the end, only what comes before it is known, and text added later could make the page shrink: in the game's script it does not happen.
- Lines are broken again: between words, and without leaving a closing mark at the start of a line, as in UTF-8 mods. Mods get the same treatment, and a page that does not fit even at
  100 % is still shrunk down to 60 %.
- It is not part of the save (`Ventana`, not `Estado`): a save made with one size opens with any other, and the page is made again at the current one.
- Not enlarged: the name, whose plate is already full with letters of 24; the history, with lines of 20 pixels that hold exactly 72 bytes; saving, menus and options.

`prueba_tamano` (in `make test` and `make asan`) goes through every page of the script at the four sizes and checks all this. Pages that get exactly the chosen size:

| Size | Window at the bottom (44,922 pages) | Tall windows (501 pages) |
|---|---|---|
| 115 % | 44,803 (99.7 %) | 321; 64 smaller, 116 as the original |
| 130 % | 44,684 (99.5 %) | 262; 129 smaller, 110 as the original |
| 150 % | 44,505 (99.1 %) | 200; 216 smaller, 85 as the original |

## The dialog

- Tree on the left, with the focus on opening; Tab and Shift+Tab go around; arrows, Page Up, Page Down, Home and End; Space ticks; the underlined letter goes to the control; Enter accepts and Esc cancels.
- Help (`0x40d970`): 200 ms after leaving the pointer still and for up to 30 s. The texts of `0x405` and `0x406` are swapped in the exe and stay that way.
- デフォルト (`0x45e`) is hidden and has no code in the original; here it goes back to the values of `0x46d000` without closing.

## Context menu (`0x408130`)

- It opens with right click or Space in the game and in the title; in Extra, only with Space (`0x45b5d0`). **O** opens the options in all three.
- In the title there are cancel, the four channels, options, screen and quit. When replaying a scene, save, load and autosave go away, and the title item becomes the one that goes back to the list. Autosaves that do not exist are not shown.
- Hiding the window is grey if there is no window; the channels, if there is no sound.

## Measured against the original

`tools/comparar/guiones/opc_aviso.txt` compares the unread text dialog: same frame, same fade and same sound, with 1 pixel of difference in the dialog. The Windows
dialogs and the menu stop the original and cannot be photographed: the input scripts of `tools/comparar/guiones/solo_xuse_rt/` go through all of them only in `xuse-rt`.
