# xuse-rt

Lectores en C11 (sin dependencias fuera de libc) para los contenedores de datos del motor Xuse de
**最果てのイマ COMPLETE** (2015).

## Módulos (`src/`)

- `src/bin.[ch]`: contenedores BIN / `.xsa` (audio Ogg Vorbis sin cifrar).
- `src/xarc.[ch]`: contenedores XARC (`.arc`), con nombres CP932 de nibbles invertidos.
- `src/gaf.[ch]`: contenedores GAF4 (`.004` y GAF4 anidados en XARC), descifrado de índice y chunks (`DSET`, `PICT`, `FTAG`).
- `src/cd.[ch]`: scripts compilados `NNNN.cd` (tabla, código de instrucciones de 12 bytes y pool).

## Herramientas (`tools/`)

- `tools/manifiesto.c`: recorre la carpeta del juego (`iso/`) y genera un manifiesto TSV con hashes SHA-256 (`tools/sha256.[ch]`), sin imprimir nombres internos.
- `tools/corromper.c`: prueba de robustez que trunca y corrompe copias en memoria con semilla fija (al menos 10.000 aperturas por formato).

## Compilación y pruebas

```sh
make
make test
make asan
./manifiesto /ruta/al/iso > salida.tsv
```

También se puede pasar `JUEGO=/ruta/al/iso` a `make test` y `make asan` para incluir copias en memoria de archivos reales en `corromper`.

## Créditos

El esquema de claves y descifrado de GAF4/XARC está basado en [GARbro](https://github.com/morkt/GARbro)
(Copyright (c) 2014-2020 morkt, licencia MIT).
