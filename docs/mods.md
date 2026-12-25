# Mods and translations

xuse-rt can use loose files instead of the game's, without touching the originals: script, images, voices, music, sound effects,
videos and fonts. The original engine has nothing like this. Without mods, everything is read as usual.

- [Quick start: replacing an image](#quick-start-replacing-an-image)
- [Where mods go](#where-mods-go)
- [What can be replaced](#what-can-be-replaced)
- [Translating the script](#translating-the-script)
- [Letters and fonts](#letters-and-fonts)
- [Saves and read text](#saves-and-read-text)
- [Problems](#problems)
- [How it works inside](#how-it-works-inside)

## Quick start: replacing an image

1. Start the game with `./xuse-rt --mods-registro /path/to/game`. The terminal prints the name of every file it reads.
2. Get to the image. The last names printed are the ones you want, for example `bg/12`.
3. Save your picture as PNG, the same size as the original, in `mods/my-mod/bg/12.png` inside the game folder.
4. Restart the game.

## Where mods go

Each mod is a folder inside a `mods` folder:

- `<game>/mods/NAME/`, next to `HD` and `CD`;
- `<data>/mods/NAME/`, where the saves and `xuse-rt.ini` are (see [installing.md](installing.md#saves-and-settings)).

They are applied in alphabetical order, first those of the game and then those of the data folder. If two have the same file, the last one
wins, so it helps to number them: `10-translation`, `20-voices`. A folder whose name starts with `-` is not loaded, and the `xuse-rt` page of the options turns all of them off. At startup the program lists
the mods it found and how many files each has. Changes are seen the next time the program starts.

| To | Command line | `xuse-rt.ini` |
|---|---|---|
| use only another folder (the one that contains the mods) | `--mods FOLDER` | `mods=FOLDER` |
| see each file as it is read, and whether it came from a mod | `--mods-registro` | `mods_registro=1` |

## What can be replaced

Upper and lower case do not matter, and neither do the folders `HD`, `CD` and `CDFiles`. In numbered files, leading zeros and the extension do not
matter either: `bg/69.png` and `bg/00069` are the same.

| In the mod | Replaces | Format |
|---|---|---|
| `0012.cd`, `0.cd` | a scene, or the label names | the game's (`traducir.py` and `guion.py` make them) |
| `bg/N`, `bu/N` | a background or a sprite | PNG |
| `NAME/N`, such as `title/3` | cell N of `NAME.004`: the interface | PNG |
| `bm/N`, `k/N`, `bv/N`, `cgv/N`, `wss/N` | music, sound effect, voice, gallery voice, system voice | Ogg Vorbis |
| `mv0000.bin` | a video | the game's |
| `bg0001.004`, `gd.arc`, `WaitIcon.004`, `X.ap`… | a whole container, or an entry of an `.arc` | the game's |
| `fuente.ttf` (or `.otf`, `.ttc`) | the text font | |
| `respaldo.ttf` (or `.otf`, `.ttc`) | where to look for letters the other font lacks | |

- **PNG**: 8 bits per channel, not interlaced, the same size as the original, because positions come from it. Transparency is kept.
- **Ogg**: 44,100 Hz, 1 or 2 channels. Music loops from the beginning, or from the sample given in the comment `LOOPSTART=`.
- `Farthest2015.exe` cannot be replaced.

If a file is broken, cut short or in a format that does not work, there is a message on the terminal, and the previous mod's file or the original is used.

## Translating the script

`tools/traducir.py` turns the script into UTF-8 text files and builds the mod. It only needs Python 3. It only changes texts: to add lines, choices or
scenes, or change what happens, see [Editing the script](script.md).

> The text files contain **the whole script**. Opening them spoils the game.

```sh
python3 tools/traducir.py sacar  /path/to/game text/                                        # once: extract
# edit text/*.txt
python3 tools/traducir.py armar  text/ /path/to/game /path/to/game/mods/10-translation/     # build
./xuse-rt /path/to/game
```

`armar` only writes the scenes that changed, and can be repeated over the same folder: what goes back to the original text goes back to being the game's. If
something is wrong it says the file and line (`0012.txt:40: …`) and writes nothing.

### The files

`text/` gets one `.txt` per scene, `nombres.txt` (names) and `etiquetas.txt` (labels). A text looks like this (invented):

```
@120 texto voz=300012
nombre| Ana
| First line of the text,
| and the second.
```

- **Change only what comes after `| `.** The line with `@` is the instruction; leave its number alone.
- A text can have as many lines as needed, more or fewer than before. Long ones wrap by themselves.
- Lines starting with `;` are comments. `\\` is a backslash, `\u3000` a wide space, and `\xHH` a byte of the original that is not text.

| File or line | What it is |
|---|---|
| `nombre\|` | the speaker's name in this text |
| `nombres.txt` | `original = new`: changes a name in the whole script. A `nombre\|` changed by hand in a scene wins |
| `etiquetas.txt` | chapter titles |
| `@N eleccion` | a choice: one option per line, and there must be as many as before |
| `@N rubi`, `@N enlace`, `@N formato` | ruby, link or format over a piece of **the text that follows** |

Ruby, links and formats say row, column and length, counted in letters from 1. After changing the text it is easier to name the word and let the tool count:
`@118 enlace sobre=word`.

### Limits

One line fits in 4000 bytes, a choice option in 1000, a ruby in 90 and a title in 120. In UTF-8 an accented letter takes 2 bytes and a Japanese one takes 3.

If a page does not fit in the window it is shrunk down to 60 %. If it still does not fit, the rest is not drawn. `armar` warns about those pages.
With a larger [text size](options.md#text-size) in the options the page takes the largest one that fits.

### Checking

Start the game with the mod and load a save near the place: saves work the same with and without it. `python3 tools/traducir.py probar /path/to/game`
checks the tool itself: extracting and building without changes has to give identical files.

## Letters and fonts

A mod can use any Unicode character everywhere: text, names, ruby, links, choices, titles, the history, the texthooker and save comments. If the font
does not have a letter it is looked for, in order, in `respaldo.ttf`, in `fuente_respaldo=` of `xuse-rt.ini` and in the system's fonts. If none has it,
a replacement character or a box is drawn.

**Include a font in the mod.** MS Gothic, the game's font, gives every Latin letter the same width, and makes Greek, Cyrillic and curly quotes as wide as
a kanji. With an ordinary font as `fuente.ttf`, each letter takes its own width. Letters it does not have, such as the Japanese ones, still come from MS Gothic.

| Script | |
|---|---|
| Latin (with Vietnamese), Greek, Cyrillic, Chinese, Japanese, Korean, symbols, anything beyond the basic plane | works |
| Combining marks (`a` + U+0301) | works |
| Emoji | in one colour. Sequences of several, such as flags and families, come out separate |
| Hebrew, Arabic | **no**: drawn left to right, and Arabic without joining |
| Devanagari and other Indic scripts, Thai, Khmer | **no**: clusters are not formed |

The last two rows need shaping (HarfBuzz and bidirectional order), which is not there. Nothing crashes, and the texthooker gets the right text.

Text breaks between words; in Chinese and Japanese, between letters and following their rules. What a mod does not change is drawn exactly as in the original.

## Saves and read text

Saves and read marks store the scene and the instruction number. `traducir.py` never adds, removes or moves instructions, so a save opens with the mod, without it or
with another version of the translation. [`guion.py`](script.md#saves-and-read-text) can move them, and then the saves made further on in that scene open in the wrong place. It says from which line on.

## Problems

| What happens | What to look at |
|---|---|
| Nothing changes | Does the program list the mod at startup? The folder must be `mods/NAME/file`, not `mods/file` |
| The mod is listed but the file is not used | Start with `--mods-registro`: the name printed must match yours, and it says when it comes from a mod |
| "xuse: …" message about the file | Wrong size, interlaced PNG, or another sample rate |
| Letters are too far apart | Add a `fuente.ttf` |

Before publishing a mod: a built `.cd` contains the game's script, and an edited picture contains the game's art. Publishing the text files or a patch
has the same problem. What is safe to share is what you made yourself.

## How it works inside

- **Encoding** (`src/cadena.h`): a text starts in CP932, and byte `0xFF`, which exists neither there nor in UTF-8, switches to UTF-8 and back. The mark travels with
  the text everywhere. The original engine does not understand it: the `.cd` files of a mod are for xuse-rt.
- **Files** (`src/mods.h`): `mods_ruta` says whether there is a replacement for a name, and `mods_malo` discards one that does not work.
- **Drawing**: `cadena`, `letra`, `texto` and `lienzo` know nothing about the engine or the window, so they can be taken to another project. To add HarfBuzz, the
  place is `texto_armar`, where each letter gets its glyph and position.
- **Tests**: `make probar_mods` (part of `make test` and `make asan`) and, with the game, `tools/probar_traduccion.py` and `tools/probar_guion.py`.
