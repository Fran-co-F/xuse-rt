# Sharp text

The original composes everything at 800x600 and the window only stretches the result, letters included. With `texto_nitido=1` in `xuse-rt.ini` (the default; also "Sharp text" on the
`xuse-rt` page of the options) the image filter only sees the picture, and the letters are drawn on top at the resolution of the window. With the option off, or with the window at 800x600
or smaller, what comes out is the same as always, pixel for pixel.

`Pantalla.cuadro` is always complete, with its text: save pictures, texthooker captures and the comparisons against the original do not know this exists.

## How it works

A `Superficie` can carry a companion, `Nitido` (`src/nitido.c`). Everything is still drawn on the surface as before; the companion also keeps:

- `sin`: the same picture without the letters;
- the list of letters: code, font, size, weight, pen position in 800x600, colour, shadow and clip. `src/texto.c` writes it down while drawing;
- `blanco` and `negro`: what a white pixel and a black pixel would have become, from the moment the text was drawn until now.

What is drawn over the text (layers, veils, fades to a colour) is repeated on those pictures with the same routines, only in the 32x16 tiles that have letters. As blending is linear,
a letter of colour `c` now looks `negro + c * (blanco - negro) / 255`: covered, dimmed or half faded, without knowing what was drawn. An opaque picture on top removes the letters it covers.

In a fade between two screens there are two banks of letters, those of the new screen and those of the old one; a letter that is the same in both is kept as one, so it does not flicker.

`nit_malla` turns that into textured quads: one for the whole letter if nothing touched it, and 4x4 pieces (single pixels at an edge) if it is partly covered. `programa/letras.c` keeps the
glyphs in 2048x2048 sheets, each rasterised once per window size from the outlines of the font with antialiasing (`fuente_glifo_grande`), and draws with `SDL_RenderGeometryRaw`: no shaders,
so it works with the `gpu`, `opengles2` and `software` renderers. If the graphics context is lost, or the window or the font changes, the sheets are made again.

The position of each letter is the original's multiplied by the scale; line breaks are not computed again.

## When the old way is used

`nit_borrar` forgets the letters, and what is seen is the text in the picture, through the filter. It happens by itself, frame by frame, in:

- transitions that move the picture. Those that only look at the two pixels of each place (types 0 to 9, 26 and 49) keep the text sharp;
- effects that deform or blur what is already drawn: blur, mosaic, noise, waves, shaking. The blurred background behind a dialog is meant to be blurred;
- filters that mix colour channels, if some letter is not grey.

Not covered: text that is a picture in the original, the "Continue" button, the program's own notices, and letters with an outline (the game does not use them).

## Testing

`prueba_nitido` (in `make test` and `make asan`) applies random operations to two equal surfaces, one with the companion: the pixels must be identical, and the letters drawn over the
textless picture must give the complete one.

```sh
./xuse-rt --datos /tmp/x --medir-texto 2560x1440 --entrada script.txt GAME      # or --prueba N; SDL_RENDER_DRIVER chooses the renderer
```

runs without a window and, every 7 frames, reduces what the window shows to 800x600 and compares it letter by letter with the frame: missing letters, displacement, amount of ink. It only
prints numbers. `XUSE_CADA=N` measures one frame out of N, `XUSE_DETALLE=1` lists the letters that do not match, `XUSE_CAMBIOS=1`
(only with `--prueba`) resizes the window and throws the textures away every 40 frames, and `XUSE_SUMAS=file` writes a checksum of every frame, to compare two builds.
