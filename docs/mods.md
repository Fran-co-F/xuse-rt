# Mods

xuse-rt puede usar archivos sueltos en lugar de los del juego, sin tocar los originales: guion, imágenes, voces, música, efectos, videos y
fuentes. No existe en el original. Sin mods, todo se lee como siempre.

## Dónde van

Cada mod es una carpeta dentro de una carpeta `mods`:

- `<juego>/mods/NOMBRE/` (junto a `HD` y `CD`);
- `<datos>/mods/NOMBRE/` (la carpeta de las partidas y de `xuse-rt.ini`; en Android, `xuse-rt/partidas/`).

Se aplican en orden alfabético, primero los del juego y después los de datos: si dos traen el mismo archivo, vale el último (conviene
numerarlos: `10-traduccion`, `20-voces`). Con `-` delante del nombre no se carga. Al arrancar se dice qué mods hay y cuántos archivos tienen.
Los cambios se ven al volver a abrir el programa.

| Para | Línea de comandos | `xuse-rt.ini` |
|---|---|---|
| usar solo otra carpeta (la que contiene los mods) | `--mods CARPETA` | `mods=CARPETA` |
| ver qué archivo se lee en cada momento, y si salió de un mod | `--mods-registro` | `mods_registro=1` |

## Qué se puede poner

No importan las mayúsculas ni las carpetas `HD`, `CD` y `CDFiles`. Con un número tampoco importan los ceros de adelante ni la extensión:
`bg/69.png` y `bg/00069` son lo mismo. El número es el que muestra `--mods-registro`.

| En el mod | Reemplaza | Formatos |
|---|---|---|
| `0012.cd`, `0.cd` | una escena, o los nombres de las etiquetas | el del juego (los arma `traducir.py`) |
| `bg/N`, `bu/N` | un fondo o un personaje | PNG |
| `NOMBRE/N` (`title/3`) | la celda N de `NOMBRE.004`, la interfaz | PNG |
| `bm/N`, `k/N`, `bv/N`, `cgv/N`, `wss/N` | música, efecto, voz, voz de Extra, sonido del sistema | Ogg Vorbis |
| `mv0000.bin` | un video | el del juego |
| `bg0001.004`, `gd.arc`, `WaitIcon.004`, `X.ap`... | un contenedor entero, o una entrada de un `.arc` | el del juego |
| `fuente.ttf` (`.otf`, `.ttc`) | la fuente de los textos | |
| `respaldo.ttf` | de dónde sacar las letras que a la otra le faltan | |

- **PNG:** 8 bits por canal, sin entrelazar, y del mismo tamaño que el original (las posiciones salen de ahí).
- **Ogg:** 44.100 Hz, 1 o 2 canales. La música vuelve a empezar desde el principio, o desde la muestra que diga el comentario `LOOPSTART=`.
- `Farthest2015.exe` no se reemplaza.

Si un archivo está roto, cortado o en un formato que no va, se avisa por la salida de errores y se usa el del mod anterior o el original.

## Traducir, de punta a punta

`tools/traducir.py` (Python 3, sin nada más) pasa el texto del guion a archivos UTF-8 y arma el mod:

```sh
python3 tools/traducir.py sacar /ruta/al/juego texto/                               # una vez
# editar texto/*.txt
python3 tools/traducir.py armar texto/ /ruta/al/juego /ruta/al/juego/mods/10-traduccion/
./xuse-rt --fuente msgothic.ttc /ruta/al/juego
```

`armar` escribe solo las escenas que cambiaron. Si algo está mal lo dice con archivo y línea (`0012.txt:40: ...`) y no escribe nada.
`armar` se puede repetir sobre la misma carpeta: lo que se vuelva a dejar como estaba, vuelve a ser lo del juego.

En `texto/` queda un `.txt` por escena, `nombres.txt` y `etiquetas.txt`. Un texto se ve así (inventado):

```
@120 texto voz=300012
nombre| Ana
| Primer renglón del texto,
| y el segundo.
```

- Se cambia lo que va después de `| `. Un texto puede tener los renglones que hagan falta, más o menos que antes; los largos se cortan solos.
  La línea con `@` es la instrucción: el número no se toca.
- `nombres.txt` cambia un nombre en todo el guion: `original = nuevo`. Un `nombre|` cambiado a mano en una escena le gana.
- `etiquetas.txt` tiene los títulos de los capítulos.
- `@N eleccion`: una opción por renglón, y tienen que quedar las mismas.
- `@N rubi`, `@N enlace` y `@N formato` van sobre un pedazo del texto **que sigue** y dicen fila, columna y largo contados en letras desde 1.
  Al cambiar el texto, lo más cómodo es `sobre=` con la palabra, y la herramienta saca la cuenta: `@118 enlace sobre=palabra`.
- Las líneas que empiezan con `;` son comentarios. `\\` es una barra, `\u3000` un espacio ancho, y `\xHH` un byte del original que no es texto.
- Un renglón entra en 4000 bytes; una opción, en 1000; un rubi, en 90; un título, en 120.

Para probar, abrir el programa con el mod y mirar una partida guardada cerca (las partidas sirven igual con el mod y sin él).
`python3 tools/traducir.py probar JUEGO` revisa la herramienta: saca y arma sin cambios y tiene que salir idéntico byte a byte.

## Las letras

Un mod puede usar cualquier carácter Unicode, en todos lados: texto, nombre, rubi, enlaces, opciones, títulos, historial, texthooker y el
comentario de la partida. Si la fuente no trae una letra se busca, en orden, en `respaldo.ttf`, en `fuente_respaldo=` de `xuse-rt.ini` y en
las fuentes del sistema; si no la tiene ninguna, se ve un rombo con un signo de pregunta o un cuadro.

- Lo que viene en UTF-8 avanza lo que mide cada letra y se corta entre palabras (en chino y japonés, entre letras y con sus reglas).
- MS Gothic trae las letras griegas y cirílicas y las comillas “ ” ‘ ’ tan anchas como un kanji. En un mod se sacan de la fuente siguiente que las
  tenga; si no hay ninguna, quedan anchas. Para que toda la letra sea pareja, lo mejor es una `fuente.ttf` propia en el mod.
- Si una página no entra en la ventana se achica hasta el 60 %; si ni así entra, avisa y lo que sobra no se dibuja. `armar` también lo avisa.
- El modo automático espera según las letras: una ancha cuenta como dos angostas.
- Lo que un mod no cambió sigue en CP932 y se dibuja idéntico al original; con otra fuente, cada letra ocupa lo mismo que en MS Gothic.

| Escritura | |
|---|---|
| Latina (con vietnamita), griega, cirílica, china, japonesa, coreana, símbolos, y lo que ocupa 4 bytes | bien |
| Marcas combinantes (`a` + U+0301) | bien: se unen si existe la letra ya hecha, y si no se dibujan centradas encima o debajo |
| Emoji | en un color; las secuencias de varios (banderas, familias) salen sueltas |
| Hebrea, árabe | no: de izquierda a derecha, y el árabe con las letras sin unir |
| Devanagari y otras de la India, tailandesa, jemer | no: sin formar los grupos, y sin cortar palabras donde no hay espacios |

Las dos últimas necesitan modelado (HarfBuzz y el orden bidireccional), que no está. No se cae nada, y al texthooker llegan bien.

## Partidas y texto leído

Las partidas y las marcas de leído guardan la escena y el número de instrucción. `traducir.py` no agrega, saca ni mueve instrucciones, así que
una partida se puede abrir con el mod, sin él o con otra versión de la traducción, y lo leído sigue leído. Un `.cd` hecho con otra herramienta
que sí las mueva deja las partidas de esa escena en otro lugar: ahí hay que empezar de nuevo.

El formato de las partidas no cambió. El título del capítulo y el comentario se guardan como estaban en pantalla; si tienen letras de fuera de
CP932 llevan la marca de abajo, y una versión anterior de xuse-rt los muestra mal pero abre la partida.

## Por dentro

- **Codificación** (`src/cadena.h`): un texto empieza en CP932, y el byte `0xFF`, que no existe ni ahí ni en UTF-8, pasa a UTF-8 y vuelve. La
  marca viaja con el texto a todos lados, sin campos nuevos. Las letras se recorren solo con `cad_letra`; lo inválido o cortado es U+FFFD y un
  aviso. El original no entiende la marca: los `.cd` de un mod son para xuse-rt.
- **Archivos** (`src/mods.h`): `mods_ruta` dice si hay un reemplazo para un nombre y `mods_malo` descarta el que no sirve. `programa/mods.c` recorre
  las carpetas.
- **Dibujo**: `cadena`, `letra`, `texto` y `lienzo` no conocen al motor ni a la ventana: a un `TextoCampo` se le da texto, caja, tamaño, color y
  cuántas letras mostrar, y devuelve medidas y zonas de enlaces. Se pueden llevar tal cual a otro proyecto. Para sumar HarfBuzz, el lugar es
  `texto_armar`, donde cada letra recibe su dibujo y su posición.
- **Pruebas**: `make probar_mods` (dentro de `make test` y `make asan`) y, con el juego, `tools/probar_traduccion.py`.
