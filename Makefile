CC ?= gcc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra
TOOLS_CFLAGS = $(CFLAGS) -D_POSIX_C_SOURCE=200809L
ASAN_FLAGS = -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

# FreeType es opcional: si no esta instalado (o FREETYPE=0), el resto compila sin el.
FREETYPE ?= $(shell pkg-config --exists freetype2 2>/dev/null && echo 1 || echo 0)
ifeq ($(FREETYPE),1)
FT_CFLAGS := -DXUSE_FREETYPE $(shell pkg-config --cflags freetype2)
FT_LIBS   := $(shell pkg-config --libs freetype2)
else
FT_CFLAGS :=
FT_LIBS   :=
endif

# libshaderc tambien: sin ella (o con SHADERC=0) no hay filtros con shaders, solo lineal y cercano.
SHADERC ?= $(shell pkg-config --exists shaderc 2>/dev/null && echo 1 || echo 0)
ifeq ($(SHADERC),1)
SHADERC_FLAGS := -DXUSE_SHADERC $(shell pkg-config --cflags --libs shaderc)
else
SHADERC_FLAGS :=
endif

LIB_SRC = src/bin.c src/xarc.c src/gaf.c src/cd.c src/mods.c
LIB_HDR = src/bin.h src/xarc.h src/gaf.h src/cd.h src/mods.h src/cadena.h
MOTOR_SRC = src/guion.c src/tareas.c src/interp.c src/capas.c src/modulos.c $(wildcard src/ops_*.c)
MOTOR_HDR = src/xuse.h src/modulos.h src/curva.h src/ops.h src/cd.h
MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/%.o) build/cd.o build/xarc.o build/bin.o build/mods.o build/cadena.o
ASAN_MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/asan/%.o) build/asan/cd.o build/asan/xarc.o build/asan/bin.o build/asan/mods.o build/asan/cadena.o
LIB_OBJ = $(LIB_SRC:src/%.c=build/%.o)
ASAN_LIB_OBJ = $(LIB_SRC:src/%.c=build/asan/%.o)

all: manifiesto corromper prueba_guion prueba_ops prueba_texto prueba_ui prueba_lectura prueba_guardar comparar_traza comparar_fotos

build:
	mkdir -p build

build/asan:
	mkdir -p build/asan

build/%.o: src/%.c $(LIB_HDR) $(MOTOR_HDR) | build
	$(CC) $(CFLAGS) -c -o $@ $<

build/sha256.o: tools/sha256.c tools/sha256.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

build/manifiesto.o: tools/manifiesto.c $(LIB_HDR) tools/sha256.h | build
	$(CC) $(TOOLS_CFLAGS) -c -o $@ $<

build/corromper.o: tools/corromper.c $(LIB_HDR) tools/sha256.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

manifiesto: $(LIB_OBJ) build/sha256.o build/manifiesto.o
	$(CC) $(CFLAGS) -o $@ $^

corromper: $(LIB_OBJ) build/sha256.o build/corromper.o
	$(CC) $(CFLAGS) -o $@ $^

build/asan/%.o: src/%.c $(LIB_HDR) $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/sha256.o: tools/sha256.c tools/sha256.h | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/manifiesto.o: tools/manifiesto.c $(LIB_HDR) tools/sha256.h | build/asan
	$(CC) $(ASAN_FLAGS) -D_POSIX_C_SOURCE=200809L -c -o $@ $<

build/asan/corromper.o: tools/corromper.c $(LIB_HDR) tools/sha256.h | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/manifiesto: $(ASAN_LIB_OBJ) build/asan/sha256.o build/asan/manifiesto.o
	$(CC) $(ASAN_FLAGS) -o $@ $^

build/asan/corromper: $(ASAN_LIB_OBJ) build/asan/sha256.o build/asan/corromper.o
	$(CC) $(ASAN_FLAGS) -o $@ $^

build/prueba_guion.o: tools/prueba_guion.c $(MOTOR_HDR) | build
	$(CC) $(CFLAGS) -c -o $@ $<

prueba_guion: $(MOTOR_OBJ) build/prueba_guion.o
	$(CC) $(CFLAGS) -o $@ $^ -lm

build/asan/prueba_guion.o: tools/prueba_guion.c $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/prueba_guion: $(ASAN_MOTOR_OBJ) build/asan/prueba_guion.o
	$(CC) $(ASAN_FLAGS) -o $@ $^ -lm

build/prueba_ops.o: tools/prueba_ops.c $(MOTOR_HDR) | build
	$(CC) $(CFLAGS) -c -o $@ $<

prueba_ops: $(MOTOR_OBJ) build/prueba_ops.o
	$(CC) $(CFLAGS) -o $@ $^ -lm

build/asan/prueba_ops.o: tools/prueba_ops.c $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/prueba_ops: $(ASAN_MOTOR_OBJ) build/asan/prueba_ops.o
	$(CC) $(ASAN_FLAGS) -o $@ $^ -lm

prueba_paginas: $(MOTOR_OBJ) tools/prueba_paginas.c $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ tools/prueba_paginas.c $(MOTOR_OBJ) -lm
build/asan/prueba_paginas: $(ASAN_MOTOR_OBJ) tools/prueba_paginas.c $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ tools/prueba_paginas.c $(ASAN_MOTOR_OBJ) -lm

DIBUJO = src/dibujo.c src/escala.c src/trans.c src/lienzo.c src/nitido.c src/filtro.c src/png.c src/imagen.c src/gaf.c src/efectos.c src/xarc.c src/bin.c src/mods.c
DIBUJO_HDR = src/efectos.h src/curva.h src/dibujo.h src/escala.h src/trans.h src/trans_tiempo.h src/lienzo.h src/nitido.h src/filtro.h src/png.h src/imagen.h src/gaf.h src/xarc.h src/mods.h
comparar_fotos: tools/comparar/comparar_fotos.c tools/comparar/fotos.h $(DIBUJO) $(DIBUJO_HDR)
	$(CC) $(CFLAGS) -o $@ tools/comparar/comparar_fotos.c $(DIBUJO) -lz -lm

build/asan/comparar_fotos: tools/comparar/comparar_fotos.c tools/comparar/fotos.h $(DIBUJO) $(DIBUJO_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -o $@ tools/comparar/comparar_fotos.c $(DIBUJO) -lz -lm

PANT = src/pantalla.c src/ventana.c src/pant_ui.c src/letra.c src/texto.c $(filter-out src/xarc.c src/bin.c src/mods.c,$(DIBUJO))
PANT_HDR = src/pantalla.h src/ventana.h src/pant_ui.h src/letra.h src/texto.h src/cp932.h src/cadena.h
PANTALLAS = src/pant_guardar.c src/pant_opciones.c src/pant_historial.c src/pant_titulo.c src/pant_entrada.c src/pant_extra.c src/pant_capitulos.c src/pant_menu.c src/exe.c src/exe_rec.c
PANTALLAS_HDR = src/pant_guardar.h src/pant_opciones.h src/pant_historial.h src/pant_titulo.h src/pant_entrada.h src/pant_extra.h src/pant_capitulos.h src/pant_menu.h src/datos_extra.h src/exe.h src/exe_rec.h
comparar_traza: $(MOTOR_OBJ) tools/comparar/comparar_traza.c tools/comparar/fotos.h $(PANT_HDR) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/comparar/comparar_traza.c $(PANT) $(MOTOR_OBJ) $(FT_LIBS) -lz -lm

build/asan/comparar_traza: $(ASAN_MOTOR_OBJ) tools/comparar/comparar_traza.c tools/comparar/fotos.h $(PANT_HDR) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/comparar/comparar_traza.c $(PANT) $(ASAN_MOTOR_OBJ) $(FT_LIBS) -lz -lm

TEXTO_SRC = src/letra.c src/texto.c src/lienzo.c src/nitido.c src/cadena.c
TEXTO_HDR = src/letra.h src/texto.h src/cp932.h src/lienzo.h src/nitido.h src/cadena.h

prueba_texto: tools/prueba_texto.c $(TEXTO_SRC) $(TEXTO_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_texto.c $(TEXTO_SRC) $(FT_LIBS)

build/asan/prueba_texto: tools/prueba_texto.c $(TEXTO_SRC) $(TEXTO_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_texto.c $(TEXTO_SRC) $(FT_LIBS)

prueba_nitido: tools/prueba_nitido.c $(DIBUJO) $(DIBUJO_HDR)
	$(CC) $(CFLAGS) -o $@ tools/prueba_nitido.c $(DIBUJO) -lz -lm

build/asan/prueba_nitido: tools/prueba_nitido.c $(DIBUJO) $(DIBUJO_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -o $@ tools/prueba_nitido.c $(DIBUJO) -lz -lm

prueba_tamano: $(MOTOR_OBJ) tools/prueba_tamano.c $(PANT_HDR) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_tamano.c $(PANT) $(MOTOR_OBJ) $(FT_LIBS) -lz -lm

build/asan/prueba_tamano: $(ASAN_MOTOR_OBJ) tools/prueba_tamano.c $(PANT_HDR) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_tamano.c $(PANT) $(ASAN_MOTOR_OBJ) $(FT_LIBS) -lz -lm

prueba_ui: $(MOTOR_OBJ) tools/prueba_ui.c $(PANT_HDR) $(PANT) $(PANTALLAS_HDR) $(PANTALLAS) src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_ui.c $(PANT) $(PANTALLAS) src/partida.c $(MOTOR_OBJ) $(FT_LIBS) -lz -lm

build/asan/prueba_ui: $(ASAN_MOTOR_OBJ) tools/prueba_ui.c $(PANT_HDR) $(PANT) $(PANTALLAS_HDR) $(PANTALLAS) src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_ui.c $(PANT) $(PANTALLAS) src/partida.c $(ASAN_MOTOR_OBJ) $(FT_LIBS) -lz -lm

prueba_guardar: $(MOTOR_OBJ) tools/prueba_guardar.c $(PANT_HDR) $(PANT) src/pant_guardar.h src/pant_guardar.c src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_guardar.c $(PANT) src/pant_guardar.c src/partida.c $(MOTOR_OBJ) $(FT_LIBS) -lz -lm
build/asan/prueba_guardar: $(ASAN_MOTOR_OBJ) tools/prueba_guardar.c $(PANT_HDR) $(PANT) src/pant_guardar.h src/pant_guardar.c src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_guardar.c $(PANT) src/pant_guardar.c src/partida.c $(ASAN_MOTOR_OBJ) $(FT_LIBS) -lz -lm
prueba_lectura: $(MOTOR_OBJ) tools/prueba_lectura.c $(PANT_HDR) $(PANT) $(PANTALLAS_HDR) $(PANTALLAS) src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_lectura.c $(PANT) $(PANTALLAS) src/partida.c $(MOTOR_OBJ) $(FT_LIBS) -lz -lm

build/asan/prueba_lectura: $(ASAN_MOTOR_OBJ) tools/prueba_lectura.c $(PANT_HDR) $(PANT) $(PANTALLAS_HDR) $(PANTALLAS) src/partida.c src/partida.h $(DIBUJO_HDR) $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_lectura.c $(PANT) $(PANTALLAS) src/partida.c $(ASAN_MOTOR_OBJ) $(FT_LIBS) -lz -lm

MINERIA = src/mineria.c src/protocolo.c src/grabar.c
MINERIA_HDR = src/mineria.h src/protocolo.h src/grabar.h
prueba_mineria: tools/prueba_mineria.c $(MINERIA) $(MINERIA_HDR) $(TEXTO_SRC) $(TEXTO_HDR) src/png.c src/png.h $(MOTOR_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_mineria.c $(MINERIA) $(TEXTO_SRC) src/png.c $(FT_LIBS) -lz
build/asan/prueba_mineria: tools/prueba_mineria.c $(MINERIA) $(MINERIA_HDR) $(TEXTO_SRC) $(TEXTO_HDR) src/png.c src/png.h $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_mineria.c $(MINERIA) $(TEXTO_SRC) src/png.c $(FT_LIBS) -lz

# El programa con ventana: necesita SDL3 y vorbisfile. Aparte de `all` para que el resto compile sin ellos.
PROG = $(addprefix programa/,main.c conexion.c muestras.c cuadro.c inicio.c lectura.c menu.c movil.c cartel.c mando.c modales.c propias.c continuar.c partidas.c pruebas.c ventana_sdl.c video.c voces.c ajustes.c ampliar.c letras.c mods.c mineria.c pruebas_mineria.c pruebas_texto.c red.c texthooker.c vivo.c) $(MINERIA) src/gestos.c src/mezcla.c src/partida.c $(PANTALLAS)
PROG_HDR = programa/programa.h programa/cartel.h programa/video.h $(addprefix programa/,ajustes.h ampliar.h letras.h mods.h mineria.h pruebas_mineria.h red.h texthooker.h vivo.h muestras.h) $(MINERIA_HDR) src/gestos.h src/mezcla.h src/wav.h src/partida.h src/pantalla.h $(PANTALLAS_HDR) terceros/pl_mpeg.h
PROG_LIBS = $(FT_CFLAGS) $(shell pkg-config --cflags --libs sdl3 vorbisfile) $(FT_LIBS) $(SHADERC_FLAGS) -lz -lm
programa: xuse-rt
xuse-rt: $(PROG) $(PROG_HDR) $(MOTOR_OBJ) $(PANT) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ $(PROG) $(PANT) $(MOTOR_OBJ) $(PROG_LIBS)
build/asan/xuse-rt: $(PROG) $(PROG_HDR) $(ASAN_MOTOR_OBJ) $(PANT) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ $(PROG) $(PANT) $(ASAN_MOTOR_OBJ) $(PROG_LIBS)
# las opciones y el menu, por su efecto en el programa entero; hace falta el juego (y SDL3 y vorbisfile, si no se saltea)
PRUEBA_OPC = tools/prueba_opciones.c $(filter-out programa/main.c,$(PROG)) $(PANT)
CON_SDL := $(shell pkg-config --exists sdl3 vorbisfile && echo 1)
prueba_opciones: $(PRUEBA_OPC) programa/main.c $(PROG_HDR) $(MOTOR_OBJ) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ $(PRUEBA_OPC) $(MOTOR_OBJ) $(PROG_LIBS)
build/asan/prueba_opciones: $(PRUEBA_OPC) programa/main.c $(PROG_HDR) $(ASAN_MOTOR_OBJ) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ $(PRUEBA_OPC) $(ASAN_MOTOR_OBJ) $(PROG_LIBS)
ifeq ($(CON_SDL),1)
ifdef JUEGO
test: probar_opciones
asan: probar_opciones_asan
endif
endif
probar_opciones: prueba_opciones
	seq 0 9 | $(SIN_NADA) xargs -P 5 -I{} sh -c 'mkdir -p build/datos_opc/{} && ./prueba_opciones "$$1" build/datos_opc/{} {}' _ "$(JUEGO)"
probar_opciones_asan: build/asan/prueba_opciones
	seq 0 9 | $(SIN_NADA) xargs -P 5 -I{} sh -c 'mkdir -p build/datos_opc_asan/{} && ./build/asan/prueba_opciones "$$1" build/datos_opc_asan/{} {}' _ "$(JUEGO)"

prueba_mezcla: tools/prueba_mezcla.c src/mezcla.c src/mods.c src/mezcla.h src/mods.h
	$(CC) $(CFLAGS) -o $@ tools/prueba_mezcla.c src/mezcla.c src/mods.c $(shell pkg-config --cflags --libs vorbisfile) -lm

prueba_partida: tools/prueba_partida.c src/partida.c src/partida.h src/mezcla.c src/mezcla.h $(MOTOR_OBJ)
	$(CC) $(CFLAGS) -o $@ tools/prueba_partida.c src/partida.c src/mezcla.c $(MOTOR_OBJ) $(shell pkg-config --cflags --libs vorbisfile) -lz -lm
build/asan/prueba_partida: tools/prueba_partida.c src/partida.c src/partida.h src/mezcla.c src/mezcla.h $(ASAN_MOTOR_OBJ)
	$(CC) $(ASAN_FLAGS) -o $@ tools/prueba_partida.c src/partida.c src/mezcla.c $(ASAN_MOTOR_OBJ) $(shell pkg-config --cflags --libs vorbisfile) -lz -lm
prueba_video: tools/prueba_video.c programa/video.c src/mods.c src/mods.h programa/video.h terceros/pl_mpeg.h
	$(CC) $(CFLAGS) -o $@ tools/prueba_video.c programa/video.c src/mods.c $(shell pkg-config --cflags --libs sdl3) -lm
# make probar_programa JUEGO=...: sonido, partidas, videos y el programa entero sin ventana ni placa de sonido
SIN_NADA = SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_RENDER_DRIVER=software
probar_programa: xuse-rt prueba_mezcla prueba_partida prueba_video
	mkdir -p build/datos
	./prueba_mezcla "$(JUEGO)/HD" "$(JUEGO)/CD"
	./prueba_partida "$(JUEGO)/HD/CDFiles" build/datos/paso.xrt
	p=; for i in 0 1 2; do ./prueba_video "$(JUEGO)/HD/mv000$$i.bin" & p="$$p $$!"; done; mal=0; for q in $$p; do wait $$q || mal=1; done; exit $$mal
	p=; for i in 1 2 3; do mkdir -p build/datos/s$$i; $(SIN_NADA) ./xuse-rt --datos build/datos/s$$i --semilla $$i --prueba 4000 "$(JUEGO)" & p="$$p $$!"; done; \
	for i in tools/comparar/guiones/solo_xuse_rt/*.txt; do d=build/datos/$$(basename $$i .txt); mkdir -p $$d; $(SIN_NADA) ./xuse-rt --datos $$d --entrada $$i "$(JUEGO)" & p="$$p $$!"; done; \
	mkdir -p build/datos/f4; $(SIN_NADA) ./xuse-rt --datos build/datos/f4 --probar-f4 "$(JUEGO)" & p="$$p $$!"; mal=0; for q in $$p; do wait $$q || mal=1; done; exit $$mal

# textos en UTF-8 y archivos sueltos (docs/mods.md); con vorbisfile, tambien los sonidos
PRUEBA_MODS = tools/prueba_mods.c src/mineria.c src/grabar.c src/partida.c $(PANT) src/pant_guardar.c src/pant_historial.c $(if $(CON_SDL),src/mezcla.c)
MODS_LIBS = $(FT_LIBS) $(if $(CON_SDL),-DCON_SONIDO $(shell pkg-config --cflags --libs vorbisfile)) -lz -lm
prueba_mods: $(PRUEBA_MODS) $(PANT_HDR) $(PANTALLAS_HDR) $(MINERIA_HDR) $(DIBUJO_HDR) $(MOTOR_HDR) src/partida.h $(MOTOR_OBJ)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ $(PRUEBA_MODS) $(MOTOR_OBJ) $(MODS_LIBS)
build/asan/prueba_mods: $(PRUEBA_MODS) $(PANT_HDR) $(PANTALLAS_HDR) $(MINERIA_HDR) $(DIBUJO_HDR) $(MOTOR_HDR) src/partida.h $(ASAN_MOTOR_OBJ)
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ $(PRUEBA_MODS) $(ASAN_MOTOR_OBJ) $(MODS_LIBS)
probar_mods: prueba_mods
	mkdir -p build/prueba_mods
	./prueba_mods $(if $(JUEGO),"$(JUEGO)/HD") 2>build/prueba_mods/avisos.txt || { tail -20 build/prueba_mods/avisos.txt; exit 1; }
	python3 -I tools/prueba_traducir.py $(if $(JUEGO),"$(JUEGO)")
	python3 -I tools/prueba_guion_py.py $(if $(JUEGO),"$(JUEGO)")
# make probar_vivo JUEGO=...: el editor en vivo (guion.py vivo) con el juego y su pagina, sin ventana. La pagina, si hay un navegador de la familia de Chromium
probar_vivo: xuse-rt
	python3 tools/probar_vivo.py ./xuse-rt
	python3 tools/probar_pagina.py ./xuse-rt
probar_vivo_asan: build/asan/xuse-rt
	python3 tools/probar_vivo.py build/asan/xuse-rt
probar_mods_asan: build/asan/prueba_mods
	mkdir -p build/prueba_mods
	./build/asan/prueba_mods $(if $(JUEGO),"$(JUEGO)/HD") 2>build/prueba_mods/avisos.txt || { tail -20 build/prueba_mods/avisos.txt; exit 1; }
test: probar_mods
asan: probar_mods_asan

# make probar_mineria JUEGO=...: el texthooker con un cliente de verdad y los filtros, sin ventana
probar_mineria: xuse-rt
	mkdir -p build/datos
	python3 -I tools/probar_texthooker.py ./xuse-rt
	for t in 1920x1080 2560x1440; do ./xuse-rt --datos build/datos --probar-filtros $$t "$(JUEGO)" || exit 1; done

# make fotos JUEGO=... FOTOS=carpeta: nuestro dibujo contra cuadros del original
fotos: comparar_fotos
	./comparar_fotos "$(JUEGO)/HD" $(FOTOS)/*.fot

# make comparar JUEGO=... TRAZAS=carpeta: nuestro interprete contra trazas del original (tools/comparar/README.md)
comparar: comparar_traza
	./comparar_traza "$(JUEGO)/HD/CDFiles" $(TRAZAS)/*.trz

test: manifiesto corromper prueba_guion prueba_ops prueba_texto prueba_ui prueba_lectura prueba_guardar prueba_mineria prueba_paginas prueba_nitido prueba_tamano
	./corromper $(JUEGO)
	./prueba_ops
	./prueba_texto
	./prueba_nitido
	./prueba_ui
	./prueba_guardar
	./prueba_lectura
	./prueba_mineria
ifdef JUEGO
	./prueba_ui "$(JUEGO)/HD"
	./prueba_guardar "$(JUEGO)/HD"
	./prueba_lectura "$(JUEGO)/HD"
	./prueba_mineria "$(JUEGO)/HD/CDFiles"
	./manifiesto "$(JUEGO)" > /dev/null
	./prueba_paginas "$(JUEGO)/HD/CDFiles"
	./prueba_tamano "$(JUEGO)/HD" "$(XUSE_FUENTE)"
	./prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./prueba_guion "$(JUEGO)/HD/CDFiles"
endif

asan: build/asan/manifiesto build/asan/corromper build/asan/prueba_guion build/asan/prueba_ops build/asan/prueba_texto build/asan/prueba_ui build/asan/prueba_lectura build/asan/prueba_guardar build/asan/prueba_mineria build/asan/prueba_paginas build/asan/prueba_nitido build/asan/prueba_tamano
	./build/asan/corromper $(JUEGO)
	./build/asan/prueba_ops
	./build/asan/prueba_texto
	./build/asan/prueba_nitido
	./build/asan/prueba_ui
	./build/asan/prueba_guardar
	./build/asan/prueba_lectura
	./build/asan/prueba_mineria
ifdef JUEGO
	./build/asan/prueba_ui "$(JUEGO)/HD"
	./build/asan/prueba_guardar "$(JUEGO)/HD"
	./build/asan/prueba_lectura "$(JUEGO)/HD"
	./build/asan/prueba_mineria "$(JUEGO)/HD/CDFiles"
	./build/asan/manifiesto "$(JUEGO)" > /dev/null
	./build/asan/prueba_paginas "$(JUEGO)/HD/CDFiles"
	./build/asan/prueba_tamano "$(JUEGO)/HD" "$(XUSE_FUENTE)" 7
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles"
endif

clean:
	rm -rf build manifiesto corromper prueba_guion prueba_ops prueba_texto prueba_ui prueba_lectura prueba_guardar comparar_traza comparar_fotos xuse-rt prueba_mezcla prueba_partida prueba_video prueba_opciones prueba_mineria prueba_mods prueba_paginas prueba_gestos prueba_fuente prueba_movil prueba_nitido prueba_tamano

.PHONY: probar_vivo probar_vivo_asan probar_mods probar_mods_asan probar_opciones probar_opciones_asan all programa probar_programa probar_mineria comparar fotos test asan clean

# Windows (docs/windows.md): make windows, make probar_windows
include win/win.mk

# Android (docs/android.md): make android, make probar_bionic
include android/android.mk
