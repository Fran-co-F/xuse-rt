# Editing the script

`tools/guion.py` turns every scene of the game into a text file that reads like a script, and builds a mod from it. Lines, pictures, music, choices,
jumps, chapters and variables can be added, removed, moved or changed, and new scenes can be written. It only needs Python 3.

> The text files contain **the whole script**. Opening them spoils the game.

- [Live editing](#live-editing): change a line and see it in the game at once
- [Start here](#start-here)
- [A page of dialogue](#a-page-of-dialogue)
- [Step by step](#step-by-step): [texts](#add-texts), [a choice](#add-a-choice), [a new scene](#add-a-scene), [removing](#remove-something), [moving a label](#move-or-rename-a-label)
- Reference: [files](#files), [text](#text), [flow](#flow), [variables](#variables), [pictures](#pictures), [screen effects](#screen-effects), [sound](#sound), [waits](#waits), [text window](#text-window), [layers](#layers), [everything else](#everything-else)
- [The low-level form](#the-low-level-form)
- [Testing](#testing), [saves and read text](#saves-and-read-text), [the original engine](#the-original-engine), [problems](#problems), [sharing](#sharing)

**This or `traducir.py`?** To translate, use `traducir.py` ([mods.md](mods.md#translating-the-script)): it never moves an instruction, so saves are safe. To change
what happens, use this one. Of two mods with the same scene only the last one counts, and both tools write `0.cd`, so do not keep both active: start from the
translation instead (`desarmar GAME FOLDER TRANSLATION_MOD`), build your mod, and turn the translation mod off.

## Live editing

```sh
python3 tools/guion.py vivo script/ /path/to/game /path/to/game/mods/20-mine/
```

This opens the game in its window, and the editor in your browser. Change a line on the page: a moment after you stop typing, the game goes back to that same
place with the change applied. `script/` is where the text files go, and is filled the first time; the last folder is the mod being built. Both can be used
later with `armar`. Ctrl+C in the terminal ends everything. Python 3 is all it needs, and nothing is downloaded.

It starts in a **practice scene** with an invented text, not in the story. Try things there: change the texts, a number, the choice. The scenes of the game are in
the list on the left, by number only, and open after a warning, because they show the script. The practice scene is part of the mod, as a new scene that nothing
leads to: empty it and write your own there.

| On the page | |
|---|---|
| typing | saves the file, builds that scene and shows the edited line. *After an edit, show: where the game was* keeps the game where it is |
| Play from this line: Ctrl+Enter, or a click on a line number | takes the game to that line and plays it, also if it was already there: the transition moves again and the sound is heard again |
| Preview and add… | a gallery to look at and listen to everything there is, and put it in the scene: see [below](#pictures-sounds-and-effects) |
| Try on line N | appears when the cursor is on a line with a picture, a sound, an effect or a duration: see [below](#pictures-sounds-and-effects) |
| Next, Alt+N | what a click in the game does. In a choice there is also a button for each option |
| Restart scene, Alt+R | from the beginning, with the variables as they were on entering |
| the marked line | where the game is. Play in the window and the mark follows |
| Variables | the ones this scene uses. Type a value and the game has it at once. Adding a name that does not exist creates it, in `names.txt` |
| New scene | creates the next number and opens it. The game gets there with `goto scene N` |
| Ctrl+Z | undoes, also in the game |

If a line is wrong, the error shows next to it, at the top of the page and in the game's window, and the game stays in the last version that worked.

**With your own editor:** the files in `script/` are also watched, so saving from VS Code or vim does the same. With `--sin-pagina` there is no page: errors are
written in the terminal, and closing the game's window ends. If a file changes on disk while it has unsaved changes on the page, the page asks which one to keep.

### Pictures, sounds and effects

Every line is run by the game itself, so all of them can be seen and heard, not only texts:

| Editing or playing | The game shows |
|---|---|
| `transition`, `bg … transition=` | the whole transition, from the picture that was there before |
| `bg`, `bgslot`, `bgcolor`, `sprite`, `filter`, `layer …` | the new picture with the rest of the scene in place. If a transition brings it in, also that transition |
| `shake`, `flash`, `punch`, `fadeout`, `wait` | the effect, with its real duration |
| `music`, `sound` | the sound. The music from before that line is also there |
| a text with `voice=` | the voice, when its number changes or when you play the line. Changing the words does not repeat it |

**Preview and add…** opens a gallery: backgrounds and characters as thumbnails, every type of transition moving, and music, sounds and voices to listen to (the game
plays them, and the scene's music comes back afterwards). Choose one to see it larger.
The game's own pictures are **blurred**, so that they do not spoil the story: *Show this one* uncovers the one you chose, and *Blur the game's pictures* turns it off for all, and is remembered.
The ones you added are never blurred. *Add after line N* writes the lines it needs below the cursor, and *Use it on line N*
changes the line you are on. On a `bg` line, a transition is put around that background. A double click does the same as the button.

With the cursor on one of these lines, **Try on line N** has a control for each value, and the game shows each change at once:

- a picture, track, sound or voice: the arrows go to the previous or next number that exists, or type one. It counts the files of the mods too.
- the type of a transition, the kind of a filter, or how the text appears: a list with the names.
- durations, positions and strengths: a slider. The line is written when you let go. The colour of `flash`, `bgcolor` and `filter` has its own picker.

What you try stays written in the script. **Esc**, while still in that panel, puts back what the line said when you started, and Ctrl+Z undoes it in one step.

The pictures and sounds have only numbers, not names. The first time you are about to go through the game's own, a notice asks, because they show things from later in
the story. With *Only mine*, the arrows and the gallery stay on the files of your mods.

**Your own pictures and sounds** can be added with the game open: put `bg/9000.png` or `bm/900.ogg` in the mod's folder ([formats](mods.md#what-can-be-replaced)) and it can be used within
a second. Saving a picture again changes it in the window too. A sound that changed is heard the next time it starts.

What cannot be previewed: a short sound from before the line (only what is still sounding is resumed), how a picture was moving from an earlier line, the menus, and saves. Effects always
show here, even if they are off in your options.

### How it gets to a line

What a line looks like depends on what came before it, so the game goes back to where it entered the scene and plays it again, silent and very fast, giving the
same answers in the choices and links, and with the variables you set by hand. If the line is on another branch, it picks the answers that lead there. The page
says so when that was not enough:

| Notice | Meaning |
|---|---|
| Only other scenes lead to this line… | it is after a label that only other scenes jump to. The game started at that label, without the picture and music of the scene before |
| …an "if" was taken the other way | with these variables the game would not come here. Set the variable by hand to see it as it would be |
| Nothing in this scene leads to this line… | the game jumped straight to it, so the picture and music may be wrong. Also when it takes too long, as with an endless loop before the line |
| The script stopped by an error… | the game stopped there. Fix it, or go to another line |

### Options, files and safety

`--sin-navegador` prints the address without opening it, `--puerto N` uses a fixed port, `--programa FILE` says which xuse-rt to use (on Windows, where you unpacked `xuse-rt.exe`), and `--datos FOLDER` where to
keep its data. By default the data goes to `script/.live/`, with a copy of your `xuse-rt.ini`. **Your saves are not touched**, and nothing done here is saved as
read or unlocked. The game's messages are in `script/.live/log.txt`. `make probar_vivo JUEGO=/path/to/game` runs the tests of all this without a window.

The page only answers this computer, at an address with a random code that changes every time, and it can only read and write the `.scene` files and `names.txt` of that
folder. Do not share the address while it is open.

## Start here

```sh
python3 tools/guion.py desarmar /path/to/game script/                                    # once: extract
# edit script/*.scene
python3 tools/guion.py armar script/ /path/to/game /path/to/game/mods/20-mine/           # build
./xuse-rt /path/to/game
```

`desarmar` does not write over a folder that already has a script. `armar` only writes the scenes that changed, and can be repeated over the same folders: what
goes back to being like the game's is restored. If something is wrong it says the file and the line (`0012.scene:40: …`) and writes nothing. Its messages are in
Spanish; [Problems](#problems) translates the common ones.

Give the mod a folder of its own: do not build over one made by `traducir.py`.

## A page of dialogue

Invented, like every example here:

```
rm500:
transition fade 500
bg 39
wait transition
music 5
sprite 1 120 at=250,300
Ana: "Hello.\nI was waiting for you." voice=300012
"She closes the book."
"It is getting {ruby lay-t}late{/ruby}."
sprite 1 hide
```

| Line | What it does |
|---|---|
| `rm500:` | a label: other lines can jump here |
| `transition fade 500` | keeps the current screen, and fades it out over whatever comes next, in 500 ms |
| `bg 39` | sets background 39, `bg/39` in a [mod](mods.md) |
| `wait transition` | waits for the fade to end |
| `music 5` | plays track 5, `bm/5` in a mod, until something else stops it |
| `sprite 1 120 at=250,300` | puts picture 120 (`bu/120` in a mod) in slot 1. The point is its centre |
| `Ana: "…"` | a text with a speaker. `\n` starts a line. `voice=` is the clip, `bv/300012` in a mod. It waits for a click by itself |
| `"…"` | a text without a speaker |
| `{ruby …}…{/ruby}` | small letters over a word |
| `sprite 1 hide` | removes the picture in slot 1 |

**What a text needs around it: nothing.** It opens the window if it was closed, and waits. Change the picture first, then write the text.
Three lines together, `transition fade 500`, `bg 39` and `wait transition`, can also be written as `bg 39 transition=500`.

Many scenes also `call` labels of scene 2: they are the game's own subroutines to close the window, clear the sprites and set the window's look. Copy the
`call` that a nearby place of the script uses.

## Step by step

All of these start after `desarmar`. Afterwards, `armar` and [test](#testing).

### Add texts

Write them where they go:

```
Ana: "This was already here."
Bruno: "This is new."
"And so is this."
Ana: "This was already here too."
```

### Add a choice

```
choice:
    "Go home":
        "The street is empty."
        visits += 1
    "Stay":
        Ana: "Good."
"Both ways continue here."
```

What is inside goes further right than its option. After the last line of a branch the script continues below the choice, unless the branch
ends in `goto`. If all an option does is jump, write it on one line: `"Go home" -> home`. From 1 to 5 options, of one line each.

The answer, from 1, stays in the variable `rv` until the next choice. To remember it, use a variable of your own:

1. Add a line to `names.txt`: `var visits = local 60`. The first lines of that file say which numbers are free.
2. Change it with `visits = 0` or `visits += 1`.
3. Ask with `if`:

```
if visits == 1:
    "First time here."
elif visits < 5:
    "Here again."
else:
    "You know the way."
```

### Add a scene

The scene is a file. Scenes are numbered without gaps, and the game has 0 to 171, so the first new one is `script/0172.scene`:

```
scene 172
textbox hide
bg 20 transition=500
music 5
Ana: "A new place."
choice:
    "Look around" -> look
    "Leave" -> leave

look:
"Nothing here."

leave:
music stop fade=1000
goto 12.after_visit
```

To get there, write a jump in an existing scene, and the label to come back to. In `0012.scene`:

```
"This was already here."
goto scene 172

after_visit:
"This was already here too."
```

`goto scene 172` goes to the start of a scene, and `goto 12.after_visit` to a label of another one. A scene has to end by going somewhere: `goto`, `return`
(if it was reached with `call`), `back` (if it was reached through a link) or `end game`. Without that it starts over; `armar` warns about it.

To see it without playing up to that point: `./xuse-rt --escena 172 /path/to/game`.

### Remove something

Delete its lines. If a label goes away and something still jumps to it, `armar` says where.

A `chapter` and its `end chapter` go together, and so do the `wait transition` of a `transition`, and the `sound stop` of a `sound … loop`.

### Move or rename a label

Move its line, `name:`, to another place of the same scene. Every jump follows it, including those of other scenes.

To rename it, change the line and every jump to it. `armar` lists the ones that are left.

## Reference

### Files

| File | |
|---|---|
| `0012.scene` | scene 12. The first line is `scene 12` |
| `names.txt` | names of the variables: `var NAME = local N` or `var NAME = global N` |

A scene without a file stays as it is in the game, and `names.txt` can be missing. So a folder can hold only the scenes you changed.

One command per line. `#` starts a comment, at the beginning of a line or after a space. Blank lines do not matter. Spaces at the start only matter under `choice:`,
`if`, `sprites:` and `layer animate`. In the tables, `[…]` is optional; an argument left out has the value shown.

Names of labels, speakers and variables are written without quotes if they are one word of letters, digits and `_`. Otherwise, or if the word is a command, quote
them: `"Old man": "Hello."`. Numbers can be decimal or `0x` hexadecimal. Times are in milliseconds. Colours are `#rrggbb`.

### Text

```
"Text"
Name: "Text" voice=300012
```

| In the text | |
|---|---|
| `\n` | new line. Long lines wrap by themselves |
| `\"` `\\` `\{` `\}` | those characters |
| `\u3000` | a character by its code |
| `\xHH` | a byte of the original that is not a letter |
| `{ruby READING}word{/ruby}` | small letters above a word |
| `{link LABEL if=VARIABLE}word{/link}` | a link, active if the variable is not 0. The place it goes to comes back with `back` |
| `{font size=S color=C shadow=C}word{/font}` | size and colours. Without `{/font}`, up to the end of the text |
| `{indent}` | when this line wraps, what follows starts at this column |

Ruby, links and fonts open and close on the same line. A font's size is a percentage (`120%`) or a step of the size option (`step5`); `+` or `-` makes it relative
(`step+2`). Colours can also be `default`.

**Pages.** Normally each text is a page. After `textmode 1` texts pile up on the same page and do not wait: `"…" pause`
waits for a click and goes on below, and `"…" page` waits and then clears the page. `pause` and `page` can also go on a line of their own. In mode 0 they do nothing.

`●●●` and `■■■` are replaced by the family name and first name the player chose.

**Letters.** Any Unicode character works. Letters outside the game's Japanese encoding, and text without any Japanese, use the extension described in
[mods.md](mods.md#letters-and-fonts), which breaks lines between words. Include a font too.

**Limits.** 4000 bytes per line, 1000 per option, 90 per ruby, 34 per caption.

When a mark cannot be written inside the text, because it covers a piece that is not there, it is a line of its own before the text, with row, column and length in
letters from 1: `textruby row=1 col=3 length=2 "reading"`, `textlink row= col= length= if=VARIABLE LABEL`, `textfont`, `textindent`.

### Flow

| Command | |
|---|---|
| `name:` | a label. Its name is used only once per scene |
| `goto LABEL` | jumps |
| `call LABEL` … `return` | goes there and, at `return`, continues after the `call`. Up to 20 levels |
| `back` | returns from a link to the page that had it |
| `forget back` | `back` can no longer go further back than here |
| `if VARIABLE == N goto LABEL` | also `!=` `<` `<=` `>` `>=` |
| `if …:` `elif …:` `else:` | with what they do below, further right |
| `choice:` | with options below: `"text" -> LABEL`, or `"text":` and what it does. With only `"text"`, the answer stays in `rv` |
| `switch VARIABLE -> A, B, C` | goes to A if it is 1, to B if it is 2, and to the last one in any other case |
| `end game` | back to the title |

`LABEL` is `name`, a label of this scene; `12.name`, one of scene 12; or `scene 12`, its start. A label can have a title after `?` in its name, and then
it can be written by its title, in quotes: `goto 12."The title"`.

`subpage "Title":` is a label for a page reached through links; the title is shown on its bar.

`name: unmarked` is a label that does not count as visited when passing through it. `visit LABEL` counts another one.

**Chapters.** `chapter GROUP "Title"` opens one, and `end chapter` closes it. The title is shown when it starts and in the chapter list. The group is
part of the label's name and is not shown; copy it from the chapter before. Chapters do not go one inside another. `clear chapters` empties the list.

### Variables

| Command | |
|---|---|
| `visits = 3`, `visits += 1`, `visits += -1` | |
| `visits = other` | copies |
| `visits &= other` | 1 if both are 1 (bit by bit) |

`local` variables, 0 to 149, are kept in each save. `global` ones, 0 to 19, are shared by all of them. All start at 0. A variable does not need a name:
`local60` and `global5` also work.

### Pictures

| Command | |
|---|---|
| `bg N [transition=MS]` | background, alone. `bg none` removes it |
| `bg N overlay=1` | with one of the game's overlays, 1 to 3, on top |
| `bgslot SLOT N [band=2 order=1000 seen]` | a background in a slot from 1 to 10, together with others. `N` can be `none`. `seen` marks it in the gallery |
| `bgcolor SLOT COLOUR [band=0 order=0]` | the same with a colour |
| `sprite SLOT N [at=400,300 order=50 nofade keep]` | a character or object, slots 1 to 100. Greater `order` goes in front. Changes fade in 500 ms, unless `nofade`. `keep` keeps the effects applied to that slot |
| `sprite SLOT hide [nofade]` | removes it |
| `sprites:` | several at once, so that they fade together: below, one per line, `SLOT N …` |
| `sprites clear` | removes all |
| `filter ID KIND … [band=0 order=1000 weight=256 blend=0]` | a filter over what is drawn, ids 1 to 10. `filter ID off` removes it, and `filter 0 off` all of them |
| `filterset SET ID KIND …`, `sprite filter SLOT SET` | builds a set of filters, and applies it to a sprite. `sprite filter SLOT 0` removes it. `filterset SET 0 off` empties the set |

Kinds of filter: `blur X Y`, `negative`, `hue H [saturation=S]`, `brightness N`, `grey`, `palette N`, `color COLOUR`, `inverted_brightness`,
`waves` (seven numbers) and `displace MAP [angle= strength= phase=]`.

The screen is 800 × 600. Pictures go in bands from back to front, and by `order` inside each band.

### Screen effects

| Command | |
|---|---|
| `transition TYPE MS` | the current screen gives way to what the next lines draw. Follow them with `wait transition` |
| `transition mask IMAGE MS [edge=-30]` | the same, following the greys of an image |
| `fadeout MS`, `fadeout white MS` | to black or white, and removes the window and every picture |
| `shake SPEED [x=0 y=0]` | |
| `flash COLOUR` | |
| `punch MS [type=0]` | the screen jumps forward and comes back. Types 0 to 8 |

Types: `fade` (the usual one), `smoothfade`, `dissolve`, `mosaic`, `dots`, `tv`, `wave1`–`wave4`, `wipe1`–`wipe4`, `slide1`–`slide16`, `roll1`–`roll4`,
`flip1`–`flip4`, `zoom1`–`zoom4`, `scroll1`–`scroll4`, `melt1`–`melt3`.

Both transitions take `flags=`: 1 also hides the text window and removes the sprites, 2 only removes the sprites.

### Sound

| Command | |
|---|---|
| `music N [fade=0]` | plays a track in a loop. It does not stop the one that was playing |
| `music change MS N [from=0]` | crosses over from track `from`, or from every other one |
| `music stop [N] [fade=0]` | one, or all |
| `sound N [fade=0 loop]` | |
| `sound stop [N] [fade=0]` | |

A clip number is the speaker's number × 100,000 + the clip.

### Waits

| Command | |
|---|---|
| `wait MS [skip]` | with `skip`, a click cuts it short |
| `wait click` | without text. `wait click strict` also turns skip and auto off |
| `wait transition` | |
| `wait sounds` | hides the text window and waits for the sound effects to end. Do not use it with a `loop` sounding |
| `wait animation LAYER`, `wait parts LAYER`, `wait ambient N` | `noskip`: a click does not cut it short |
| `wait frame`, `nop` | one frame |

### Text window

| Command | |
|---|---|
| `textbox hide` | closes it until the next text. `textbox hide now` goes on in the same frame |
| `textbox skin N` | its look, 0 to 8. Only 0 and 6 have a box for the speaker's name |
| `textbox at X,Y` | |
| `textmode 0`, `textmode 1` | see [Text](#text) |
| `reveal letters`, `instant`, `lines` | how the text appears |
| `textfont default [size= color= shadow=]` | for the texts that follow |
| `caption "text"` | sets the title bar's text |

### Layers

A layer is anything drawn. `LAYER` is `sprite:3`, `filter:1`, `ambient:2` or a plain number; backgrounds are 1 to 10, and your own can use 1000. If it does not
exist, these do nothing.

| Command | |
|---|---|
| `layer create LAYER [band=3 order=10 at=0,0 size=800,600 blend=0 weight=256 hidden]` | |
| `layer delete LAYER`, `layer show LAYER`, `layer hide LAYER` | |
| `layer move LAYER X,Y`, `layer scale LAYER X,Y` (in %), `layer weight LAYER N` (opacity, 0 to 256) | |
| `layer anchor LAYER H V` | 0, 1, 2: left, centre, right; top, middle, bottom |
| `layer blend LAYER N` | 0 normal, 1 add, 2 multiply, 3 screen, 4 signed add, 5 copy, 6 dissolve |
| `layer image LAYER N [bank=2]` | bank 1 backgrounds, 2 sprites |
| `layer parts LAYER "name"` | animated parts, from an `.ap` file |
| `layer animate LAYER [slot=1]:` | below, one line per key: `TIME at=X,Y,0 scale=X,Y,0 weight=N,0 angle=N,0 shift=X,Y,0 frame=N`. All with the same fields. The last number is how it gets there |
| `layer stop LAYER [slot=1]` | |
| `ambient N noise LEVEL MS`, `ambient N displace MS MAP …`, `ambient N tremble MS …`, `ambient N off` | effects that keep going. Look at the script for examples |

### Everything else

| Command | |
|---|---|
| `credits TYPE`, `video N [skip]` | |
| `unlock scene N`, `end replay` | in this order, at the end of the scenes that can be replayed from Extra: when replaying, it returns to the menu |
| `unlock cg N`, `unlock extra N` | |

## The low-level form

`desarmar` with `--crudo` writes one instruction per line instead, with its opcode and every field:

```
scene 900 raw
0x10 label to=scene:900
0x76 transition a=9 ms=500 flags=0 band=0 order=10000
0x54 bg a=0 b=40
0x71 wait-transition

home:
0x10 label to=home
0x41 text-voiced name="Ana" voice=300012 "First line." "Second line." read=0
0x16 if-equal var=visits value=1 to=home
0x47 back
```

`armar` accepts both forms, also mixed: it goes by each line. So the usual thing is to use the high-level form, and one of these lines where that is not enough.
In a file that starts with `scene N raw`, a label is only a place, without its instruction `10`.

| Use | For |
|---|---|
| the high-level form | writing and changing the story. It is shorter, hides what the tool can work out, and warns more |
| the low-level form | studying the engine next to [opcodes.md](opcodes.md), seeing exactly what runs, opcodes the game never uses |

- After the opcode there is a name, which is only there to read; it can be left out.
- `a=` and `b=` are the operands, and the other names are the fields of the record, in the order of [opcodes.md](opcodes.md). **They are the stored numbers**: `0x54 bg b=40`
  is background 39, because the script stores the number plus 1. All the fields must be there. `pad1=` and the like are fields that the game does not use, and `kind=` is
  the type of filter or effect.
- `data=` gives a record as hexadecimal bytes. `desarmar` only uses it for the 10 instructions `86` with keyframes.
- `to=` is a destination: a label, `12.name` or `scene:12`. Offsets, table indices and label numbers are never written.
- `read=` is the number for text already read. Leave it out in new texts.
- An opcode without a reference table takes `a=`, `b=`, `data=` and one `to=`, which goes in `a`. xuse-rt has no code for the opcodes the game does not use, and stops there.

For one scene only, extract with `--crudo` to another folder and copy its file.

## Testing

```sh
./xuse-rt --escena 172 /path/to/game                       # a scene from its start
python3 tools/guion.py donde script/ /path/to/game 12.look # prints 12:345, for --escena 12:345
./xuse-rt --mods other_folder/ /path/to/game               # mods from another folder
```

Starting in the middle there is no picture, music or open chapter from before. Reaching the `end chapter` of a chapter that was not opened stops the game with
a message; start before its `chapter`. The same happens with `return` without `call`, and `back` without a link.

`python3 tools/guion.py probar /path/to/game` checks the tool: extracting and building without changes gives every file back identical, in both forms.

## Saves and read text

A save stores the scene and the instruction number.

- **Changing** a text, a picture or a number does not affect saves.
- **Adding, removing or moving** lines in a scene shifts what comes after. Saves made further on in that scene open in the wrong place, off by as many
  instructions. `armar` says from which line on. Other scenes are not affected, nor is anything before that line. That includes the pages of the chapter list, which
  are saves too.
- The same happens the other way round: a save made with your mod and opened without it. In a new scene, it does not open.
- When testing a new version of the mod, start the scene again instead of loading.

Read text is stored by a number of each text, not by its place, so what you did not touch stays read, even if it moved. New texts take numbers that were not
in use. Those numbers, and the ones of new labels, can change between versions of the mod: to a player who had an older version, a new text may count as read.

The Extra menu finds its scenes by the label. Keep those: `armar` warns if one goes away.

## The original engine

What `armar` writes is valid for `Farthest2015.exe` too: it has the checks and tables it expects. A choice, a jump to a new scene and scenes with every
instruction shifted have been run in it, with the same result as in xuse-rt. Replace its files, keeping a copy, since it knows nothing of mods.

- It does not understand letters outside its encoding, nor the extension used for text without Japanese. `armar --original` writes
  everything in the game's encoding, and says which line has a letter that does not fit.
- It allows up to scene 199, and a number of texts and labels per scene. `armar` warns when the game's `bin/Farthest2015.exe` is there to read them.

## Problems

| Message | What it means |
|---|---|
| `no existe la orden X` | there is no command X. A text needs its quotes, and a label its colon |
| `la escena N no tiene la etiqueta X` | nothing is called X in that scene. A label of another scene needs its number: `12.name` |
| `la etiqueta X esta dos veces` | two labels with the same name in one scene |
| `las escenas nuevas se numeran seguidas: falta la N` | new scenes have to be numbered without gaps |
| `no hay ninguna variable X` | add it to `names.txt` |
| `falta la clase` | say which kind of filter or effect |
| `falta end chapter`, `end chapter sin chapter` | they go in pairs |
| `el renglon ocupa N bytes y entran 4000` | the line is too long: split it with `\n`, or in two texts |
| `la escena no termina en goto, return, back ni end game` | a warning: at the end, it would start over |
| `desde aca las instrucciones se corren` | a warning: see [saves](#saves-and-read-text) |
| `N textos en UTF-8` | a warning: fine in xuse-rt, not in the original |

| What happens | What to look at |
|---|---|
| Nothing changes | does the program list the mod at startup? Is a later mod replacing the same scene, or `0.cd`? |
| A picture appears suddenly | it needs a `transition` before it and `wait transition` after |
| The new picture covers nothing, or is covered | `order`, and for backgrounds `band` |
| The old music keeps playing under the new one | `music stop` first, or `music change` |
| A text does not wait for a click | the scene is in `textmode 1`: add `pause` or `page`, or go back to `textmode 0` |
| A speaker's name does not show | only `textbox skin 0` and `6` have a place for it |

## Sharing

A built `.cd`, and the extracted files, contain the game's script: do not publish them. What is yours is what you wrote: scenes made from scratch, `names.txt`,
and a patch without context, which contains only your lines and the removed ones' positions if you do not remove any text:

```sh
diff -U0 -rN original_script/ script/ > my_mod.patch      # patch -p1 -d script/ < my_mod.patch
```

Check it before publishing: a line of the game that you changed or removed is in the patch too.
