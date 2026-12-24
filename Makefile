CC ?= gcc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra
TOOLS_CFLAGS = $(CFLAGS) -D_POSIX_C_SOURCE=200809L
ASAN_FLAGS = -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

LIB_SRC = src/bin.c src/xarc.c src/gaf.c src/cd.c
LIB_HDR = src/bin.h src/xarc.h src/gaf.h src/cd.h
MOTOR_SRC = src/guion.c src/tareas.c src/interp.c src/capas.c src/modulos.c $(wildcard src/ops_*.c)
MOTOR_HDR = src/xuse.h src/modulos.h src/curva.h src/ops.h src/cd.h
MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/%.o) build/cd.o build/xarc.o build/bin.o
ASAN_MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/asan/%.o) build/asan/cd.o build/asan/xarc.o build/asan/bin.o
LIB_OBJ = $(LIB_SRC:src/%.c=build/%.o)
ASAN_LIB_OBJ = $(LIB_SRC:src/%.c=build/asan/%.o)

all: manifiesto corromper prueba_guion prueba_ops comparar_traza comparar_fotos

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

DIBUJO = src/dibujo.c src/escala.c src/trans.c src/lienzo.c src/filtro.c src/png.c src/imagen.c src/gaf.c src/efectos.c src/xarc.c src/bin.c
DIBUJO_HDR = src/efectos.h src/curva.h src/dibujo.h src/escala.h src/trans.h src/trans_tiempo.h src/lienzo.h src/filtro.h src/png.h src/imagen.h src/gaf.h src/xarc.h
comparar_fotos: tools/comparar/comparar_fotos.c tools/comparar/fotos.h $(DIBUJO) $(DIBUJO_HDR)
	$(CC) $(CFLAGS) -o $@ tools/comparar/comparar_fotos.c $(DIBUJO) -lz -lm

build/asan/comparar_fotos: tools/comparar/comparar_fotos.c tools/comparar/fotos.h $(DIBUJO) $(DIBUJO_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -o $@ tools/comparar/comparar_fotos.c $(DIBUJO) -lz -lm

PANT = src/pantalla.c $(filter-out src/xarc.c src/bin.c,$(DIBUJO))
comparar_traza: $(MOTOR_OBJ) tools/comparar/comparar_traza.c tools/comparar/fotos.h src/pantalla.h $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ tools/comparar/comparar_traza.c $(PANT) $(MOTOR_OBJ) -lz -lm

build/asan/comparar_traza: $(ASAN_MOTOR_OBJ) tools/comparar/comparar_traza.c tools/comparar/fotos.h src/pantalla.h $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ tools/comparar/comparar_traza.c $(PANT) $(ASAN_MOTOR_OBJ) -lz -lm

# El programa con ventana: necesita SDL3 y vorbisfile. Aparte de `all` para que el resto compile sin ellos.
PROG = programa/main.c programa/video.c src/mezcla.c src/partida.c
PROG_HDR = programa/video.h src/mezcla.h src/partida.h src/pantalla.h terceros/pl_mpeg.h
PROG_LIBS = $(shell pkg-config --cflags --libs sdl3 vorbisfile) -lz -lm
programa: xuse-rt
xuse-rt: $(PROG) $(PROG_HDR) $(MOTOR_OBJ) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ $(PROG) $(PANT) $(MOTOR_OBJ) $(PROG_LIBS)
build/asan/xuse-rt: $(PROG) $(PROG_HDR) $(ASAN_MOTOR_OBJ) $(PANT) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ $(PROG) $(PANT) $(ASAN_MOTOR_OBJ) $(PROG_LIBS)
prueba_mezcla: tools/prueba_mezcla.c src/mezcla.c src/mezcla.h
	$(CC) $(CFLAGS) -o $@ tools/prueba_mezcla.c src/mezcla.c $(shell pkg-config --cflags --libs vorbisfile) -lm

prueba_partida: tools/prueba_partida.c src/partida.c src/partida.h src/mezcla.c src/mezcla.h $(MOTOR_OBJ)
	$(CC) $(CFLAGS) -o $@ tools/prueba_partida.c src/partida.c src/mezcla.c $(MOTOR_OBJ) $(shell pkg-config --cflags --libs vorbisfile) -lz -lm
build/asan/prueba_partida: tools/prueba_partida.c src/partida.c src/partida.h src/mezcla.c src/mezcla.h $(ASAN_MOTOR_OBJ)
	$(CC) $(ASAN_FLAGS) -o $@ tools/prueba_partida.c src/partida.c src/mezcla.c $(ASAN_MOTOR_OBJ) $(shell pkg-config --cflags --libs vorbisfile) -lz -lm
prueba_video: tools/prueba_video.c programa/video.c programa/video.h terceros/pl_mpeg.h
	$(CC) $(CFLAGS) -o $@ tools/prueba_video.c programa/video.c $(shell pkg-config --cflags --libs sdl3) -lm
# make probar_programa JUEGO=...: sonido, partidas, videos y el programa entero sin ventana ni placa de sonido
SIN_NADA = SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_RENDER_DRIVER=software
probar_programa: xuse-rt prueba_mezcla prueba_partida prueba_video
	mkdir -p build/datos
	./prueba_mezcla "$(JUEGO)/HD" "$(JUEGO)/CD"
	./prueba_partida "$(JUEGO)/HD/CDFiles" build/datos/paso.xrt
	for i in 0 1 2; do ./prueba_video "$(JUEGO)/HD/mv000$$i.bin" || exit 1; done
	for i in 1 2 3; do $(SIN_NADA) ./xuse-rt --datos build/datos --semilla $$i --prueba 4000 "$(JUEGO)" || exit 1; done

# make fotos JUEGO=... FOTOS=carpeta: nuestro dibujo contra cuadros del original
fotos: comparar_fotos
	./comparar_fotos "$(JUEGO)/HD" $(FOTOS)/*.fot

# make comparar JUEGO=... TRAZAS=carpeta: nuestro interprete contra trazas del original (tools/comparar/README.md)
comparar: comparar_traza
	./comparar_traza "$(JUEGO)/HD/CDFiles" $(TRAZAS)/*.trz

test: manifiesto corromper prueba_guion prueba_ops
	./corromper $(JUEGO)
	./prueba_ops
ifdef JUEGO
	./manifiesto "$(JUEGO)" > /dev/null
	./prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./prueba_guion "$(JUEGO)/HD/CDFiles"
endif

asan: build/asan/manifiesto build/asan/corromper build/asan/prueba_guion build/asan/prueba_ops
	./build/asan/corromper $(JUEGO)
	./build/asan/prueba_ops
ifdef JUEGO
	./build/asan/manifiesto "$(JUEGO)" > /dev/null
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles"
endif

clean:
	rm -rf build manifiesto corromper prueba_guion prueba_ops comparar_traza comparar_fotos xuse-rt prueba_mezcla prueba_partida prueba_video

.PHONY: all programa probar_programa comparar fotos test asan clean
