# Motor Xuse: especificación del intérprete (Farthest2015.exe)

Base para completar las opcodes. Las direcciones son del exe; el pseudocódigo de cada función se lee en `~/src/xuse-re` con `./v DIRECCION`
(sale de `decomp2/`, con nombres, tipos y los mensajes de depuración del motor al lado). `docs/opcodes.md` lista usos y archivo fuente.
Lo marcado **(pendiente)** no está resuelto: hay que mirarlo en el exe, no suponerlo. Sin spoilers: nada de texto ni nombres.

## Verificado contra los datos

| Qué | Resultado |
|---|---|
| `0.cd` (etiquetas) y `1.cd` (variables) | todos los CRC bien, sin bytes sobrantes (`prueba_base.py`) |
| Destinos de salto de las tablas | 2.862 de 2.862 iguales a la base |
| Registros de texto | 46.578 de 46.578 se leen completos; ninguno trae ruby |
| Números de fondo, bustup, voz, SE y BGM | todos existen en los archivos (`verif_refs.py`) |
| Esqueleto: instrucciones implementadas, una por una | 80.269 ejecutadas, 0 fallas, con ASan/UBSan |

**Contra el original en marcha** (`tools/comparar`, 24-12-2026): el guion entero, instrucción por instrucción, con clic seguido, con pausas, con skip y con Ctrl; 0 diferencias en
valor devuelto, cuadros que tarda, PC, pila, skip/corte, transición viva, capas (id, imagen, x, y, orden, mezcla) y variables. Se vieron los 84 saltos condicionales por los dos lados
y las dos opciones de la elección. Cómo se graba y qué números da: `tools/comparar/README.md`.
No se compara todavía: sonido, cuánto tarda en escribirse el texto (se toma de la traza), los parámetros de los filtros y el automático encendido.
El dibujo se compara aparte, píxel por píxel, con las capas leídas del original: sección 4.

## 1. Archivos de CDFiles

- `NNNN.cd`: cantidades en +0x124, tabla en +0x130 con `{u32 escena, u32 etiqueta, u32 offset}`, código, pool.
- `0.cd`, etiquetas (`0x4bcbf0`). Cifrado: `k = 0x1b; d[i] ^= k; k = ((k ^ 0xa1) >> 1) + i`, en 8 bits.
  `u32 n, u32 offset[n], u16 crc`. En cada offset: `u32 m, u32 rel[m], u16 crc` y `m` registros
  `{u32 l, nombre[l], u32 offset, u32 orden, u32 id, i32 visitada, u16 crc}`. El id se puede repetir dentro de una escena:
  vale la primera etiqueta por orden de nombre (`0x4bd490`).
- `1.cd`, variables (`0x4bbb50`). XOR con `MD5("Farthest_vo_dl" + FF FF FF FF)`, clave de 16 bytes repetida.
  `"sVAR", u16 n, u16 crc` y `n` registros `{"eVAR", u16 id, u16 l, nombre[l], u16 crc}`. Bit 0x8000 del id: variable local
  (21 usadas, tope 150); sin él, global (4 usadas, tope 20).
- CRC-16/CCITT con inicial 0, guardado de modo que el total da 0 (`0x4a7be0`).

## 2. Cuadro y tareas

Bucle principal `0x406f30`: medir tiempo, leer entrada, `tareas_cuadro` (`0x409810`), presentar, dormir.
`dt` (`0x519098`) son los ms del cuadro anterior, con tope de 100. Duración mínima del cuadro según la opción `0x51ed11`:
66, 33, 16 o 1 ms; en skip o con Ctrl no duerme.

Todo es una tarea (`tarea_ctor` `0x4ac250`, 0x80 bytes): el guion, cada transición, la ventana de texto, los botones.
`tareas_actuar` (`0x409970`) las recorre por `orden` y llama a `accion`, que devuelve:

| valor | significado |
|---:|---|
| 2 | volver a llamarla en este mismo cuadro (más de 2.999 veces es error) |
| 0 | listo por este cuadro |
| 1 | salir del juego |
| otro | error fatal |

La tarea siguiente se lee **antes** de ejecutar la actual (`0x409986`): si el guion crea una tarea que queda justo detrás, arranca en el
cuadro siguiente. Un fundido de 500 ms a 16 ms por cuadro dura por eso un cuadro más. Medido en el original con todas las tareas a la vista: primero corre
el guion, después las capas (orden 10), y toda tarea creada en un cuadro corre recién en el siguiente (`Tarea.nueva`, `Capa.nueva`).

`accion_sig` (+0x18) es la continuación: el patrón `accion = accion_sig; accion_sig = 0` aparece en todos lados.
Banderas (+0x44): bit 0 viva, 1 visible, 2 suspendida, 5 y 6 **(pendiente)**, 7 tiene rectángulo anterior.
El dibujo (`0x409bd0`) recorre otra lista, por `orden_dibujo` (+0x30), cuyo byte alto es la capa de pantalla.

## 3. Intérprete

No hay `switch`: el handler de la op actual **es** la `accion` de la tarea del guion. `siguiente_op` (`0x4729c0`) avanza el
PC, guarda offset y línea en el estado y pone `accion = tabla_opcodes[op]` (`0x4fb270`). Un handler termina casi siempre con
`siguiente_op(tarea); return 2;`. Si devuelve 0 después de avanzar, la op siguiente corre recién en el próximo cuadro: **ese 0 importa**.

Instrucción: `{u16 op, i16 a, i32 b, u32 línea}`. Si `b` es un registro, está en `pool + b`, sin alinear.
Las estructuras `Estado`, `Tarea` y `Capa`, con el offset original de cada campo, están en `src/xuse.h`.

### Entrada (`input_actual` `0x52056c`, `input_flanco` `0x520570`)

| bit | tecla | bit | tecla | bit | tecla |
|---|---|---|---|---|---|
| 0x1 | clic izq. | 0x200 | Alt | 0x40000 | A |
| 0x2 | clic der. | 0x400 | Inicio | 0x80000 | Retroceso, D |
| 0x4 | clic medio | 0x800 | Fin | 0x100000 | O |
| 0x8 / 0x10 | arriba / abajo | 0x1000 | Tab | 0x200000 | X |
| 0x20 / 0x40 | izq. / der. | 0x2000 | Espacio | 0x400000 | C |
| 0x80 / 0x100 | RePág / AvPág | 0x4000 / 0x8000 | Enter / Esc | 0x2000000 | Shift |
| | | 0x10000 / 0x20000 | Ctrl / S | 0x4000000, 0x8000000, 0x10000000 | B, N, V |

- `corta` (`0x470450`): rueda (si la opción está activa), Ctrl apretado o flanco de `0x20ee007`.
- `avanza` (`0x4704f0`): Ctrl, flanco de `0x4001`, skip activo o rueda hacia abajo (si la opción está activa).
- `cancelar_skip_auto` (`0x470490`): con `corta`, apaga skip y auto. Los dos miran la misma opción, `0x51ed45`.
- `trans_saltada` (`0x51f82e`): el jugador cortó una transición; anula las siguientes hasta el próximo texto o espera.

## 4. Imágenes y capas

Número de imagen = `banco * 10.000.000 + índice` (`0x40dca0`): 1 = `bg%04d.004` (índice>>6, &63), 2 = `bu%04d.004`
(índice>>7, &127), 4 = `env.arc`, 0 y 6 = superficie vacía, 3 = error, 5 = `0x40db80` **(pendiente)**; negativo = pantalla entera (filtros).

Cada capa es un AdvObject (`0x4109a0`, 0x234 bytes) con id fijo: fondos 1–10, bustups 11–110 (slot + 10), filtros 111–120,
ambiente 121–130. La op `7a` acepta cualquier id (clase 0 = directo; el guion usa el 1000): es una lista, no una tabla. En `src/capas.c`,
usar `capa_ver`, `capa_tomar` y `capa_quitar`. Una partida nueva empieza con la capa 1 en la imagen 60000000 (`0x421e90(0)`).
Campos: +0x17c id, +0x180 banderas (0x30 = mezcla), +0x184/+0x188 x/y, +0x194 orden (24 bits), +0x1a0 imagen,
+0x1a8/+0x1ac escala en %, +0x1b0 ángulo en décimas de grado, +0x1b2 peso 0–256, +0x1b4 modo de mezcla.
La posición en pantalla es x/y menos el ancla y menos el corrimiento +0x18c/+0x190 (`0x40f2b0`). El ancla (`0x40f220`) son los bits 0–3 de
+0x180: 1 centro, 2 derecha; 4 medio, 8 abajo. Fondo 0, bustup 5.

### Dibujo (`src/dibujo.c`, `lienzo.c`, `filtro.c`)

Todo se compone por CPU en 800x600x32, de atrás para adelante por `orden_dibujo`. Se usan las rutinas MMX (`0x404110`, tabla `0x518308`):
0 normal `d + ((s-d)·a >> 8)` por canal, 1 suma, 2 multiplicar, 3 pantalla, 4 suma con signo, 5 copia (ignora el peso), 6 disolver.
Hechas: 0, 1, 2, 3 (pantalla, `0x426da0`: `~(~s·~d >> 8)`, la usan las fichas de Guardar/Cargar) y 5. Con alfa en la imagen, `a = peso·alfa >> 8`. Si el destino también tiene alfa hay una división entera (`0x4228e0`).

Filtros (op `70`, tipo + 99 = módulo): 1 suavizado, 2 negativo, 3 tono/saturación, 4 brillo, 5 grises, 6 monocromo (paleta de `pal.arc`),
7 rotar, 8 color liso, 9 brillo invertido, 10 destello, 11 mosaico, 12 zigzag, 13 reemplazo. Se aplican sobre lo ya compuesto; con peso < 256 o
mezcla distinta de 0 el resultado se funde con lo de abajo. Con mezcla 5 el peso no cuenta.

Comparado con `comparar_fotos` (4.108 cuadros, 2026-12-23): 3.815 con algo a la vista, 0 píxeles distintos. La parte tapada por texto y botones no
se cuenta: se ve el 61,6 % de la pantalla. Cubre fondos, bustups, CrossFade y los filtros 1, 3, 4, 5, 6, 8 y 9.
A igual `orden_dibujo` va encima la capa creada o reusada más tarde (`0x4a7850`, `0x40a530`): `Capa.sec`, que pone `capa_tomar`; al reusar una capa sin
tomarla de nuevo hay que llamar a `capa_al_frente`.
Con nuestro intérprete y `pantalla.c` (`comparar_traza -f`): 4.529 cuadros, 4.287 iguales y 5 distintos. Esos 5 son un resto del original: una línea de
texto que se sale de la caja (y > 190) queda en pantalla al ocultarla, hasta que cambia el fondo.

**Transiciones** (`src/trans.c`, tipos de la op 0x76, `0x449df0`): 0–3 Wave, 4 Dot4x4, 5–8 SoftEdgeWipe, 9 CrossFade, 10–17 SlideIn, 18–25 SlideOut,
26 Dissolve, 27 Mosaic, 28–31 BoxRolling, 32–35 RollFlip, 36 SmoothCrossFade, 37–40 Zoom, 41–44 Scroll, 45–47 MeltDown, 48 TvPowerSwitch: están todas.
RollFlip, Zoom, BoxRolling y la 48 usan `src/escala.c` (`0x428df0`). Comparados todos los tipos que usa el guion, 0 píxeles distintos: 1.219 cuadros de los
20 primeros y 987 de los 13 últimos (4–8, 27, 29–31, 36, 46–48). Los que el guion no usa (11, 13–15, 17–19, 21–23, 25, 28, 41, 43, 45) comparten código, pero
no se compararon. Tampoco el giro de `sup_escalar` (siempre 0 en transiciones), su mezcla con alfa, la tercera línea que estira BoxRolling ni que Dot4x4
vaya siempre encima (`0x443460`): sacarlos no cambia ningún cuadro grabado.
- **Duración** (`src/trans_tiempo.h`, compartido por `ops_imagen.c` y `pantalla.c`): SoftEdgeWipe dura más que los ms pedidos (hasta que sale el borde de 64),
  SmoothCrossFade son tres tramos de ms/3 y la 48 dura siempre 700 ms. `Salida.trans_nivel` no pasa los ms: `pantalla.c` cuenta los pasos con `Motor.dt`.
- **Claves** (`0x41e5a0`): en una secuencia de tiempos absolutos la primera clave empieza en 0 aunque diga 1; el largo de la segunda es su propio valor.
- MeltDown usa `rand()` y el original nunca llama a `srand`. Al grabar, el gancho le da una serie propia (`gancho_azar`), igual a `Pantalla.azar`; en una
  partida real la serie depende de qué más pidió números antes, así que las columnas no tienen por qué coincidir.
- SmoothCrossFade guarda la pantalla nueva del primer cuadro: ese cuadro hay que componerlo aunque no se muestre (`pantalla_hace_falta`).

**Sin comprobar** en `pantalla.c`: la capa de pantalla 0x4000000 (anularla no cambia ningún cuadro grabado) y que el primer cuadro de la transición solo
capture (la falla que se probó no cambiaba el resultado, así que no dice nada). Tampoco se compara lo que tapan el texto, la interfaz y los módulos sin hacer:
se vio cerca del 60–65 % de los píxeles.
Pendiente: texto e interfaz. Filtros 7, 10 y 11: el guion no los usa.

### Módulos de capa (`src/modulos.c`, `efectos.c`, `pantalla.c`)

Cada capa tiene módulos indexados por número (`0x4110e0` los crea por tipo). Los que hacen algo en el tiempo avanzan con la tarea de su capa (`0x40ea90`):

| tipo | clase | uso |
|---:|---|---|
| 1 | PresetModule `0x50581c` | aplica el conjunto de filtros que armó la op `88`; lo pone la op `90` |
| 100–112 | filtros 1–13 | op `70` |
| 0x6b | color liso | fondo de color (`0x412fe0`) |
| 0x72 | ruido | ambiente 2: `rand()` por cuadro recalculado, cambia cada `intervalo` ms |
| 0x73 | desplazar por mapa | ambiente 4; el mismo núcleo que el filtro 13 (`0x43d9d0`) |
| 0x74 | temblor | ambiente 5: seno, o con la bandera 1 los 7 puntos de `0x501300` |
| 0x76 | movimiento por claves | op `86` |
| 0x77 | partes animadas (`.ap`) | op `8b`, 85 usos |

- Si la capa tiene imagen, los módulos trabajan sobre una copia de ella (`0x40ebf0`). En una capa de pantalla entera trabajan sobre lo ya compuesto y dibuja
  **solo el primero** (`0x40ed5a`); de un conjunto de la op `88` también se aplica solo el primero (`0x410520`).
- El vector de desplazar y del zigzag es (0, r) girado `ang` décimas de grado (`0x41a39f`): x = -r·sen, y = r·cos.
- Un efecto de ambiente reusado con el mismo tipo conserva la fase (`0x412ec0`). Al terminar su tiempo desaparece solo si lo piden sus banderas.
- **Orden de dibujo**: una capa nueva queda arriba de las de igual orden después de su primer dibujo, aunque en ese cuadro otra haya pasado al frente (medido
  en 7:3118; `Capa.recien`). El original no recompone la pantalla mientras nada cambia, así que ahí el orden nuevo se ve hasta 5 cuadros más tarde que acá.

Comparado con `comparar_traza -f` en 149 grabaciones con módulos, casi todas con fondo real debajo: 19.473 cuadros, 3 distintos.
Uno es texto viejo que el original deja un cuadro y dos son el caso del orden de recién. El orden de las capas coincide en todas.
Con fallas metidas a propósito, cada parte de los módulos las detecta, salvo donde el guion no llega (ver abajo).

**Sin usos en el guion**, así que escrito o no, nadie lo comprobó: ambiente 1 y 3, filtros 7, 10 y 11, bancos 4 y 5, repetición del movimiento (modos 1 y 2),
dos filtros en un mismo conjunto, dos módulos en una capa de pantalla entera y temblor encadenado.

## 5. Sonido

`0x47aab0(ms, canal, n, tocar, repetir)`. Canales: 0 BGM `bm0000.bin`, 1 SE `k%04d.bin`, 2 voz `bv%04d.xsa`, 3 voz de CG `cgv.bin`.
`n` empieza en 1. En SE y voz, archivo = (n-1)>>8 y entrada = (n-1)&255. `n = 0` al parar significa todo el canal.
Estado del canal (`0x47abb0`): 1 = quieto, 2 = suena, 3 = **(pendiente)**; el texto trata 2 y 3 igual.

Mezclador en `src/mezcla.c`, sin SDL (`tools/prueba_mezcla.c`):
- Tabla de los BIN: `{u32 tamaño, u32 offset, u32 inicio del bucle, u32 muestras}`. Las muestras son 0 en todos y se calculan al abrir (`0x4ae5a0`). 20 de los 23 BGM
  tienen inicio de bucle; SE y voz, ninguno. Al terminar vuelve a esa muestra (`0x4ae850`).
- El búfer se crea siempre a 44.100 Hz, sea cual sea el Ogg: los 2 SE que tienen otra frecuencia suenan más agudo o más grave, igual que en el original.
- Volumen (`0x47e300`): `v = opción (0–255) · nivel (0–0x100) >> 8`, atenuación `4000·log10(v/255)` centésimas de dB, o sea ganancia `(v/255)²`. Por defecto (`0x46d000`)
  BGM y SE 0x99, voz 0xff; la voz de CG usa la opción de la voz (`0x47f8b0`). Los bits 0–2 de `0x51ed20` prendidos quieren decir que ese canal suena.
- Fundido (`0x47fce0`, `0x480f50`): `desde + ((t << 8) / ms · (hasta - desde) >> 8)`, siempre desde el nivel que tiene. Al llegar a 0 para el sonido.
- Tocar algo que ya suena no lo reinicia: solo sube el nivel. Si cambia "repetir" empieza de nuevo, pero conserva la repetición que tenía (`0x47ffd9`).
- Espera del modo auto (`0x4770bc`): `bytes / 2 · 0x51ed68 (50) + 0x51ed3c (2500)` ms, y además que calle la voz (`0x40aae0`). Los bytes son solo los de la última línea
  de la página (el bucle arranca en el índice `+0x34`). Al prenderlo (`0x4a45b0`) son los 2500 solos. Con salto o auto prendido, el clic los corta y no pasa la página (`0x4a5230`).
- Guardar, cargar e historial por tecla solo se atienden mientras un texto espera (máscara `0x4a5370(0x1ff)`, `0x476780` y `0x476d20`); en `0x62`, `0x68` y `0x69` no (`0x183`).
- Elección (`0x62`): la ventana se esconde y las barras quedan (`0x470200`). Mientras se elige andan `O`, el menú, `S`, `A`, los botones de la barra y esconder (`Esc`), que vuelve al soltar el clic (`0x520578`, `0x407760`): `guiones/g_eleccion2.txt`.

Comprobado: los 23 BGM, 3.591 s, iguales muestra por muestra al Ogg con el bucle empalmado. **No** se comparó con el sonido grabado del original.

## 6. Las 20 más usadas (94,4 % de las instrucciones)

Implementadas en `src/ops_*.c`. Devuelven 2 salvo que se diga otra cosa.

**Flujo, variables y progreso** (`src/ops_flujo.c`)
- `00` / `67` nop (`0x473d20`): avanza una instrucción y devuelve **0**.
- `01` asignar (`0x473de0`): `var[a] = b` (i32; `variable_puntero` `0x473cb0`: bit `0x8000` local, sin él global). Devuelve 2.
- `02` sumar (`0x473e10`): `var[a] += b` (i32). Devuelve 2.
- `08` copiar (`0x473f20`): `var[a] = var[(u16)b]`. Devuelve 2.
- `0d` AND (`0x4740d0`): `var[a] &= var[(u16)b]`. Devuelve 2.
- `10` etiqueta (`0x473d30`): b = id. Marca la etiqueta como vista si `visitada != -1`. Devuelve 2.
- `15` saltar (`0x4742c0`): a = índice de la tabla. El destino sale de la base de etiquetas, no del offset de la tabla. Devuelve 2.
- `16` / `17` / `1a` saltos condicionales (`0x474400`, `0x474460`, `0x474580` -> `0x474340`): a = índice de la tabla; registro `{u32 var_id, i32 valor}` (8 bytes). Comparan `==`, `!=` y `<=` (con signo). Resuelven el destino en ambos casos y **siempre devuelven 0**.
- `22` llamar (`0x474940`): a = índice. Apila escena y offset **del propio 0x22**; tope 20. Devuelve 2.
- `23` retornar (`0x475230`): desapila, vuelve al 0x22 y avanza una. Devuelve 2.
- `30` salto calculado (`0x4751f0` -> `0x474ff0`): registro `{u32 var_id, i32 n, u32 dest[n]}` (`n >= 2`). Si `1 <= *var < n` usa `dest[*var - 1]`; si está fuera de rango usa la última entrada `dest[n - 1]`. Devuelve 2.
- `93` memoria (`0x478830`): prende el bit b (< 600) de `0x51eaa0`, "memoria" vista. Devuelve 2.
- `99` bandera extra (`0x478b00`): prende el bit `a & 31` en `0x51eb3c`. Devuelve 2.
- `9d` CG vista (`0x478b30`): si `b != 0`, prende el bit `b - 1` en `0x51ea18` (`cg_vista`). Devuelve 2.

**Texto y subescenas** (`src/ops_texto.c`; registro de texto: `{u32 voz, u32 tam, tam bytes}`; con el bit 1 de a, después va un bloque de ruby)
- Los `tam` bytes son `{u32 índice, u32 n, n × {u32 largo, bytes ^ 0x53}}`. El índice sirve para "ya leído".
- Bits de a: 0 = la cadena 0 es el **nombre del personaje**; 1 = trae bloque de ruby; 4 siempre prendido **(pendiente)**.
- `3b` etiqueta de estado (`0x478650`): a = largo (tope `0x22`), b = offset del pool. Copia la cadena a `Estado+0x04` (terminada en NUL). Devuelve 2.
- `40` / `41` (`0x4771c0`, mismo handler; 41 es con voz): si hay voz nueva, corta la anterior en 400 ms; en la misma pasada
  arma el texto (`0x475f40`), espera la escritura (`0x476f50`) y el clic de página (`0x476d20`).
- El modo de la ventana decide quién espera. Lo fija `4c`: 0 = espera el propio texto y `52`/`53` **no hacen nada**;
  1 = el texto sigue de largo, no muestra nombre, y esperan `52`/`53`. Con 2 mandan los bits 5 y 6, que `4c` no puede prender (guarda solo 4 bits).
- Voz: personaje = (voz-1)/100000, con su propio silencio en las opciones (`0x51ed34`); número = (voz-1) % 100000 + 1.
- En skip o con Ctrl no suena voz. El skip se corta al llegar a un texto no leído, salvo la opción `0x51ed63`.
- `52` / `53` (`0x476a80`): espera de fin de línea / de página. b = índice de leído, a = ventana de texto.
- `43` (`0x4772a0`): cierra la ventana. Devuelve 0 si b ≠ 0, si no 2.
- `44` ruby (`0x495c10` -> `0x494a60` / `0x494b10`): registro `{u16 fila, u16 col, u16 largo, u16 modo, u32 extra}` (12 bytes) y si `largo != 0`, `{u32 tam, u8 texto[tam]}`. Ajusta fila/columna 1-based relativas al cursor (`+0x34/+0x36`) y acota `modo` a 0–3. Devuelve 2.
- `46` hipervínculo (`0x477460` -> `0x492f00`): registro `{u16 fila, u16 col, u16 largo, u32 var_id, i32 índice_tabla, u32 extra}` (18 bytes). Valida el destino en la tabla y la base de etiquetas y registra el enlace en `Estado.texto`. Devuelve 2.
  Está activo si su variable no es 0 y su destino no es una página ya abierta (`0x464870`: el padre anota escena y etiqueta del enlace seguido en `+0x632`/`+0x63e`, `0x467740`); si no, es texto común.
  Mientras el **último** texto mostrado traiga un enlace activo (`0x4a2180` -> `0x48f7e0`; los de textos anteriores de la página no cuentan): al mostrarlo se apagan skip y automático
  (`0x46d200`, según `0x51ed42` y `0x51ed43`), Ctrl mantenido no pasa la espera (`0x475d50`; un clic, Enter o volver a apretar Ctrl, sí) y al avanzar se autoguarda (`0x467c60(4)`).
- `47` volver de subescena (`0x4776c0` -> `0x46f570(1, 0)` + `0x467560`): si `0x51ed42`/`0x51ed43` están activas (por defecto `true`, `0x46d000`) apaga skip/auto; falla si profundidad (`0x519588`) == 0; si no, limpia ventanas, capas y texto (`0x46f570(1, 0)`), corta voz y el sonido de la subescena, desapila el `Estado` padre, pone `dt = 0` (`0x519098`), espera `0x51ed7c` (100 ms, `0x477680` devuelve 0) y restaura escena/PC y los sonidos en bucle del padre (`0x46eda0` -> `0x46e6f0` + `0x47d2b0`, devuelve 2). No mata la transición activa. El handler inicial devuelve 2. La apertura vive en `subescena_abrir` (`0x470cc0` -> `0x470990`, copia entera de `Estado`, tope 10).
- Cursor del texto (`Estado.texto +0x34` fila, `+0x36` columna): se actualiza en `0x475f40` (`0x4b97b0` + `0x487b50`, contando caracteres CP932 con `0x4b9390`; en modo 1 queda fijado con `0x487bc0`), `0x52` (`0x476780`) agrega una línea vacía al cursor y lo fija, y vuelve a 0 al pasar de página (`0x476d20` -> `0x46f4b0` -> `0x4870c0`) o al limpiar todo (`0x46f570`).
- `48` fijar raíz (`0x477900` -> `0x467670` -> `0x463d50`): si profundidad > 0, descarta los estados padres y deja el actual en nivel 0. Devuelve 2.
- `49` (`0x477990`): `{u16 fila, u16 columna, u16 largo, u16 tamaño, u32 color, u32 color2}`. Fila y columna desde 1, relativas
  al cursor (+0x34, +0x36). Colores 0xFF000000–0xFF000002 = valores especiales (ninguno, por defecto, parámetro). Devuelve 2.
- `4a` fuente por defecto (`0x477af0`): registro `{u16 tam_cod, u32 color1, u32 color2}` (10 bytes). Decodifica tamaño (`0x491d80`, tabla `0x4fa850` = `{0, 25..175}`) si queda en 10–1000 (`Estado+0x58`), y colores (`0x491e30`) a `Estado+0x5c/+0x60/+0x64`. Devuelve 2.
- `4e` sangría (`0x494750` -> `0x494700`): sin pool; `b = {u16 fila, u16 col}` (1-based, relativas al cursor). Devuelve 2.
- `4f` aspecto de ventana (`0x477be0` -> `0x467b40`): sin pool; `b` = id de aspecto en `Estado.texto+0x30`. Devuelve 2.
- `50` posición de ventana (`0x477c90`): sin pool; `b = {i16 x, i16 y}` en `Estado.texto+0x20/+0x24`. Devuelve 2.

**Imagen**
- `54` fondo (`0x422380`): borra los fondos 1–10. b = índice + 1 (0 = solo borrar), va al id 1 y se marca como CG vista.
  a = 1–3 agrega en el id 2 la imagen de fondo a + 4, con orden 1.
- `8e` bustups (`0x4347b0`): a = cantidad de registros de 0x2c bytes
  `{u16 flags, u16 slot 1–100, u16 imagen, u16 orden, i16 x, i16 y, char módulo[32]}`. Flags: bit 0 poner (si no, quitar),
  bit 1 sin fundido, bit 2 conservar el objeto. `módulo` siempre está vacío y lo que sigue a su NUL es basura.
  Si algún registro no tiene el bit 1, y no hay transición, skip ni corte: crea un CrossFade de 500 ms, devuelve **0** para capturar
  la pantalla vieja, aplica los sprites en el cuadro siguiente y espera el final. Si no, los aplica en el acto.
- `8f` borrar bustups (`0x434900` -> `0x434460`): cancela skip/auto con input y quita todos los bustups (capas 11–110). Devuelve 2.
- `90` (`0x434960`): `{u16 slot, u32 orden, u32 n}`. Le aplica al bustup el conjunto de filtros n - 1 de la op `88`; n = 0 lo quita.
- `70` filtro (`0x415a30`): `{u32 id 0–10, u8 mezcla, u24 orden, u32 tipo 0–13, u8, u8, u16, parámetros}`. id 0 borra todos;
  tipo 0 borra ese. Los parámetros se convierten con la tabla `0x5013e4` (una función por tipo; ocupan de 0 a 28 bytes).
- `76` transición (`0x449df0`): `{u32 ms, u32 flags, u8 capa, u24 orden}`, a = tipo. Mata la transición activa. flags bit 0
  oculta la ventana; bit 0 o 1 quita los bustups. Solo se crea si los efectos están activos y no hay skip ni corte. Siempre devuelve **0**.
- `71` (`0x449d40`): espera el fin de la transición; si el jugador corta, la mata y prende `trans_saltada`. Al terminar devuelve **0**.

| tipo de `76` | clase | función | tipo | clase | función |
|---|---|---|---|---|---|
| 00–03 | Wave | 448fd0 | 1c–1f | BoxRolling | 4427a0 |
| 04 | Dot4x4 | 443460 | 20–23 | RollFlip | 4465f0 |
| 05–08 | SoftEdgeWipe | 4481e0 | 24 | SmoothCrossFade | 447760 |
| 09 | CrossFade (3.368 de 3.670 usos) | 442c70 | 25–28 | Zoom | 449800 |
| 0a–19 | Slide | 446f10, 447120 | 29–2c | Scroll | 446be0 |
| 1a | Dissolve | 442f30 | 2d–2f | MeltDown | 445e50 |
| 1b | Mosaic | 446160 | 30 | TvPowerSwitch | 448960 |

CrossFade: ms entre 1 y 30.000; nivel = t·256/ms; la imagen vieja se dibuja encima con peso 256 - nivel. Pierde un cuadro antes de
empezar (`0x40aac0`).

**Capas y efectos** (`src/ops_capas.c`). Todas devuelven 2 salvo las esperas. La mayoría empieza con `{u8 clase, u32 n}`, que da el id: clase 0 y 1 directo,
2 = +10, 3 = +0x6e, 4 = +0x78.
- `7a` crear o reusar (`0x414590`): `{clase, n, u8 banda, u32 orden, i16 x, y, u16 w, h, u8 mezcla, u16 peso, u8 visible}`. Al reusar quedan escala, giro y ancla.
- `7b` borrar (`0x414820`). Una propiedad cada una: `7c` visible, `7d` ancla, `7f` lugar, `80` escala, `82` peso, `83` mezcla, `84` imagen `{.., u8 banco, u32 n, u8 cuadro}`.
- `86` mover (`0x413540`): `{.., u32 modo, u32 banderas, claves}`; las banderas dicen qué campos trae cada clave (`0x501380`). `87` espera a que termine.
- `88` conjunto de filtros (`0x415b50`): `{u32 conjunto, filtro, orden, tipo; u16 mezcla, peso; parámetros}`. Conjunto 0 borra todos, filtro 0 borra ese conjunto.
- `8b` partes animadas, con el nombre del `.ap` (32 bytes). `8a` espera a que termine un módulo.
- `8c` ambiente (`0x4153c0`): `{u32 n, u8 banda, u24 orden, u32 tipo, parámetros}`. n = 0 borra todos, tipo 0 borra ese. `8d` (`0x4155c0`) lo espera.

**Fondos sueltos y efectos de pantalla entera** (`src/ops_efectos.c`; el dibujo, en `pantalla.c`)
- `55` fondo n (`0x422440`): `{u8 n 1–10, u8 banda, u32 orden, u32 imagen + 1, u8 marcar}`. n = 0 borra todos, imagen 0 borra ese. Devuelve 2.
- `56` fondo de color (`0x4224a0`): `{u8 n, u8 banda, u32 orden, u32 color}`, rojo en el byte bajo. Devuelve 2.
- `6d` sacudida (`0x442000`): `{u32 velocidad, x, y}`. Cuatro puntos de `0x500b30` a pleno y después baja a velocidad/4 por segundo (mínimo 50).
- `6e` destello (`0x441550`): b = color; 100 ms a medio peso, sumado. Es la única que no mira la opción de efectos, y la única espera que no corta skip ni auto.
- `6f` golpe (`0x441a00`): `{u32 ms, i32 tipo 0–8}`, tabla `0x500b68`. Agranda una copia de la pantalla según medio seno y vuelve.
- `72` / `74` cerrar en negro / en blanco (`0x44a2f0`): b = ms. Avanza el PC enseguida y deja la op siguiente en `accion_sig`; al terminar (`0x44a1f0`) oculta la
  ventana, borra todas las capas y los conjuntos, y pone el fondo 1 de ese color. b >> 16 elige un cierre por brillo que el guion no usa: da error.
- `77` transición por máscara (`0x444090`): `{u32 máscara, i32 borde, u32 ms, u32 flags, u8 capa, u24 orden}`. Como la `76`, pero la vieja se va según el gris de la
  máscara. La mezcla es otra rutina (`0x4296b0`), que redondea distinto de la normal. Máscara 0 y |borde| < 2 no se usan: dan error.
- `6d`, `6e`, `6f`, `72`, `74` y `77` devuelven 0. Si no hay efectos, o hay skip o corte, avanzan sin crear nada (las `72` y `74` igual cierran).

Comparado en otras 64 grabaciones (7.292 cuadros, 2 distintos: la pantalla de menú que quedaba de antes de grabar, en 6:17, y el caso del orden en 7:3121).
Con 21 fallas metidas a propósito se detectan 19. Las otras dos: con los bordes del guion (-80, -30, 10 y 30) la máscara nunca da alfa 1, así que ahí no hay
diferencia posible; y nunca coincide el orden de dibujo de un efecto con el de una capa, así que quién va encima en ese caso queda **sin comprobar**.

**Sonido** (`src/ops_sonido.c`)
- `57` BGM (`0x473530`): a = fundido en ms (tope 30.000), b = tema. Se repite. `58` (`0x4735a0`): lo para; b = 0, todo el canal.
- `59` cruce de BGM (`0x473610`): registro `{i32 ms, u16 viejo, u16 nuevo}` (8 bytes). Tope 30.000 ms (0 en skip, Ctrl o `ms < 1`). Arranca `nuevo` (con repetición) y apaga `viejo` (si `viejo == 0`, apaga 1–23 salvo `nuevo`). Devuelve 2.
- `5a` SE (`0x4736f0`): `{u32 ms, u8 repetir, u32 n}`, sin alinear (9 bytes). En skip solo arrancan los que se repiten.
- `5b` (`0x4737a0`): para el SE b con fundido a.
- En skip o con Ctrl los fundidos de `57`, `58`, `59` y `5a` pasan a 0; el de `5b` no.

**Capítulos, esperas e interfaz** (`src/ops_sistema.c`)
- `36` iniciar capítulo (`0x475460` -> `0x4753b0`): registro `{u32 id_etiq, u32 ord_etiq}` (8 bytes). Busca por id (`0x4bd490`) y por orden (`0x4bd400`). En `modo_juego` 1 o 2 solo avanza (devuelve 2). En modo normal exige `cap_id == -1`, marca `etiqueta_vista`, fija `cap_id = ord_etiq`, avanza PC en `accion_sig` y devuelve 2; la continuación `0x4753b0` guarda el punto de historial y devuelve **0**.
- `37` terminar capítulo (`0x475780`): registro `{u32 id_etiq, u32 ord_etiq}` (8 bytes). En modo normal exige `cap_id != -1`, lo limpia a `-1`, marca `etiqueta_vista` y salta al destino de `ord_etiq` (`0x4bd400`). Devuelve 2.
- `38` limpiar capítulo (`0x475970`): registro `{u32 id_etiq, u32 ord_etiq}` (8 bytes). Limpia el capítulo activo (`cap_id = -1`) y marca `etiqueta_vista`. Devuelve 2.
- `39` borrar historial de capítulos (`0x475af0`): sin argumentos. En modo normal exige `cap_id == -1` y limpia la lista de historial (`0x464a40`). Devuelve 2.
- `62` selección (`0x472d10` -> `0x472ba0` -> `0x472bd0`): a = cantidad de opciones (1–5), b = pool con `a × {u32 largo, bytes ^ 0x53}`. Oculta la ventana (`0x470200`), apaga skip/auto si `0x51ed42`/`0x51ed43`, limpia `trans_saltada`, abre la pantalla de selección (`0x47a960`) y devuelve **0**. Al elegirse (`0x4793b0`), apaga skip/auto si `0x51ed42`/`0x51ed43`, guarda el índice 1-based en la variable `"rv"` (`0x8000`, `vars_local[0]`) y avanza (devuelve **0**).
- `66` esperar tiempo (`0x475cd0` -> `0x475bf0`): sin pool; `b = {u16 ms, u16 cortable}`. El inicio devuelve 2; cada cuadro (`0x475bf0`) cancela skip/auto con input, descuenta `dt`, corta si `cortable != 0` y hay corte o `trans_saltada` (prendiendo `trans_saltada` si fue corte), y avanza al llegar a 0; siempre devuelve **0**.
- `68` esperar clic (`0x4784b0` -> `0x478370` -> `0x4783a0`): sin pool; si `b == 0` apaga skip y auto; limpia `trans_saltada` y devuelve 2. Pasa por `0x478370` (devuelve **0**) y en `0x4783a0` avanza con entrada de avance, skip o auto (salvo Ctrl mantenido sin flanco cuando `b == 0`); devuelve **0**.
- `69` esperar fin de SE (`0x473940` -> `0x473810`): sin pool; oculta la ventana, limpia `trans_saltada` y devuelve 2. En `0x473810`, si el canal SE (`0x47abb0`) dejó de sonar avanza; si sigue sonando y hay skip o corte lo detiene (`0x46e3f0`); devuelve **0**.
- `91` créditos (`0x4788d0` -> `0x454a60` -> `0x4788a0`): `b` = índice de staff roll (0 o 1). Limpia `trans_saltada`, llama `0x46f570(1, 1)` (oculta ventanas, borra capas/conjuntos y corta todo el sonido), cede a `0x454a60` y devuelve **0**; al terminar avanza y devuelve 2.
- `94` fin de modo extra (`0x4789a0`): en `modo_juego == 0` solo avanza (devuelve 2); en modo 1 o 2 pasa a `0x46f150` / `0x46f320` (`0x46f570(1, 1)` + pantalla extra `0x450720`) y devuelve 2.
- `96` fin del juego (`0x478330` -> `0x45b6f0` -> `0x45b690`): apaga skip/auto, llama `0x46f570(1, 1)` y pasa a `0x45b6f0` (devuelve 2), que pasa a la pantalla de título `0x45b690` (devuelve 2).
- `97` video (`0x478ab0` -> `0x409090` -> `0x408ed0` -> `0x478a80`): sin pool; `b = {u16 id, u16 cortable}` (`mv%04u.bin`). Llama `0x46f570(1, 1)`, limpia `trans_saltada`/skip/auto, arranca el video y devuelve 2; al terminar avanza y devuelve 2.

Además están `4c` (modo de texto, arriba) y `4d` (estilo de revelado de texto en +0x1c: 0 normal carácter por carácter, 1 instantáneo, 2 simultáneo en todas las líneas; `0x486540`).

## 7. Lo que se sabe del resto

Las 82 opcodes usadas por el guion están implementadas. Las entradas de `ops_tabla.c` que siguen en `NULL` corresponden a opcodes que el motor define en `0x4fb270` pero el guion de 最果てのイマ COMPLETE nunca usa (0 ocurrencias).

## 8. Letras y armado de texto (`src/letra.c`, `src/texto.c`)

- **Tabla de fuentes** (`0x4fa870`, `0x488040`): solo dos fuentes registradas en el juego: id `0` (`MS Gothic`, cara 0 de `msgothic.ttc`) e id `1` (`MS PGothic`, cara 1). El archivo de fuente se configura por ruta (no se copia al repo); FreeType es opcional (`FREETYPE=0` compila con métricas de respaldo).
- **Rasterizado de glifos** (`0x49c5d0` modos 0–3, `0x49c8f0` + `0x49c420` modos 4–6; configuración inicial `0x51ed40 = 6` en `0x46d000`):
  - Modo 6 escala la matriz `MAT2` por 2×, obtiene `GGO_GRAY8_BITMAP` (`0..64` con `(v * 65) >> 8`), reduce 2×2 → 1×1 (`0x49c420`, `(a+b+c+d) >> 2` y bordes impares `>> 1` / `>> 2`), y expande a `0..255` con `(q * 0xff) >> 6`.
  - Con FreeType y `msgothic.ttc` (`FT_LOAD_NO_BITMAP`): para peso `< 550` (400) la caja 2× sale de coordenadas pares (1× escalada por 2×); para peso `>= 550` (600, seminegrita) aplica `FT_Outline_Embolden` con fuerza `FT_MulFix(upem, y_scale) / 24`, avance `+1` y caja 2× sin redondear a par. El recorte vertical de `GetGlyphOutlineA` recorta el contorno a `[-(tm_height - tm_ascent) * escala, tm_ascent * escala]`. El avance de celda `gmCellIncX` (`+0xe4`, usado por ruby en `0x48b3f0` / `0x48cb50`) es `(adv1x * 2 + bold) >> 1` en 2×.
- **Sombra y borde** (`0x4897d0`, `0x489a90`, `0x489b80`, `0x489c50`, `0x489f20`, `0x489990`): el borde dilata la máscara en `[-|bx|, +|bx|] × [-|by|, +|by|]` sumando `src / 3` saturado a 255; la sombra/borde/glifo se componen sobre la superficie RGBA de la letra con `0x428b50` -> `0x432320` -> `0x431220` (`((c - d) * a) / na + d`, división entera exacta distinta de `0x4228e0`).
- **Armado** (`0x48bac0` -> `0x48bd00`, `0x48bfc0`, `0x48c520`, `0x48c5a0`): corte de línea al superar el ancho del campo o en `\n`; verificado en `0x48bd00` que el motor original **no** tiene tabla de kinsoku (reglas de principio/fin de línea). Soporta sangría por fila lógica (`0x4e` / `0x48e730`), formato por rango (`0x49` / `0x4a` / `0x492000`), ruby (`0x44` / `0x48c880` / `0x48a0a0` modos 0–3 con herencia de color y `gmCellIncX`), hipervínculos (`0x46` / `0x48e840` / `0x492bb0` con comprobación de activo `0x48e5b9` y subrayado con sombra `0x48a3a0`) y sustitución de nombre del jugador (`0x4a3110`).

## 9. Ventana de diálogo y las 8 tareas de UI (`src/ventana.c`)

Los recursos viven en `wnd.arc` (`TextWnd0.004`–`TextWnd8.004`, `WaitIcon.004`, `SysTray.004`, `BlogStackBar.004`, `ChapterBar.004`). Las 8 tareas de dibujo del original se intercalan con las capas y efectos en `pantalla_componer` según `orden_dibujo`:

1. `0x4a4da0` (`0x0600272e`, `WindowIconTray`): no dibuja nada (`return 0`).
2. `0x4a1b70` (`0x06002738`, `TextWindow`): tabla de 9 aspectos en `0x517678` (paso `0xb0`), posición inicial `(67, 50)` (`0x486e3c`/`0x486e43`). Cada piel compone en superficie RGBA celda 0 con alfa `0x80` (`DAT_0051ed12`) + celda 1 con `0x100` (y celdas 2+3 para caja de nombre en aspectos 0 y 6), dibujadas con 4-slice (`0x4a3560` / `0x49c350`).
3. `0x486d00` (`0x0600274c` cuerpo / `0x06002756` nombre, `AdvText`): revelado (`0x486100` / `0x486540` / `0x4866a0`) con `retardo = 2` cuadros y `vel_ms = 20` (`DAT_0051ed38`), estilos 0/1/2 (`op 0x4d`). Al crearse (`0x485f10` -> `tarea_enlazar(0)`), no dibuja en el cuadro de creación. Los hipervínculos inactivos (`*var == 0` o destino ya en `sub_pila`, `0x492bb0 case 0xb` + `0x48e5b9`) se omiten.
4. `0x4a57a0` (`0xfe0003e8`, `WindowWaitIcon`): `WaitIcon.004` celdas 0–6 (`0x4fa4cc`, `0x4fa504`, `0x4fa53c`), 150 ms por cuadro, modos 0–5 y 7 (oculto), anclas 0 (pantalla), 1 (ventana) y 2 (fin del último carácter `0x48f690`). `ventanas_ocultar` (`0x46fd80`) solo oculta `T_VISIBLE` sin borrar `wait_mode`; `0x43` (`0x4772a0`) además pone `espera = 0` (`0x4a1940`); `0x66` (`0x475bf0`), `0x68` (`0x4783a0`) y `0x69` (`0x473810`) llaman directamente `0x4a5850`/`0x4a5960`; `0x40` (`0x4a59f0`) re-enlaza la tarea saltando el paso de ese cuadro. `0x4f` también llama a `0x4a59f0` si la ventana existe, aunque esté oculta: las posiciones pasan a ser las del aspecto nuevo.
5. `0x4a4e60` (`0xfe002738`, `WindowIconTray`): `SysTray.004` en `(304, 581)`, celda 0 con `0x80` + celda 1 con `0x100` + 8 botones (`0x4fa558`).
6. `0x497d10` (`0xfe002774`, `BlogStackBar`): `BlogStackBar.004` barra superior en `(416, 0)`, texto `"root scene"` (o `titulo`, `+0x5e8`, en subescenas: lo que sigue a `'?'` en el nombre de la etiqueta por la que se entró, hasta 64 bytes, `0x492e20`) en MS PGothic 14/400 en `(531, 6)` y botón expandir celdas 2/3 en `(778, 5)`.
7. `0x497d50` (`0xfe00277e`, `BlogStackBar`): cajón en `(610, 30)`, celdas 13/14, contadores gráficos (`0x488f30`, celda 15, anchos `0x4fa780`) alineados abajo-derecha en `(669, 47)` y `(690, 47)`, y 3 botones (`0x4fa720`–`0x4fa768`).
8. `0x49b800` (`0xfe002788`, `ChapterBar`): `ChapterBar.004` en `(0, 0)`, celdas 0/1 y nombre de capítulo (`0x475310`, extraído del nombre de etiqueta de `0.cd` tras `'?'` hasta `'|'`) en MS PGothic 12/400 en `(73, 6)`.
9. `0x47a940` (`0xfe000005`, `Dest2` / selección `0x62`): `Dest.004` celdas 0 (`0x80`) + 1 (`0x100`), 4 estados verticales de alto `0x29` (41), 4-slice `{0x4a, 0x29, 0x4a, 0}` (`0x479e10`, `0x49bca0`, `0x49bda0`, `0x49c1c0`), ancho `max_w + 0x78` en `[148, 619]`, paso vertical `0x31` (49), centrado en 800×600 (`0x4796d0`). Máquina de estados `0x47a900` (tabla `0x565698`, estados 1–10): entrada escalada en X con `sqrt(t/300)` (retraso `i*100 ms`), navegación por teclado (`E_ARRIBA`/`E_ABAJO`/`E_IZQ`/`E_DER`/`E_ENTER`) y ratón (`mx, my`, `E_CLIC`, `0x4793b0` / `0x479fe0`), parpadeo `11×50 ms` (`0x47a320`–`0x47a350`), salida con `1 - sqrt(t/300)` y desvanecimiento de alfa en la opción elegida (`0x47a420`–`0x47a570`). Texto en MS Gothic 24/600 en `(x+60, y+7)` (sombra en `+1, +1`), color `0xffffff` normal y `0x80ffff` resaltado (`0x47a700`).
- **Clic en hipervínculos (`0x477d90` -> `0x470cc0` -> `0x46ee20`)**: durante `esperar_brn` (`0x476780`) y `esperar_p` (`0x476d20`), antes del avance normal, el ratón sobre un hipervínculo activo (`0x46`) actualiza su estado visual (`ENLACE_HOVER` / `ENLACE_PULSO`) y al hacer clic abre la subescena (`subescena_abrir`). Pasa un cuadro (`0x40aac0`) y recién ahí `0x46ee20` limpia la página como `0x4870c0` (banderas, cursor y enlaces). La voz no se corta.
- **Volver de un enlace (`0x47` -> `0x46e6f0`)**: el original guarda el texto entero de la página en el estado y rearma la ventana. Nosotros guardamos qué instrucciones la armaron (`texto.pag`) y `pagina_rehacer` las repite sin voz ni esperas. En modo 0, el de todos los enlaces del guion, la instrucción a la que se vuelve es la propia `0x40`: se ejecuta otra vez y el texto sale entero, sin escribirse de nuevo.
- **Diferencias que quedan en las 213 grabaciones** (26.765 cuadros, 355 distintos). 215 de `e1/0i0-c30`: el `_mbsstr` de Wine es un salto a `strstr` y corta el título del capítulo en un segundo byte `0x7c`; imitando ese corte dan 0. No es por la página de códigos (el prefijo tiene ACP 932) y en Windows no pasa. 133 de `e1/6i17-c30`: la escena captura la pantalla anterior al salto, que en frío no tenemos. Los otros 7 son los de antes: 4 en `m2/125i91-c12`, 2 en `m4/7i3108-c150` y 1 en `e2/7i3104-c30`.
- La selección `0x62` sale igual (`guiones/g_eleccion.txt`). La vuelta de una subescena y cargar adentro de una salen iguales (`guiones/g_enlace.txt`).
  PENDIENTE: el original sigue el enlace al soltar el botón (tres cuadros apretado: sale en el cuadro 1147) y el nuestro al apretarlo (1144).

### Mapa de `0x477d90` (`espera_teclas_comunes`), base de pantallas y cartel sí/no

Durante las esperas del jugador (`0x476780` `esperar_brn`, `0x476d20` `esperar_p`, `0x472bd0` `op62`, `0x4783a0` `op68`, `0x473810` `op69`), `0x477d90` consulta las barras (`0x498160` superior, `0x49bab0` capítulo, `0x4a5230` inferior) y despacha pantallas o acciones antes que el clic normal. La máscara de `0x4a5370` habilita bits en `SysTray` (`0x1ff` en `esperar_brn`/`esperar_p`; `0x183` en `0x68`/`0x69`, que apaga historial, guardar y cargar).

| Función | Qué abre / hace | Disparador (tecla / botón) | Cuándo está deshabilitada |
|---|---|---|---|
| `0x408860` (`0x407690(0)` → `0x407760`) | **Ocultar ventana**: guarda en `0x51e9f0` qué tareas de UI estaban visibles y las oculta; cualquier clic, Enter, Esc o Shift las restaura (`0x407690(1)`) | **Esc** (`0x8000`), **clic medio** (`0x4`), **Shift** (`0x2000000`, cód. `9`) o botón 6 de `SysTray` | Si `auto` o `skip` está activo (`0x477d90`); `0x4a5230` apaga primero `auto` con Esc/clic der |
| `0x4088e0` (`0x4080b0` → `0x46bf80` → `0x469850(1)`) | **Guardar**: `0x407690(0)`, crossfade 300 ms, pantalla Save (`0x469850(1)`); al cerrar restaura UI | Tecla **`X`** (`0x200000`, cód. `2`), botón 3 de `SysTray` o menú `0x9c48` | En `modo_juego == 1` (`0x467390() & 1 == 0`) y cuando `0x4a5370` apaga bit `0x08` (`0x183`) |
| `0x408950` (`0x407e90` → `0x46c0d0` → `0x469850(0)`) | **Cargar**: `0x407690(0)`, crossfade 300 ms, pantalla Load (`0x469850(0)`); si cancela restaura UI | Tecla **`C`** (`0x400000`, cód. `3`), botón 4 de `SysTray` o menú `0x9c47` | En `modo_juego == 1` (`0x467390() & 2 == 0`) y cuando `0x4a5370` apaga bit `0x10` (`0x183`) |
| `0x408830` (`0x408800` → `0x408130`) | **Menú contextual**: en el exe abre `TrackPopupMenuEx` con Guardar (`0x9c48`), Cargar (`0x9c47`), Opciones (`0x9c59` → `0x4810f0` → `0x4840f0`), Ocultar (`0x9c4a`), Historial (`0x9c5e`), Volver al título (`0x9c49`, con cartel sí/no), Saltar capítulo (`0x9d05`), mutes y Salir (`0x9d04`) | **Clic derecho** (`0x2`) o **Espacio** (`0x2000`, cód. `10`) | Si `auto` o `skip` está activo (`0x477d90`) |
| `0x4089c0` (`0x407ed0` → `0x4691a0` → `0x4682a0`) | **Salto de capítulos (`ChapterJump`)** | Tecla **`V`** (`0x10000000`) o botón de `ChapterBar` (`0x49bab0` → `2`) | Fuera de `modo_juego == 0` o sin `ChapterBar` visible |
| `0x476550` (`0x476510` → `0x4764e0` → `0x420840`) | **Historial (`Backlog`)**: apaga `skip` y `auto`, crossfade 200 ms, `ventanas_ocultar()`, abre historial | **Rueda arriba**, **`Backspace`/`D`** (`0x80000`, cód. `8`), botón 2 de `SysTray` o menú `0x9c5e` | Cuando `0x4a5370` apaga bit `0x04` (`0x183`) |
| `0x467560` / `0x4675e0` | **Volver 1 subescena / saltar a nivel `0..sub_prof`** (restaura el `Estado` destino y entra por `0x46eda0`) | Botones 1–3 y lista desplegable de `BlogStackBar` (`0x498160`: `2` subir 1, `3` siguiente, `4` raíz `0`, `5..14` nivel `cód - 4`) | `0x467560` exige `sub_prof > 0`; `BlogStackBar` exige `modo_juego == 0` |
| código `0xb` de `0x4a3fd0` | **Opciones** (en el original, un cuadro de Windows que detiene el juego) | Botón 5 de `SysTray` o tecla **`O`** (`0x100000`) | Cuando `0x4a5370` apaga bit `0x80` |
| `0x4a3fd0` (dentro de `SysTray`) | Botón 0 / **`A`** (`0x40000`, cód. `6`): alterna `auto`; botón 1 / **`S`** (`0x20000`, cód. `7`): alterna `skip`; botón 7 (cód. `13`): alterna fijar barras (`DAT_0051ed61`) | Teclas `A`/`S` o clic en botones 0, 1 y 7 | `A`/`S` respetan bits `0x01`/`0x02` de `0x4a5370` |

- **Base común de pantallas** (`src/pant_ui.c`): `SubModeCommon.004` vive en `gd.arc` (`0x4563f0`, `0x456440`, hasta 55 celdas); `SubModeInterface` (`0x456c70`) y `SubModeThumbnail` (`0x457b80`/`0x458af0`) comparten la gestión de botones y fondos oscurecidos (`0x436510`, `-20`).
- **Fondo de las pantallas** (`0x46bee0`, `0x4a74c0`): se oculta la ventana (`0x407690(0)`) y lo que queda se suaviza con `0x43e670` (radios 2 y 1) y se oscurece 20. El cartel hace lo mismo con lo que tenga debajo. Las miniaturas salen de antes de ocultar.
- **Barras que se esconden** (`0x51ed61`, botón 7 de `SysTray`): `SysTray` baja 22 px en 200 ms (`0x4a4ab0`); las otras dos se funden en 300 ms (`0x497ab0`, `0x49b590`) después de 6 s a la vista. Vuelven en 100 ms con el mouse encima (la zona de `SysTray` es `304..`/`581..` con 10 px de margen, `0x4a3f50`) o al cambiar el título.
- **Cartel de sí/no** (`YesNoDialog.cpp`: `0x4a7060`, `0x4a6410`, `0x4a6120`, `0x4a6270`, `0x4a6770`, `0x4a6920`, `0x4a6b40`): usa `YesNoDialog.004` de `wnd.arc` — marco celdas 0 (`bg_alfa`) + 1 (`0x100`), 4-slice `{74, 14, 74, 10}`, máx. `520×91`; botones celdas 2 + 3, 4 estados uno al lado del otro cada `142 px`, 4-slice `{7, 6, 7, 7}`, máx. `142×28`. Fuente MS PGothic 16/600 con sombra `(1, 1)`, 1 o 2 líneas divididas en `'\n'`; Esc/clic derecho cancelan como No cuando `cancelable` está activo.

## 10. Código

- `src/guion.c` escenas y etiquetas, `tareas.c` planificador, `interp.c` PC y saltos, `ops_*.c` opcodes, `ops_tabla.c` la tabla.
- Para sumar una op: función en `ops_*.c`, declaración en `ops.h`, puntero en `ops_tabla.c`.
- Dibujo, sonido y texto se piden por la interfaz `Salida`; el motor no conoce SDL. `src/pantalla.c` compone el cuadro desde `Estado.capas` y se conecta por `trans_capturar` y `trans_nivel`.
- `tools/prueba_guion.c` tiene dos pruebas sin ventana: cada instrucción implementada por separado, y las 172 escenas con clics simulados.
  Hoy 147 llegan a su final, 14 son subrutinas (cortan en su `23`), 2 cierran un capítulo previo en frío (cortan en `37`) y 9 dan vueltas en la escena 4, que espera clics en sus hipervínculos (`46`) para destrabar el bucle de las escenas 21 y 22.
- `tools/prueba_ops.c` prueba en memoria las ops de los grupos A, B, C y E, incluyendo ambas ramas de cada comparación, `30` fuera de rango, la pila de subescenas hasta el tope, los capítulos `36`–`39` y las ops con pantallas externas.

## 11. El programa (`programa/`)

`programa/` pone la ventana, la entrada, el sonido y las partidas alrededor del intérprete, con SDL3; `programa.h` dice qué hay en cada archivo. `make programa`; `./xuse-rt CARPETA`, la que tiene `HD/` y `CD/`.
- Clic, Enter o rueda abajo avanzan; Ctrl salta mientras se lo aprieta; S skip, A auto; F5 guarda y F9 carga la partida rápida (preguntan, según las opciones); F11 o Alt+Enter, pantalla completa.
  Como el original, de fábrica va a 30 cuadros por segundo y se detiene al perder el foco: las dos cosas se cambian en las opciones. S y A solo se atienden
  mientras hay texto, una elección o una espera (`0x4a5230`). Al salir guarda `al_salir.xrt`; `--seguir` arranca desde ahí.
- **Partidas** (`src/partida.c`): formato propio. Mientras el guion espera al jugador se guarda ese momento, con la op que espera como lugar (`0x46ba30`); si algo se está moviendo (solo F5
  y al salir) se guarda la foto que se toma al empezar cada página. El original no guarda el texto de la página (`estado + 0x48` vuelve vacío): al cargar, `0x46e6f0` repite la op guardada y el texto se
  escribe otra vez, con su voz. Se escribe en un archivo de paso que después se renombra; una partida cortada o dañada da aviso y no cambia nada. Las variables globales, lo leído y las CG van aparte, en `sistema.xrt`. Si se agrega un campo a `Estado`, la compilación falla hasta sumarlo a `CAMPOS`.
- **Video**: MPEG-1 + MP2 con `terceros/pl_mpeg.h` (MIT). Pierde el último cuadro.
- **Fuente**: `--fuente msgothic.ttc` (o la variable `XUSE_FUENTE`). Se recuerda en `fuente.txt`, junto a las partidas. También se busca `msgothic.ttc` junto a las partidas y en la carpeta del juego. En Windows usa la del sistema. Con otra fuente (`fuente_es_sustituta`) las medidas son las de MS Gothic: ascenso 220/256 y ancho fijo, `(tamaño + 1) / 2` la media.
- **Pantalla táctil y Android** ([android.md](android.md)): `src/gestos.c` traduce los dedos a los mismos botones de siempre, sin SDL; `programa/movil.c` dice qué hay debajo del dedo y atiende el segundo plano; lo que es solo de Android está en `programa/android.c`.
- **Pantallas y barras** (`src/pant_ui.c`, `pant_guardar.c`, `pant_opciones.c`, `pant_historial.c`, `pant_titulo.c`, `ventana.c`):
  - **Entrada** (`0x4508d0` → `0x450870` → `0x44f7b0`, `gd.arc/Entrance.004`): es lo primero al abrir el juego (salvo `--escena`, `--seguir` o `--prueba`); con Ctrl apretado se va derecho al título. Fondo (celda 0), cartel (3) en `(0x71,0xa6)`, contador (cifras de 13x16, celda 1, alineado a la derecha en `(0x1ec,0xad)`) y botón (2) en `(0x120,0x1be)`. El contador (`0x51eb50`) suma `rand() % 10000` por visita y se guarda (bloque `sENT`). Al aceptar (botón o Ctrl): negro en 1000 ms (`0x44f720`), video `mv0000.bin` que se puede cortar (`0x44f6b0`) y título.
  - **Título** (`0x459320`, `gd.arc/Title.004`): la música es `sonido_tocar(0xd)`, que cuenta desde 0; el op de música resta 1 (`0x47aab0`), así que en `mezcla_sonar` es la **14**. Se llega después de la entrada, por el op `0x96` y por *Volver al título*, siempre con la animación (`0x45b6f0`, estado 1). Estados (tabla `0x561ee0`, se llena en `0x4f0a7c`): fundido de 2000 ms al fondo, pausa de 1000, onda detrás del logo 2000 (`0x4599a0`: máscara = gris de la celda 11, ángulo al azar, amplitud hasta 50 píxeles), logo 2000, y los botones en 500 ms cada uno, con 0/200/400/600 de demora. Cualquier tecla (`0x216e07f`), la rueda o Ctrl la saltea. Botones `0x4fb808`: Empezar `(626,221)`, Cargar `(626,250)`, Extra `(626,300)` deshabilitado (`PENDIENTE`: en el original abre el submenú), Salir `(626,369)`. Empezar funde al título borroso y después a negro (1000 ms cada uno, música en 1000); Salir, 2000 ms. O, clic derecho y Espacio abren las opciones; en el original son ventanas de Windows (`0x481250` y el menú de `0x408130`).
  - Contra el original: entrada igual salvo el número del contador, y la animación del logo igual píxel por píxel buscando el ángulo que le tocó. El título del original empieza unos 5 cuadros después de cortar el video.
  - **Barras**: `SysTray` (`0x4a5230`), `BlogStackBar` (`0x498160` + `subescena_ir` `0x467560`/`0x4675e0` atrás/adelante/raíz/desplegable) y `ChapterBar` (`0x49bab0`); un clic en una barra nunca avanza el texto.
  - **Guardar y cargar** (`0x469850`, `wnd.arc/Save.004`): 10 páginas × 5 ranuras (`ranura_01.xrt`..`ranura_50.xrt`) con fecha y miniaturas `100×75` + `400×300` (`0x4603e0`), confirmación sí/no (`YesNoDialog.004`) al sobrescribir/cargar/borrar, y detección segura de archivos dañados. F5/F9 (`rapida.xrt`) y `--seguir` (`al_salir.xrt`) son nuestros: el original no tiene guardado rápido (su única tecla de acelerador es Alt+Enter; los recursos «クイック…» no tienen código) y la op `0x92` no la usa ningún guion.
  - **Opciones y menú contextual** (`0x4840f0`, `0x408130`): los cuadros y el menú se leen del exe y se dibujan acá; cada control, qué cambia y cómo se prueba, en [OPCIONES.md](OPCIONES.md).
  - **Historial** (`0x41f0f0`..`0x4213d0`, `wnd.arc/LogWnd.004`): tope exacto de `500` líneas (`0x4213d0`) partidas a `72` bytes CP932 (`0x41f0f0`), `15` visibles, barra con arrastre, rueda/teclas, reproducción de voz al hacer clic (`0x41f080`), y se limpia al cargar partida (`0x46bb40`/`0x46ea80` → `0x420ec0`).
  - **Guardar**, detalles: se abre en la página de la última ranura usada (`0x51ed48`, bloque `sULT`; la insignia NEW es `0x51ed4c`), sin ranura elegida; un clic elige, y el botón, Enter sobre la elegida o el doble clic (`0x52057c`) ejecutan (`0x46b8a0`); Esc/clic derecho/X/C sueltan la elegida o cierran (`0x46a060`); guardar o borrar suelta la elegida; cargar una vacía ofrece empezar de cero (`0x46a6c0`). El texto de la ficha va sin suavizar; su segunda línea es `estado + 4`, que ponen las ops `0x36` (`0x4672d0`, hasta 34 bytes) y `0x3b`. La vista previa solo se repinta si cambia el resaltado (`0x46b200`) o con toda la pantalla: justo después de guardar con doble clic queda la de antes, igual que en el original. El historial pone un renglón vacío antes de cada texto (`0x421250`).
  - **Guardar y cargar, cuadro por cuadro** (`pant_guardar.c` por estados, tabla `0x565430`; `paso_gc` en `programa/partidas.c`). Pedido en el cuadro k: en k+1 se esconden las ventanas, en k+2 aparece la pantalla con el sonido 3 y se lee una fila por cuadro (desde el título, todo un cuadro antes). El cartel entra y sale en 200 ms. Al cerrar, el juego se funde en 300 ms y las ventanas vuelven al terminar. Al cargar: esos 300 ms, 1000 ms a negro (corta la voz y apaga SE y BGM en 1000, `0x407b10`), 1500 ms a la partida sin ventanas y recién ahí se escribe la página (`0x46ec30`, `0x46ea80`); se vacía el historial y la pila de autoguardado, y se apila uno de tipo 0. Un clic corta los fundidos de entrada, no el que va a negro (`0x4077b0`). `0x477d90` atiende X y C también con skip o auto y durante `0x62`, `0x68` y `0x69`.
  - **Comparado con el original** (`tools/comparar/guion.py` y `xuse-rt --entrada`, mismo archivo de entrada): Guardar, Cargar (vacías, llenas, carteles y volver al juego), historial, barras, subescenas y título. Iguales salvo el recorte del nombre de capítulo que hace Wine (114 píxeles), la fase del icono de espera, las miniaturas (hasta 19 de diferencia por el reductor) y ±1 en el título.
- **Submenú Extra y pantallas de Extra** (`src/pant_titulo.c`, `src/pant_extra.c`; el contenido se lee de `Farthest2015.exe` con `src/exe.c`: grupos, páginas, títulos, música, voces y créditos, y cada escena se ubica por el nombre en el encabezado de su `.cd` y la etiqueta en `0.cd`):
  - El botón Extra (`626,300`) pasa al submenú (`0x4597c0` estado `0xf` → `0x45a710`, fondo `Title.004` celda 1, 5 botones en `0x4fb8a8`, desbloqueo `0x517eec` + `0x457970` + `0x4fba5c`). Volver desde cualquier pantalla entra por estado 9 (`0x45b720` → `0x45a200`) sin repetir la animación del logo.
  - Las 4 pantallas lanzadas por `0x45b470`: **CGMode** (`0x44cbd0`, tabla `0x500110`, 5 personajes, 9 páginas, 113 grupos + **CgModeViewer** `0x44d010`, `CgViewer.004`), **BgmMode** (`0x44b490`, `BgmMode.004`, 22 temas, tabla `0x5001d0`/`0x500540`; pista 21 requiere bit 0 de `0x51eb3c`), **ReminiscencesPart** (`0x4524c0` + `RmSceneList` `0x4529c0`, `SceneList.004`, tabla `0x4fe200` con 418 entradas resueltas contra `0.cd`, reproduce con `modo_juego = 1` y vuelve por op `0x94`) y **VoiceMode** (`0x45dd50`, `VoiceMode.004` + `wss.bin`, tablas `0x4fbc00`/`0x4fb7a8`/`0x4fb620`; botones 2–3 de exportación WAV/registro Win32 van deshabilitados). **Créditos** (op `0x91`, `0x454a60` / `0x453e20` / `0x454220`, `0x517f30`, 2 tipos): fondos por cuadros clave con recorte, desplazamiento y peso interpolados (`0x453990`), texto que entra por abajo en `t_entra` y sale en `t_sale`, y al final se oscurece restando brillo (`0x436510`). Sin comparar con el original. `ExtraMode` (`0x450720`) está vacío en `Farthest2015.exe` (`0x450070` no dispara ningún escenario).
  - Los dos botones de la derecha de la pantalla de voces (`programa/voces.c`): **guardar** (`0x45e520`) escribe `quién-línea.wav` (`0x4fb534`, `0x4fb568`): cabecera de 46 bytes (`fmt` de 18, `0x4ae400`) y lo que da `ov_read` a 16 bits, sin relleno; el original pide una carpeta (`SHBrowseForFolder`) y el nuestro el archivo. **Sonido de Windows** (`0x45d6f0`, `0x45e420`): pregunta, guarda en `Documentos\Xuse\最果てのイマ COMPLETE\システムボイス` y pone el valor de `HKCU\AppEvents\Schemes\Apps\<nombre>\.current` (nombres en `0x517e78`, cuál en `0x4fb620 + 28 * línea + 8`; abre el primero que exista, no crea ninguno). `0x45b890` no recibe la ruta y escribe lo que quedó en la pila: medido, la ruta de `wss.bin`. El nuestro escribe la del WAV. Fuera de Windows el botón queda apagado.
  - **Desbloqueos globales** (`0x45ee00`–`0x45fd90`, persistidos en `sistema.xrt` sin romper archivos viejos):
    - `0x51ea18` (`cg_vista`, `sBIT` 2): bits 0-based marcados por `op 0x54`, `op 0x55` (`marcar != 0`) y `op 0x9d` (`b - 1`); desbloquean grupos y variantes en `CGMode`/`CgModeViewer`.
    - `0x51eaa0` (`memoria`, `sBIT` 3): bits `0..599` marcados por `op 0x93`; desbloquean escenas y personajes 8–12 en `ReminiscencesPart`.
    - `0x51eaec` (`memoria_vista`, `sBIT` 4): marcado al reproducir una escena (`0x453780`), apaga la insignia NEW.
    - `0x51eb38` (`voz_vista`, `sVOZ`, inicial `0x67f`): bits `0..15` por personaje `(voz - 1) / 100000` al reproducir voz (`0x45ffe0`).
    - `0x51eb3c` (`banderas_extra`, `sEXT`): marcado por `op 0x99` (`|= 1 << (a & 31)`). Bit 0: pista 21 de `BgmMode`; bit 1 (`0x44cc60`): desbloquea `CGMode`; bit 2 (`0x4579e0`): desbloquea `VoiceMode`; bit 3: segunda página de personajes en `VoiceMode`; bits 4..31: personajes individuales en `VoiceMode` (`0x4fbc00[ch] + 4`).
- **Salto de capítulos** (`src/pant_capitulos.c`, `0x4691a0`, `wnd.arc/ChapterHistory.004`): historial de hasta 60 instantáneas (`0x5195a8`, bloque opcional `"mCPH"` en partidas), empujadas en `op 0x36` y borradas en `op 0x39`. Grilla 3×20, marcador actual (celda 4), texto blanco/gris según cursor, y modo forzado sin cancelar cuando hay capítulos futuros (`0x4753b0`).
- **Autoguardado A/B/C** (`AutoPila` en `src/partida.c`, `0x5195dc`): pila circular de 3 entradas en RAM (tipos: 0 al empezar/cargar, 1 tras elección `0x62`, 4 antes de avanzar pantalla con hipervínculos `0x46`), con historial de capítulos incluido. El original no los muestra en la pantalla de cargar sino en el menú contextual, submenú オートセーブ (`0x9c5b`..`0x9c5d`, con pregunta según `0x51ed1c` bit 5; `0x407f50` -> `0x467e70`), y cargan con los mismos fundidos; no van a disco.
- **Comentario al guardar** (`0x46b840`, cuadro `0xa3` en `src/pant_guardar.c`): hasta 64 bytes CP932 (32 caracteres de ancho completo), guardado en bloque opcional `"mCOM"` y mostrado en la tercera línea de la ficha (`0x46b4d0`).
- **Logo e inicio** (`0x450a70` → `0x450a40` → `0x421b70` → `0x450a10` → `0x4509b0` → `0x450970` → `0x4508d0` → `0x450870`, `src/pant_entrada.c`):
  - **Logo**: fundido de `1000 ms` a la imagen `10000002` (`bg0000.004` celda 2), `3000 ms` quieta (`0x450a10`, en `Farthest2015.exe` no reproduce ninguna voz en canal 2; `0x4508d0` igualmente detiene canal 2 en `1000 ms` si estuviera sonando) y fundido de `1000 ms` a negro. Cada fase se corta independientemente con clic (`flanco & 0x20ee007`), rueda o Ctrl (`0x449c40`). Con Ctrl apretado al terminar el logo salta directo al título (`0x450870`).
  - **Entrada** (`0x44f7b0` → `0x44f770` → `0x44f720` → `0x44f6e0` → `0x44f6b0`): durante el fundido de entrada (`1000 ms`) el botón no responde y un clic corta solo el fundido; al soltar el botón arranca `1000 ms` a negro donde un clic corta solo ese fundido y pasa al video (`mv0000.bin`) sin cortarlo.
- **Falta**: elegir dónde se guarda la voz de sistema (`0x41b` en [OPCIONES.md](OPCIONES.md)).
- **Texto para minar vocabulario y filtros de imagen** (no están en el original): `docs/mineria.md`.
- `make probar_programa JUEGO=...` lo corre sin ventana ni placa de sonido, con clics, enlaces y elecciones al azar.
