# Android

APK para arm64-v8a y x86_64, Android 7 (API 24) o más nuevo. No lleva nada del juego: hace falta la copia propia.

**Estado**: compila para los dos procesadores y el motor pasa sus pruebas con la libc de Android (ver [Pruebas](#pruebas)), pero **todavía no se abrió en un teléfono**. Al final está la lista de qué mirar.

## Compilar

Hace falta el NDK r27, el SDK (build-tools 35.0.0 y platforms/android-35), Java, `cmake` y `zip`. Las rutas van en `tools/local.sh` (ver `tools/local.sh.example`).

```sh
. tools/local.sh
tools/deps_android.sh      # una vez: baja SDL3, ogg, vorbis, FreeType y shaderc, comprueba las sumas SHA-256 y los compila en terceros/android/
make android               # deja dist/xuse-rt.apk
```

`SHADERC=0 tools/deps_android.sh` saltea shaderc, que es lo que más tarda: quedan solo los filtros lineal y cercano. La firma es una clave de prueba que
se crea la primera vez en `terceros/android/prueba.keystore`. Otra clave no actualiza la aplicación instalada: hay que desinstalarla, así que conviene guardarla.

## Instalar y poner el juego

1. Copiar `dist/xuse-rt.apk` al teléfono y abrirlo, o `adb install dist/xuse-rt.apk`.
2. Abrir xuse-rt una vez. Pide «Acceso a todos los archivos» y crea la carpeta `xuse-rt/` en el almacenamiento interno.
3. Copiar la carpeta del juego (la que tiene `HD`, `CD` y `bin`) dentro de `xuse-rt/juego/`. Las mayúsculas y minúsculas de los nombres no importan. Si ya está en otro lado, por ejemplo
   en la tarjeta, sirve «Elegir...» y tocar cualquier archivo de adentro: queda recordada.

| En `xuse-rt/` | Qué es |
| --- | --- |
| `juego/` | el juego; solo se lee |
| `partidas/` | partidas, opciones y `xuse-rt.ini`, en el mismo formato que en Linux y Windows: se puede sincronizar (Syncthing) con `--datos` en la PC |
| `partidas/msgothic.ttc` | la fuente, si se la pone (también vale en la carpeta del juego) |
| `args.txt` | opcional: parámetros de la línea de comandos, por ejemplo `--escena 4` |
| `xuse-rt.log` | los avisos de la última vez |

Sin el permiso anda igual, con todo en la carpeta privada de la aplicación (`Android/data/io.github.fran_co_f.xusert/files/juego`): las partidas quedan adentro y no se pueden sincronizar.
Al dar el permiso más adelante se copian a `partidas/`, si ahí no hay otras. No conviene tener el juego abierto en dos aparatos que sincronizan a la vez.

## Fuente

El original usa MS Gothic (`msgothic.ttc`), que es de Windows y no se puede repartir. Está en `C:\Windows\Fonts` de una PC con Windows. Si no está, se usa la japonesa de Android (Noto Sans CJK)
y sale un cartel al empezar: cada letra ocupa lo mismo que en el original, así que los renglones se cortan igual, pero el dibujo de la letra es otro.

## Gestos

| Gesto | Qué hace |
| --- | --- |
| tocar | clic: actúa al levantar el dedo, donde se levanta |
| apoyar, mover y levantar | en los menús, corregir antes de soltar |
| mantener medio segundo, o tocar con dos dedos | menú contextual (clic derecho) |
| deslizar hacia arriba | historial; adentro, el texto sigue al dedo |
| deslizar hacia abajo | esconder la ventana; tocar la trae de vuelta |
| dos dedos apoyados | saltar texto mientras estén (Ctrl) |
| tres dedos | siguiente filtro de imagen |
| Atrás | Esc |

En las opciones y en Extra, arrastrar mueve los deslizadores. Con las barras que se esconden solas, el primer toque en su lugar las muestra unos segundos y el segundo aprieta. Los botones de
las barras aceptan el toque un poco afuera, y los renglones del menú son más altos que con mouse. También andan un mouse, un teclado o un mando conectados.

## Lo que cambia

- Siempre en horizontal y en pantalla completa, con franjas negras a los costados: la imagen es de 4:3. Tocar en las franjas vale.
- Al pasar a segundo plano se detienen el juego y el sonido y se guarda `al_salir.xrt`. Si Android cierra la aplicación mientras tanto, la próxima vez sigue ahí en lugar de ir al título.
- El texthooker viene apagado; `texthooker=6677` en `xuse-rt.ini` lo prende.
- Dibuja con OpenGL ES, con los filtros lineal y cercano. `render=gpu` en `xuse-rt.ini` usa Vulkan y suma bicúbico y Anime4K: no se probó en ningún teléfono, por eso no viene puesto.

## Pruebas

- `make probar_gestos`: la traducción de gestos (`src/gestos.c`), las rutas (`programa/rutas.c`) y la fuente japonesa contra MS Gothic. Va con `make test`.
- `make probar_movil JUEGO=...`: el programa entero con dedos simulados, segundo plano, texturas perdidas y teclado. Va con `make test JUEGO=...`.
- `make probar_bionic JUEGO=...`: las pruebas del motor compiladas para Android x86_64 y corridas en la PC con la libc de Android, sin emulador. arm64 solo se compila.

Lo que ninguna prueba toca es `programa/android.c` (permiso, elegir la carpeta, cierre) y lo que pone el sistema. En el teléfono hay que mirar:

1. Primera vez: pide el permiso, abre el ajuste, y al volver sigue; aparece `xuse-rt/juego/`. «Ahora no» también tiene que dejar seguir.
2. Sin el juego: el cartel; «Elegir...» con un archivo del juego y con uno que no es.
3. Que arranque el logo, el título, un video y el juego, con sonido y sin cortes; que no queden visibles las barras de Android.
4. Cada gesto de la tabla, y las barras fijas y escondidas: si 10 píxeles alcanzan para el dedo.
5. Guardar con comentario: que el teclado no tape el renglón, y escribir en japonés.
6. Ir al inicio y volver en el juego, en un video y con el comentario abierto: sonido parado, imagen bien al volver. Después, forzar la detención desde segundo plano y volver a abrir.
7. Salir desde el menú y volver a abrir enseguida. Girar el teléfono 180 grados. Una llamada o bajar las notificaciones.
8. Con y sin `msgothic.ttc`: el cartel y el texto. En `xuse-rt.log` no tendría que haber avisos.
9. `render=gpu`: si abre, los filtros con tres dedos y a cuántos cuadros va.
