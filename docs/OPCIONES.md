# Opciones y menú contextual

El original usa cuadros de Windows. Acá los cuadros se leen del exe del usuario al arrancar (`src/exe_rec.c`: menú `0x65`, cuadros `0x8a 0xa0 0x8d 0xae 0xac 0x97`
y el marco `0xaa`) y se dibujan con la fuente del juego (`src/pant_opciones.c`, `src/pant_menu.c`): posiciones, rótulos, letras y ayuda son los suyos. Sin el exe
no hay de dónde sacarlos: `O` avisa y no abre nada, y el menú usa rótulos propios.

Vale al aceptar (`0x4822d0`), se guarda en `sistema.xrt` y sigue al reabrir. Cancelar deja todo como estaba (`0x482750`). Solo los volúmenes se escuchan mientras
se mueven (`0x482f40`). `sistema.xrt` tiene los valores de antes en el bloque `sOPT`, sin cambios, y los nuevos en `sOP2`: los archivos viejos abren acá y
los nuevos abren en las versiones viejas.

`make probar_opciones JUEGO=...` (parte de `make test` y `make asan`) toca cada control con el puntero en el programa entero y mira lo que cambia: la fuerza de lo
que sale por el mezclador, los píxeles, los cuadros que tarda, el cartel que aparece. Falla si un control que se puede tocar no está probado.

## Todos los controles

«Exe» es la variable que cambia; `bit n` es de `0x51ed1c`. Prueba: función de `tools/prueba_opciones.c`. Marcados con *: en el original existen con su código, pero están ocultos.

### 1. サウンド (`0x4830a0`)

| Control | Exe | Dónde se usa acá | Prueba y qué mira | Estado |
|---|---|---|---|---|
| `0x407` volumen de Windows | mezclador de Windows | nada | que no se pueda tocar | deshabilitado: es de Windows |
| `0x422` dispositivo | mezclador de Windows | nada | ídem | deshabilitado: es de Windows |
| `0x408` volumen del dispositivo | mezclador de Windows | nada | ídem | deshabilitado: es de Windows |
| `0x402` `0x403` `0x404` `0x405` volumen de BGM, efectos, voz y sistema | `0x51ed24` `28` `2c` `30` | `Mezcla.volumen` | `pagina1`: fuerza de la salida con 255, 100 y 0; en vivo; Cancelar | funciona |
| `0x423` `0x424` `0x425` `0x427` silenciar cada uno * | `0x51ed20` bits 0–3 | `Mezcla.mudo` | `pagina1`: silencio y vuelta | funciona |

### 2. 音声 (`0x483c60`)

| Control | Exe | Dónde se usa acá | Prueba y qué mira | Estado |
|---|---|---|---|---|
| `0x41c` la voz sigue al pasar el texto | `0x51ed5d` | `esperar_clic` (`ops_texto.c`) | `pagina2`: si suena después de avanzar | funciona |
| `0x419` voz al abrir una imagen de Extra | `0x51ed5b` | `PantExtra.auto_voz_cg` | `pagina2`: abre imágenes con voz y mira el canal | funciona |
| `0x461` `0x462` `0x459`–`0x460` `0x465`–`0x467` voz por personaje (13; números 0, 1, 3–13 de `0x4fae70`) | `0x51ed34` | `cfg.voces_mudas` (`0x4761a8`), historial (`0x41f080`) | `pagina2`: cada una apagada no suena y otra sí | funciona |

Los nombres salen del exe. El de quien todavía no habló en la partida se muestra como ？？？ (`0x51eb38`, `0x50bb40`), como en el original; también se prueba.

### 3. テキスト (`0x4831f0`)

| Control | Exe | Dónde se usa acá | Prueba y qué mira | Estado |
|---|---|---|---|---|
| `0x408` opacidad de la ventana | `0x51ed12` | `Ventana.bg_alfa`, carteles | `pagina3`: claridad de la ventana sobre blanco | funciona |
| `0x40a` velocidad del texto | `0x51ed38` | `Ventana.vel_ms` | `pagina3`: cuadros que tarda en escribir | funciona |
| `0x424` espera del automático, por texto | `0x51ed3c` | `s_listo`, `cfg.auto_base` | `pagina3`: cuadros hasta el texto siguiente | funciona |
| `0x485` espera del automático, por letra | `0x51ed68` | `s_listo` | ídem | funciona |
| `0x461` vista previa (`0x481d10`) | — | `pant_opciones.c` | `pagina3`: cuántos cuadrados en 50 cuadros | funciona |
| `0x413` suavizado de la letra | `0x51ed40` | `Ventana.calidad` | `pagina3`: tonos distintos en el texto | funciona |
| `0x415` sombra de la letra | `0x51ed41` | `Ventana.sombra` | `pagina3`: claridad del texto; el ya escrito cambia al aceptar | funciona |
| `0x416` `0x417` elegir corta skip / automático | `0x51ed42` `43` | `0x472bd0`, `0x472d10` | `pagina3`: si sigue solo después de elegir | funciona |
| `0x418` `0x419` el clic corta skip / automático | `0x51ed44` `45` | `0x476f50`, `cancelar_skip_auto` | `pagina3`: si sigue solo después del clic | funciona |
| `0x483` saltear también lo no leído | `0x51ed63` | `cfg.skip_no_leido` (`0x4761a8`) | `pagina3`: si el skip pasa por texto nuevo | funciona |

Al llegar a un texto nuevo un clic corta el skip aunque `0x418` esté apagado: el original tampoco mira la opción ahí (`0x475f40`).

### 4. マウス (`0x483fd0`)

| Control | Exe | Dónde se usa acá | Prueba y qué mira | Estado |
|---|---|---|---|---|
| `0x44b` la rueda avanza el texto | `0x51ed5a` | `cfg.rueda_avanza` | `pagina4`: si pasa al texto siguiente | funciona |
| `0x443` sensibilidad de la rueda | `0x51ed58` | `rueda_girar` (`0x405700`) | `pagina4`: marcas por paso, y que se olviden al segundo quieta | funciona |
| `0x41d` la rueda cierra el historial | `0x51ed59` | `PantHistorial.rueda_cierra` | `pagina4`: si se cierra al llegar abajo | funciona |

### 5. 確認メッセージ (`0x483e60`)

| Control | Exe | Dónde se usa acá | Prueba (`pagina5`) y qué mira | Estado |
|---|---|---|---|---|
| `0x47a` sobrescribir una partida | bit 1 | `pant_guardar.c` | si pregunta | funciona |
| `0x41a` cargar | bit 2 | `pant_guardar.c`, `pant_capitulos.c` | si pregunta o carga | funciona |
| `0x424` borrar | bit 6 | `pant_guardar.c` | si pregunta, y si el archivo sigue | funciona |
| `0x41f` cargar un autoguardado | bit 5 | `paso_menu` | si pregunta o carga | funciona |
| `0x425` capítulo nuevo con otros más adelante | bit 13 | `cb_cap_inicio` (`0x475460`) | si pregunta; las dos respuestas | funciona |
| `0x480` / `0x482` sobrescribir / pasar a otro, sin preguntar | `0x51ed62` | ídem | qué queda en el historial y qué pantalla se abre | funciona |
| `0x426` avisar lo que se hizo | bit 14 | ídem | si sale el aviso | funciona |
| `0x420` aceptar las opciones | bit 9 | `pant_opciones.c` | si pregunta | funciona |
| `0x421` descartar las opciones | bit 10 | `pant_opciones.c` | si pregunta | funciona |
| `0x479` aviso de texto no leído | bit 0 | `cb_no_leido` (`0x4761d6`) | si sale el cartel y se cierra | funciona |
| `0x422` volver al título | bit 7 | `paso_menu` | si pregunta; sí y no | funciona |
| `0x423` salir | bit 8 | `pedir_salir` (`0x405760`) | cerrar la ventana y el ítem del menú; sí y no | funciona |
| `0x41b` guardado rápido * | bit 3 | `tecla_rapida` (F5) | si pregunta y si el archivo está | funciona |
| `0x41e` carga rápida * | bit 4 | `tecla_rapida` (F9) | si pregunta o carga | funciona |

`0x480`, `0x482` y `0x426` se habilitan solo con `0x425` apagada (`0x483e10`). El original no tiene guardado rápido: nadie lee los bits 3 y 4; acá son de F5 y F9.

### 6. その他 (`0x4836a0`)

| Control | Exe | Dónde se usa acá | Prueba (`pagina6`) y qué mira | Estado |
|---|---|---|---|---|
| `0x45d`–`0x460` 15, 30, 60 cuadros por segundo o sin límite | `0x51ed11` (`0x4fb4e8`: 66, 33, 16, 1 ms) | `falta_cuadro` | tiempo de reloj de 10 esperas; con skip, ninguna | funciona |
| `0x405` `0x406` `0x407` menú abajo a la derecha, arriba a la izquierda, en el puntero | `0x51ed50` | `menu_abrir` | dónde se dibuja | funciona |
| `0x414` efectos de pantalla | `0x51ed14` | `cfg.efectos`, `fundir_pant` | si una pantalla abre de a poco o de golpe | funciona |
| `0x446` animaciones * | `0x51ed18` bit 2 | `cfg.partes` (`modulos.c`) | imágenes distintas en 60 cuadros de una escena que las tiene | funciona |
| `0x45c` imagen de la partida al guardar | `0x51ed5f` | `PantGuardar.mostrar_prev` | si se ve | funciona |
| `0x461` teclas en el menú | `0x51ed60` | `menu_abrir` | si se dibujan | funciona |
| `0x484` seguir sin el foco | `0x51ed64` | `vuelta` (`0x405760`) | si el texto se sigue escribiendo | funciona |
| `0x486` control de juego | `0x51ed6c` | `mando.c` (`0x4adb90`) | eventos simulados: si Enter avanza | funciona; sin probar con un control de verdad |
| `0x41b` elegir dónde se guarda la voz de sistema | `0x51ed5c` | `voz_sistema` (`0x45d320`) | la respuesta simulada del cuadro de carpeta | funciona; solo Windows tiene ese botón |

`0x446` se habilita con `0x414`. El control de juego se busca al arrancar: si se prende la opción, vale desde la próxima vez.
`0x41b` lo lee solo el botón que pone una voz como sonido de Windows (`programa/voces.c`): prendido, en vez de preguntar si seguir pide la carpeta; apagado, usa `Documentos`.

## El cuadro

- Árbol a la izquierda con el foco al abrir; Tab y Mayús+Tab recorren; flechas, RePág, AvPág, Inicio y Fin; Espacio marca; la letra subrayada va al control; Enter acepta y Esc cancela.
- Ayuda (`0x40d970`): a los 200 ms de dejar el puntero quieto y hasta 30 s. Los textos de `0x405` y `0x406` están cruzados en el exe y quedan así.
- デフォルト (`0x45e`) está oculto y sin código en el original; acá vuelve a los valores de `0x46d000` sin cerrar.

## Menú contextual (`0x408130`)

- Se abre con clic derecho o Espacio en el juego y en el título; en Extra, solo con Espacio (`0x45b5d0`). **O** abre las opciones en los tres.
- En el título quedan cancelar, los cuatro canales, opciones, pantalla y salir. Repitiendo una escena se van guardar, cargar y autoguardado, y el ítem del título pasa a ser el de volver a la lista. Los autoguardados que no hay no se muestran.
- Ocultar la ventana está gris si no hay ventana; los canales, si no hay sonido.

## Medido contra el original

`tools/comparar/guiones/opc_aviso.txt` compara el cartel de texto no leído: mismo cuadro, mismo fundido y mismo sonido, con 1 píxel de diferencia en el cartel. Los cuadros
de Windows y el menú detienen al original y no se pueden fotografiar: los guiones de `tools/comparar/guiones/solo_xuse_rt/` pasan por todos ellos solo en `xuse-rt`.
