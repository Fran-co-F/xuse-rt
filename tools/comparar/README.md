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
  partidas que haya **ahí**) y sin unidades que apunten al home. `XUSE_OG_DIR1`, `2`... son copias para grabar en paralelo.
- No se compara: sonido, velocidad de escritura del texto, parámetros de los filtros, skip y auto.

## Dibujo

    FOTOS="--fotos 5 --max-fotos 50" tools/comparar/tanda.sh CARPETA 9 30 ESCENA:INSTRUCCION...   # además guarda .fot
    make fotos JUEGO=... FOTOS=CARPETA                          # solo el dibujo, con las capas de la foto
    ./comparar_traza CDFILES -f HD CARPETA/*.trz                # de punta a punta: con las capas de nuestro intérprete

Cada foto trae el cuadro compuesto, la lista de lo que se dibujó (capas con sus campos, módulo y parámetros) y, durante un CrossFade, la imagen
vieja. `comparar_fotos` lo compone con `src/dibujo.c` y cuenta píxeles distintos; lo que no sabemos dibujar se tapa y no cuenta, y al final dice cuánto
quedó a la vista. **Las fotos contienen imágenes del juego: no van al repo.** Un filtro solo figura en la lista final si se vio en alguna foto.
