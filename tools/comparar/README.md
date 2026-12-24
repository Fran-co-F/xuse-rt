# Comparar con el original

El original corre sin ventana, se graba lo que hace la tarea del guion y nuestro intérprete repite la traza con la misma entrada.

    tools/comparar/tanda.sh CARPETA SEGUNDOS CLIC ESCENA[:INSTRUCCION]...   # graba, en paralelo si hay varios prefijos
    make comparar JUEGO=... TRAZAS=CARPETA                                  # compara (no hace falta el original)
    ./comparar_traza CDFILES traza.trz -v 40                                # con el detalle de las primeras 40 diferencias

- `gancho.c` se inyecta en `Farthest2015.exe` en memoria: registra cada llamada (acción, valor devuelto, PC, pila, banderas, capas y
  variables), fija `dt` en 16 ms y pone la entrada. No cambia el archivo del juego. No guarda texto ni nombres.
- CLIC = un clic cada N cuadros. Con 2 casi todo se corta; con 45 las transiciones terminan solas. Conviene probar los dos.
- `comparar_traza` iguala el estado tras cada op, así un error no arrastra a las siguientes. Las ops en `NULL` copian el estado del original
  ("copiadas"); al implementarlas pasan solas a compararse.
- Prefijo: copia del que tiene el juego instalado en `XUSE_OG_DIR/pfx`, con `Documents` como carpeta real y propia (`og.py` borra las
  partidas que haya **ahí**) y sin unidades que apunten al home. `XUSE_OG_DIR1`, `2`... son copias para grabar en paralelo. Con
  `XUSE_OG_COPIAS="2 3"` `par.py` usa solo esas.
- No se compara con las trazas: sonido (ver `par.py`), velocidad de escritura del texto, parámetros de los filtros, skip y auto.

## Dibujo

    FOTOS="--fotos 5 --max-fotos 50" tools/comparar/tanda.sh CARPETA 9 30 ESCENA:INSTRUCCION...   # además guarda .fot
    make fotos JUEGO=... FOTOS=CARPETA                          # solo el dibujo, con las capas de la foto
    ./comparar_traza CDFILES -f HD CARPETA/*.trz                # de punta a punta: con las capas de nuestro intérprete

Cada foto trae el cuadro compuesto, la lista de lo que se dibujó (capas con sus campos, módulo y parámetros) y, durante un CrossFade, la imagen
vieja. `comparar_fotos` lo compone con `src/dibujo.c` y cuenta píxeles distintos; lo que no sabemos dibujar se tapa y no cuenta, y al final dice cuánto
quedó a la vista. **Las fotos contienen imágenes del juego: no van al repo.** Un filtro solo figura en la lista final si se vio en alguna foto.

## Pantallas: el mismo guion de entrada en los dos

    XUSE_OG_DIR=... python3 tools/comparar/guion.py ENTRADA.txt CARPETA          # el original
    ./xuse-rt --fuente msgothic.ttc --datos CARPETA2/ --entrada ENTRADA.txt JUEGO   # el nuestro (dice dónde están los enlaces)

La primera línea es `titulo` o `escena N`; las demás, `CUADROS ENTRADA(hex) X Y RUEDA [FOTO]`. El original activa los botones al soltarlos: apretar 4 cuadros y
soltar 4 en el mismo lugar. Las fotos son `.xrgb` de 800x600 y tienen imágenes del juego: no van al repo. Al guardar, el comentario de la partida se acepta vacío.
`XUSE_OG_LOG` y `XUSE_WINEDEBUG` dejan el registro de Wine; un "no volvió" casi siempre es un cuadro de Windows esperando.

    python3 tools/comparar/par.py CARPETA tools/comparar/guiones/*.txt           # los dos a la vez y la comparación, solo en números

`par.py` corre cada guion en el original y en el nuestro y compara las fotos píxel a píxel y los pedidos de sonido cuadro a cuadro (`-n` reusa lo
grabado del original). La primera línea del guion también puede ser `logo` (desde el primer cuadro del programa) o `entrada`; `desbloquear` prende
todos los extras, `var N V` pone una variable del guion, `al_titulo` vuelve al título desde el juego (600 cuadros, sin anotar sonidos), la entrada `40000001` es un doble clic y `tapar X0 Y0 X1 Y1` deja un rectángulo sin comparar. Lo que se tapa o sigue distinto, y por qué:

- el contador de visitas de la entrada y el resplandor de los botones de Extra: son al azar y el original gasta el mismo azar en otras cosas;
- `x_voz`, `y_voz`: las líneas entran desde posiciones al azar; el botón de guardar el WAV sale apagado porque no está hecho (PENDIENTE);
- `q6`..`q8` de `x_*`: mientras el cartel del modo se desliza (200 ms) el original lo repinta encima de sí mismo sin limpiar y queda más marcado;
- `t1`..`t4` de `tit1`: el video corre en el original con el reloj real y el último cuadro no es el mismo;
- `g_*` (guardar y cargar): la hora; el nombre del capítulo, que Wine corta (ver `docs/ESPEC.md`); dos o tres píxeles de un trazo de las preguntas. El cuadro del comentario
  es de Windows y no se ve ni se compara: `og.py` lo acepta vacío y copia el título como lo hace al abrirse (`0x4694dc`);
- sonidos de `g_*` que solo anota el nuestro al cargar: `canal 0 1000` (en este prefijo el BGM del original nunca figura como sonando para `0x47abb0`) y el `tocar` con que se reanudan los
  bucles de la partida (el original los reanuda por `0x47f220`, que el gancho no espía). Al empezar con `escena 4`, el primer `tocar` sale un cuadro antes en el original (2 y 3): sin averiguar;
- el original para la voz de esa pantalla por fuera de las funciones que espía el gancho.

Todavía sin igualar (PENDIENTE):

- última foto de `g_cargar`: al empezar de cero desde el juego, el icono de espera sigue en el original con la vuelta que traía y el nuestro arranca de nuevo;
- `g_enlace`: el original sigue un enlace al soltar el botón y el nuestro al apretarlo (tres cuadros en ese guion);
- `historial`: el original tarda más en abrir (unos 45 cuadros, con otra transición), vuelve de golpe al cerrar y corta la voz con 100 ms al avanzar.
