# Minar vocabulario y filtros de imagen

Nada de esto está en el juego original. El código sale de `ccrt`, otro motor del mismo autor, adaptado; cada archivo dice de cuál.

## `xuse-rt.ini`

En la carpeta de datos, junto a las partidas (`~/.local/share/xuse-rt/` en Linux, o la de `--datos`). Líneas `clave=valor`; lo que falta queda en su valor
por defecto. El programa solo escribe `filtro`, al cambiarlo con F8, y deja lo demás como estaba. Las opciones de línea de comandos valen por esa vez.

| Clave | Opción | Por defecto | |
|---|---|---|---|
| `texthooker` | `--texthooker PUERTO` | `6677` | puerto en 127.0.0.1; `0` = apagado |
| `capturas_historial` | `--capturas N` | `16` | páginas que se guardan con su imagen para buscarlas (0 a 64; 1,4 MB cada una) |
| `filtro` | `--filtro NOMBRE` | `lineal` | `lineal`, `cercano`, `bicubico` o el nombre de un shader sin `.glsl` |
| `shaders` | `--shaders CARPETA` | | otra carpeta de shaders de mpv, además de las de abajo |

Con `--prueba`, `--entrada` y `--probar-*` el texthooker queda apagado salvo que se lo pida por línea de comandos.

## Texto

Un servidor WebSocket que solo escucha en esta máquina, con el mismo protocolo que ccrt (versión 2): yomiocr, texthooker-ui y Yomitan andan sin cambios.
Como el puerto también es el mismo, el juego que se abre segundo avisa en la consola y sigue sin texthooker.

- **`ws://127.0.0.1:6677/`**: cada línea como texto UTF-8, sin saltos.
- **`ws://127.0.0.1:6677/ccrt`**: mensajes JSON con un campo `tipo`. Al conectarse llega el saludo y, si hay, la última línea:

```json
{"tipo":"hola","protocolo":2,"juego":"最果てのイマ COMPLETE"}
{"tipo":"linea","n":3,"texto":"…","hablante":"…","voz":123456,"escena":3}
```

- `voz`: el número del guion, `-1` si no hay. Trae las dos cosas juntas: el banco es `(voz - 1) / 100000` y el sonido, `(voz - 1) % 100000 + 1` (`0x41f080`).
  Si la línea tiene varias, `voz` es la primera y se suma `"voces":[…]` con todas, hasta 16 (en el guion no pasa nunca; no está en ccrt; quien no lo conoce lo ignora).
- `hablante`: el nombre de la ventana, `""` si no hay. `escena`: número de escena. `n`: cuenta desde que se abrió el programa.

Pedidos, con un `ref` numérico opcional que vuelve en la respuesta:

| Pedido | Respuesta |
|---|---|
| `{"pedir":"captura"}` | `{"tipo":"captura","ruta":"….png","ancho":800,"alto":600}`: la pantalla de ahora, sin filtro ni avisos |
| `{"pedir":"voz","id":123456}` | `{"tipo":"voz","id":123456,"ruta":"….wav"}`: WAV de 16 bits, tal como está en el disco, sin el volumen del juego |
| `{"pedir":"linea"}` | la última `linea` |
| `{"pedir":"buscar","antes":"…","texto":"…","despues":"…","archivos":1}` | `{"tipo":"encontrada","texto":"…","voz":…,"atras":3,"coincide":24,"ruta_voz":"…","ruta_captura":"…"}` |

Si no se puede: `{"tipo":"error","pedido":"…"}`. `buscar` mira las últimas 1024 páginas, también las que se saltaron, y elige la que más bytes de contexto
tiene iguales a cada lado (entre iguales, la más nueva). `texto` es la página entera; `voz`, la del trozo donde está la palabra; `atras`, cuántas páginas
hace. `ruta_captura` es la pantalla cuando esa página terminó de aparecer, `""` si ya no está. Al cargar una partida o volver al título se vacía, como el historial.

Los archivos van a `$XDG_RUNTIME_DIR/xuse-rt/` (o `tmp/` en la carpeta de datos). Quedan las últimas 8 capturas y 32 voces: hay que copiarlos enseguida.

### Qué es una línea (`programa/mineria.c`)

- Se manda cuando el texto está entero y el guion espera un clic (ops `0x40` en modo 0, `0x52`, `0x53`, `0x62`, `0x68`); en automático, apenas está entero. Si el guion cierra la página
  sin esperar, al cerrarse. Después de `0x52` la página sigue: va solo lo nuevo.
- Los renglones del guion se unen sin nada en el medio y se les saca la sangría (`U+3000`). El ruby (`0x44`) y los enlaces (`0x46`) van en registros aparte, así que nunca se mezclan.
- En los modos de texto sin lugar para el nombre (`0x4679d0`) el nombre se dibuja como primer renglón, y así va en `texto`, con `hablante` vacío.
- Saltando (S o Ctrl) no se manda nada. Si el salto termina en una página, esa página va entera.
- Al volver de una subescena la página se arma de nuevo (`0x46e6f0`): eso no es texto nuevo y no se repite. Al cargar tampoco se manda nada; la página donde empieza la partida se escribe otra vez en
  pantalla y va cuando termina, como cualquiera.
- Cada opción de una elección (`0x62`) es una línea.

### Por dentro

`programa/texthooker.c` corre en su propio hilo. El del juego le deja la línea o la imagen y sigue: nunca espera a un cliente, ni a que se escriba un PNG o se decodifique una voz. A cada
cliente se le guarda hasta 1 MB sin leer y después se lo corta; el que no saluda en 5 s, también. `src/mineria.c` (registro y búsqueda), `src/protocolo.c` (WebSocket y JSON) y `src/grabar.c` (PNG y WAV) no usan SDL ni sockets.

## Filtros

F8 pasa al siguiente y Mayús+F8 al anterior (el original no usa ninguna tecla de función, `0x406550`). Se aplican al pasar el cuadro de 800x600, o el del video, a la ventana.

- `lineal`: el de siempre, la misma llamada de dibujo que antes. `cercano`: píxeles nítidos. `bicubico`: Catmull-Rom.
- Los `.glsl` de mpv de tipo fragment (`//!HOOK MAIN`; sin `COMPUTE`, `TEXTURE` ni `BUFFER`, hasta 16 texturas por pase) de la carpeta `shaders` de los datos o la que está junto al programa. Vienen los de
  [Anime4K](https://github.com/bloc97/Anime4K) (bloc97, licencia MIT, `shaders/LICENSE-Anime4K`). Al elegirlos se compilan, y eso detiene la imagen entre 0,2 y 1 s.
- `bicubico` y los shaders necesitan compilar con `libshaderc` (se detecta sola; `make programa SHADERC=0` la saca), SDL 3.4 y el renderer `gpu` de SDL con SPIR-V. Si falta algo quedan `lineal` y `cercano`.

## Pruebas

- `make test` y `make asan` corren `tools/prueba_mineria.c`: texto, registro, búsqueda, JSON, WebSocket, PNG y WAV; con `JUEGO`, además, todos los textos del guion.
- `make probar_mineria JUEGO=...`: `tools/probar_texthooker.py` (un cliente contra `xuse-rt` sin ventana; compara el texto con el de los `.cd`, leído por su cuenta, y solo imprime cantidades y sumas) y
  `xuse-rt --probar-filtros ANCHOxALTO` (driver `offscreen` de SDL: tamaño, bordes, diferencia con la lineal, F8 y milisegundos; con el binario de `build/asan` hay que darle `--shaders`).
