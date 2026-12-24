# Comparing with the original

The original runs without a window, what the script task does is recorded, and our interpreter repeats the trace with the same input.

    tools/comparar/tanda.sh FOLDER SECONDS CLICK SCENE[:INSTRUCTION]...     # records, in parallel if there are several prefixes
    make comparar JUEGO=... TRAZAS=FOLDER                                   # compares (the original is not needed)
    ./comparar_traza CDFILES trace.trz -v 40                                # with the detail of the first 40 differences

- `gancho.c` (the hook) is injected into `Farthest2015.exe` in memory: it records each call (action, returned value, PC, stack, flags, layers and
  variables), fixes `dt` at 16 ms and supplies the input. It does not change the game's file. It stores no text or names.
- CLICK = one click every N frames. With 2 nearly everything is cut; with 45 transitions end by themselves. It is worth trying both.
- `comparar_traza` equals the state after each op, so an error does not drag the following ones. Ops that are `NULL` copy the state of the original
  ("copied"); once implemented they are compared without further changes.
- Prefix: a copy of the one with the game installed in `XUSE_OG_DIR/pfx`, with `Documents` as a real folder of its own (`og.py` deletes the
  saves **there**) and without drives that point to your home. `XUSE_OG_DIR1`, `2`... are copies to record in parallel. With
  `XUSE_OG_COPIAS="2 3"`, `par.py`, `tanda.sh` and `barrido.py` use only those.
- Not compared with the traces: sound (see `par.py`), text writing speed, parameters of the filters and auto mode. Nor what is left written when a page is rebuilt
  (on returning from a link, or on loading): `tools/prueba_paginas.c` tests that.

## The whole script

    python3 tools/comparar/barrido.py FOLDER --trazas $TRAZAS --minutos 30      # records what is missing; it can be stopped and run again
    python3 tools/comparar/barrido.py FOLDER --trazas $TRAZAS --condicionales   # the conditional jumps, for the side that is missing
    make comparar JUEGO=... TRAZAS=FOLDER

- `barrido.py` reads the traces already made (`comparar_traza -c OUTPUT` writes the compared instructions), enters with `recorrer.py` at the longest uncovered stretch and shares the work among the copies
  of `XUSE_OG_COPIAS`. `--minimo N` leaves out the shorter stretches; `--desde-cero` ignores what is already done in `FOLDER` (to repeat with another `--clic`, or with `--ctrl` or `--skip`).
- Entering cold in the middle of a scene leaves the original without its caller, without a chapter or with another text window. The planner builds what is missing: the call stack, `--capitulo 0` if
  the next thing is to close one, and the subroutine of scene 2 that sets the window's style. If the original gives an error anyway, the trace is valid up to there.
- `recorrer.py` starts at the title, like a player, and follows the links of each page, looking for them with the mouse. Traces are compressed (about 40 KB each).
- Pictures spread over all the scenes: `barrido.py FOLDER --desde-cero --clic 45 --fotos 97 --max-fotos 16 --entradas 4:0 5:0 ...` and `comparar_traza CDFILES -v 99 -f HD FOLDER/*.trz`
  (it says in which rectangle they differ). These remain different: letter 0x7c of the chapter bar (Wine), the colour of a link with the mouse over it (the trace does not store where it was) and some letter
  half written.
- The final line `cobertura` (coverage) counts different instructions compared, texts, scenes, instruction types and conditional jumps seen both ways.

## Drawing

    FOTOS="--fotos 5 --max-fotos 50" tools/comparar/tanda.sh FOLDER 9 30 SCENE:INSTRUCTION...   # also stores .fot
    make fotos JUEGO=... FOTOS=FOLDER                           # only the drawing, with the picture's layers
    ./comparar_traza CDFILES -f HD FOLDER/*.trz                 # end to end: with the layers of our interpreter

Each picture has the composed frame, the list of what was drawn (layers with their fields, module and parameters) and, during a CrossFade, the old
image. `comparar_fotos` composes it with `src/dibujo.c` and counts different pixels; what we do not know how to draw is covered and does not count, and at the end it says how much
was left in view. **The pictures contain images of the game: they do not go in the repo.** A filter only appears in the final list if it was seen in some picture.

## Screens: the same input script in both

    XUSE_OG_DIR=... python3 tools/comparar/guion.py INPUT.txt FOLDER             # the original
    ./xuse-rt --fuente msgothic.ttc --datos FOLDER2/ --entrada INPUT.txt GAME       # ours (it says where the links are)

The first line is `titulo` or `escena N`; the others, `FRAMES INPUT(hex) X Y WHEEL [PICTURE]`. The original activates buttons on release: press for 4 frames and
release for 4 in the same place. The pictures are `.xrgb` of 800x600 and have images of the game: they do not go in the repo. On saving, the save's comment is accepted empty.
`XUSE_OG_LOG` and `XUSE_WINEDEBUG` leave Wine's log; a "no volvió" (did not come back) is nearly always a Windows dialog waiting.

    python3 tools/comparar/par.py FOLDER tools/comparar/guiones/*.txt           # both at once and the comparison, only in numbers

`par.py` runs each input script in the original and in ours and compares the pictures pixel by pixel and the sound requests frame by frame (`-n` reuses what was
recorded from the original). The first line can also be `logo` (from the program's first frame) or `entrada` (entrance); `desbloquear` unlocks
all the extras, `var N V` sets a script variable, `al_titulo` goes back to the title from the game (600 frames, without noting sounds), input `40000001` is a double click and `tapar X0 Y0 X1 Y1` leaves a rectangle uncompared.

`escena N INSTRUCTION` in the first line starts the scene at that instruction. `escena N modo M` forces text mode M (only in xuse-rt, to test the texthooker). In the credits the hook
replaces `timeGetTime` with the frames' clock, so position and cuts are compared frame by frame.

What is covered or stays different, and why:

- the entrance's visitor counter and the glow of the Extra buttons: they are random and the original spends the same random numbers on other things;
- `x_voz`, `y_voz`: the lines come in from random positions;
- the original's voice and music run with the real clock and not with the frames': the stop button of the voice screen turns off
  later, and our record has some extra `canal 2 100` of a voice that in the original had already ended;
- `limpiar_todo` and setting a save note `canal N 0` in ours; the original clears those sounds outside of what the hook watches;
- a scene starts one frame later in ours (the first music, in frame 3 and not in 2);
- `cap_*`: the chapter bar and a letter of the list when scene 4 starts, because of a Wine `_mbsstr` that finds a 0x7c in the middle of a letter;
- `cap_salto`, `cap_futuro`: 1 or 2 pixels of a letter of the dialog (a difference of 11 or less); `hist_auto`: the phase of the wait icon in 3 pictures;
- `q6`..`q8` of `x_*`: while the mode's sign slides (200 ms) the original repaints it over itself without clearing and it looks stronger;
- `t1`..`t4` of `tit1`: the video runs in the original with the real clock and the last frame is not the same;
- `g_*` (save and load): the time; the chapter name, which Wine cuts (see [engine.md](../../docs/engine.md)); two or three pixels of a stroke in the questions. The comment dialog
  belongs to Windows and is neither seen nor compared: `og.py` accepts it empty and copies the title as it does on opening (`0x4694dc`);
- sounds of `g_*` that only ours notes on loading: `canal 0 1000` (in this prefix the original's BGM never shows as sounding for `0x47abb0`) and the `tocar` that resumes the
  save's loops (the original resumes them through `0x47f220`, which the hook does not watch). When starting with `escena 4`, the first `tocar` comes one frame earlier in the original (2 and 3): not found out;
- the original stops the voice of that screen outside of the functions the hook watches;
- `opc_aviso` and `b_auto2`: the letter of the sign of scene 4 (top) in all the pictures: 108 pixels, or about 190 if the background is blurred; and the pictures with a half-written line, because of the frame of difference when the scene starts.
  It waits for the voice to end before turning auto on: the original's voice runs with the real clock.

Not matched yet (PENDING):

- last picture of `g_cargar`: when starting from the beginning from inside the game, the wait icon goes on in the original with the turn it had, and ours starts again;
- `g_enlace_soltar`: after following a link with Enter, the title bar and the start of the text are shifted by one frame (2 pictures);
- after changing scene from a dialog, the first line of text starts to be written one frame earlier than in the original (it also happens without the dialog).

`tools/cobertura.py` measures something else: which part of the script runs without errors in the whole program, without comparing with the original.

`guiones/aparte/voz_sistema.txt` presses the button that sets a voice as a Windows sound. The original writes a WAV in Documents and a registry
key, so it is run by hand and with a **copy of its own** of the isolated prefix (`XUSE_OG_DIR=copy python3 tools/comparar/guion.py ...`), never with
those shared by `par.py`; `AppEvents\Schemes\Apps\.Default\SystemStart\.current` has to exist in `user.reg`, which Wine does not create.
