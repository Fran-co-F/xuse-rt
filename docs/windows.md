# xuse-rt en Windows

Un solo programa de 64 bits (`xuse-rt.exe` y `SDL3.dll`) para Windows 10 o más nuevo, compilado desde Linux con mingw-w64. Está probado con Wine,
**no en un Windows real** (abajo, qué falta).

## Compilar

Hacen falta `x86_64-w64-mingw32-gcc` y `g++` (con UCRT), `cmake`, `curl` y `python3`. No instala nada en el sistema.

```sh
tools/deps_win.sh     # una vez, unos minutos: baja y compila las dependencias en terceros/win64/ (fuera de git)
make windows          # deja dist/xuse-rt-windows/, lista para copiar
make probar_windows JUEGO=/ruta/al/iso      # con Wine, sin ventana
```

`tools/deps_win.sh` usa versiones fijas, comprobadas con su SHA-256: SDL3 (la dll oficial) y, enlazadas dentro del exe, zlib, ogg, vorbis, FreeType
y shaderc. Con `SHADERC=0` no baja shaderc, que es lo que más tarda: quedan los filtros lineal y cercano, sin bicúbico ni Anime4K.

La carpeta trae `xuse-rt.exe`, `SDL3.dll`, `shaders/`, `licencias/` y `LEEME.txt`. Nada del juego.

## Usar

Copiar todo a la carpeta del juego (la que tiene `HD` y `CD`) y hacer doble clic, o arrastrar esa carpeta sobre `xuse-rt.exe`, o
`xuse-rt.exe "D:\ruta\al juego"`. Las opciones son las mismas que en Linux.

- **Partidas y `xuse-rt.ini`**: en `%APPDATA%\xuse-rt`. El formato es el mismo que en Linux: se pueden copiar de uno a otro.
- **Fuente**: `C:\Windows\Fonts\msgothic.ttc`. Si Windows no la tiene, está en las «fuentes complementarias en japonés» (Características opcionales),
  o se indica otra con `--fuente` (se recuerda).
- **Mejorar la imagen (upscaler)**: F8 pasa al filtro siguiente (Mayús+F8, al anterior) y queda guardado. Bicúbico y Anime4K necesitan Vulkan; si la
  placa no lo tiene, solo aparecen lineal y cercano. Ver `docs/mineria.md`.
- **Avisos**: van a la consola desde donde se lo abrió; con doble clic, a `%TEMP%\xuse-rt.log`. Como es un programa de ventana, `cmd` no espera a que
  termine: `start /wait xuse-rt.exe ...`.

## Qué cambia respecto de Linux

Todo lo propio de Windows está en `programa/windows.c`, `programa/red.c` (sockets), `programa/voces.c` (sonidos del sistema) y `win/`.

- **Rutas**: el código usa `fopen`, `rename`, `remove` y `getenv` comunes con texto en UTF-8. Al enlazar, `--wrap` los manda a `programa/windows.c`,
  que llama a las versiones anchas; así vale también para FreeType y para código nuevo, sin tocar nada. Otras funciones de archivos
  (`opendir`, `stat`, `mkdir`) no pasan por ahí: en `programa/` conviene usar las de SDL, que ya son UTF-8.
- **`fopen`** siempre abre en binario. **`rename`** pisa el destino en un paso e insiste 200 ms si otro programa (un antivirus) lo tiene abierto.
- **`long` es de 32 bits**: para números que pueden pasar de 2^31, `long long` o `int64_t`.
- **Pila** de 8 MB, como en Linux.
- El manifiesto (`win/xuse-rt.manifest`) pide UTF-8 para los parámetros y el tamaño real de la pantalla (sin agrandado borroso).

## La prueba con Wine

`tools/probar_windows.py` corre lo mismo en Linux y en el exe y exige el mismo resultado: las pruebas de `make test`, 8 partidas al azar, los guiones
de entrada con sus fotos y sonidos, las partidas de uno abiertas en el otro, rutas con espacios y japonés, una traducción como mod, el texthooker, los
filtros con Vulkan, la ventana en el driver «null» de Wine, y las trazas del original si está `TRAZAS`. Usa un prefijo propio (`build/win/prefijo`),
sin pantalla, sonido ni mandos. Se puede pedir una parte (`python3 -I tools/probar_windows.py rutas`), y con `PARES=1` ocupa la mitad de la máquina.
`filtros` usa la placa de video.

Las partidas de ranura llevan la hora, que también se ve en pantalla: esas diferencias se cuentan aparte, y las dos horas tienen que ser casi la
misma. Sus miniaturas se comparan descomprimidas: zlib (Windows) y zlib-ng (Linux) comprimen distinto.

## Falta probar en un Windows real

- La ventana en una pantalla: abrir, F11, cambio de tamaño, pantallas con escala de 125 % o más, dos monitores.
- Sonido por la placa y videos sincronizados; mando; teclado japonés (IME) al escribir el comentario de una partida.
- Bicúbico y Anime4K con los controladores de Vulkan de Windows.
- «Guardar la voz» (cuadro de Windows) y «ponerla como sonido del sistema» (escribe en el registro; en las pruebas se simula).
- Que las funciones matemáticas de la biblioteca de Microsoft den el mismo último decimal que las de Wine: podría cambiar algún píxel en 1.
- Texthooker: que se corte la conexión del cliente que pide y nunca lee. Con Wine 11 `closesocket` termina bien, pero la conexión sigue viva.
- Antivirus y SmartScreen: el exe no está firmado, así que Windows puede avisar la primera vez.
