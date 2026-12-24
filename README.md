# xuse-rt

Reimplementación en C11 del motor Xuse de **最果てのイマ COMPLETE** (2015). Hoy tiene los lectores de archivos y el
intérprete de guiones, el dibujo (capas, filtros, texto y ventana de diálogo), el sonido, los videos y un programa con ventana, entrada, título, guardar/cargar, opciones e historial. Faltan los extras. Los extras y los créditos leen sus tablas de `Farthest2015.exe` (`bin/` del disco o la carpeta instalada); sin él quedan apagados. Requiere zlib; el programa, además, SDL3, vorbisfile y FreeType, y la fuente `msgothic.ttc`. Necesita los datos del juego original, que no están acá.

## Módulos (`src/`)

- `src/bin.[ch]`: contenedores BIN / `.xsa` (audio Ogg Vorbis sin cifrar).
- `src/xarc.[ch]`: contenedores XARC (`.arc`), con nombres CP932 de nibbles invertidos.
- `src/gaf.[ch]`: contenedores GAF4 (`.004` y GAF4 anidados en XARC), descifrado de índice y chunks (`DSET`, `PICT`, `FTAG`).
- `src/cd.[ch]`: scripts compilados `NNNN.cd` (tabla, código de instrucciones de 12 bytes y pool).

- `src/lienzo.[ch]`, `dibujo.[ch]`, `filtro.[ch]`: superficies, mezclas, capas y filtros por software, con el redondeo del original.
- `src/trans.[ch]`, `trans_tiempo.h`, `escala.[ch]`: transiciones (las 49), cuánto dura cada una, y copia con escala y giro.
- `src/pantalla.[ch]`: compone el cuadro completo desde el estado del intérprete.
- `src/imagen.[ch]`, `png.[ch]`: imagen por número y decodificador PNG (usa zlib).
- `src/guion.c`, `tareas.c`, `interp.c`, `ops_*.c`: intérprete. Ver `docs/ESPEC.md` y `docs/opcodes.md`.

- `src/letra.[ch]`, `texto.[ch]`, `ventana.[ch]`: letras, armado del texto, ventana de diálogo, enlaces y elecciones.
- `src/exe.[ch]`: tablas del exe (galería, música, escenas, voces y créditos). Acá no hay ninguna.
- `src/mezcla.[ch]`: mezclador de música, efectos y voces. `src/partida.[ch]`: guardar y cargar.
- `src/mineria.[ch]`, `protocolo.[ch]`, `grabar.[ch]`: texto para minar vocabulario, WebSocket y JSON, y archivos PNG y WAV.
- `programa/`: el juego con ventana (`make programa`, `./xuse-rt --fuente msgothic.ttc /ruta/al/iso`). Teclas y estado, en la sección 11 de `docs/ESPEC.md`.

## Minar vocabulario y filtros de imagen

- **Texto**: con el juego abierto, cada línea sale por `ws://127.0.0.1:6677` (texthooker-ui, Yomitan) y por `ws://127.0.0.1:6677/ccrt` (yomiocr: además voz, captura y búsqueda en el historial). Solo en esta máquina.
- **Filtros**: F8 y Mayús+F8 cambian entre lineal, cercano, bicúbico y Anime4K. Los dos últimos necesitan `libshaderc` al compilar (opcional) y SDL 3.4.

Se configuran en `xuse-rt.ini`, en la carpeta de datos: `texthooker=6677` (0 = apagado), `capturas_historial=16`, `filtro=lineal`. Detalles y protocolo en `docs/mineria.md`.

Mods de archivos sueltos y traducción del guion en UTF-8: `docs/mods.md`.

## Herramientas (`tools/`)

- `tools/manifiesto.c`: recorre la carpeta del juego (`iso/`) y genera un manifiesto TSV con hashes SHA-256 (`tools/sha256.[ch]`), sin imprimir nombres internos.
- `tools/corromper.c`: prueba de robustez que trunca y corrompe copias en memoria con semilla fija (al menos 10.000 aperturas por formato).
- `tools/prueba_guion.c`: ejecuta los guiones sin ventana. Solo imprime números.
- `tools/comparar/`: compara el intérprete y el dibujo con el juego original corriendo.

## Compilación y pruebas

```sh
make
make test
make asan
./manifiesto /ruta/al/iso > salida.tsv
```

Para Windows (se compila desde Linux): `tools/deps_win.sh` y `make windows`. Ver `docs/windows.md`.

También se puede pasar `JUEGO=/ruta/al/iso` a `make test` y `make asan` para incluir copias en memoria de archivos reales en `corromper`.

Para Android (`make android`), ver [docs/android.md](docs/android.md).

## Créditos

El esquema de claves y descifrado de GAF4/XARC está basado en [GARbro](https://github.com/morkt/GARbro)
(Copyright (c) 2014-2020 morkt, licencia MIT).

Los videos se decodifican con [pl_mpeg](https://github.com/phoboslab/pl_mpeg) (Dominic Szablewski, licencia MIT), en `terceros/`.

Los shaders de `shaders/` son de [Anime4K](https://github.com/bloc97/Anime4K) (bloc97, licencia MIT, `shaders/LICENSE-Anime4K`).

El código se escribió con ayuda de IA.
