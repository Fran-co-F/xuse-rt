CC ?= gcc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra
TOOLS_CFLAGS = $(CFLAGS) -D_POSIX_C_SOURCE=200809L
ASAN_FLAGS = -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

LIB_SRC = src/bin.c src/xarc.c src/gaf.c src/cd.c
LIB_HDR = src/bin.h src/xarc.h src/gaf.h src/cd.h
MOTOR_SRC = src/guion.c src/tareas.c src/interp.c src/capas.c $(wildcard src/ops_*.c)
MOTOR_HDR = src/xuse.h src/ops.h src/cd.h
MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/%.o) build/cd.o
ASAN_MOTOR_OBJ = $(MOTOR_SRC:src/%.c=build/asan/%.o) build/asan/cd.o
LIB_OBJ = $(LIB_SRC:src/%.c=build/%.o)
ASAN_LIB_OBJ = $(LIB_SRC:src/%.c=build/asan/%.o)

all: manifiesto corromper prueba_guion comparar_traza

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
	$(CC) $(CFLAGS) -o $@ $^

build/asan/prueba_guion.o: tools/prueba_guion.c $(MOTOR_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) -c -o $@ $<

build/asan/prueba_guion: $(ASAN_MOTOR_OBJ) build/asan/prueba_guion.o
	$(CC) $(ASAN_FLAGS) -o $@ $^

comparar_traza: $(MOTOR_OBJ) tools/comparar/comparar_traza.c $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ tools/comparar/comparar_traza.c $(MOTOR_OBJ)

build/asan/comparar_traza: $(ASAN_MOTOR_OBJ) tools/comparar/comparar_traza.c $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ tools/comparar/comparar_traza.c $(ASAN_MOTOR_OBJ)

# make comparar JUEGO=... TRAZAS=carpeta: nuestro interprete contra trazas del original (tools/comparar/README.md)
comparar: comparar_traza
	./comparar_traza "$(JUEGO)/HD/CDFiles" $(TRAZAS)/*.trz

test: manifiesto corromper prueba_guion
	./corromper $(JUEGO)
ifdef JUEGO
	./manifiesto "$(JUEGO)" > /dev/null
	./prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./prueba_guion "$(JUEGO)/HD/CDFiles"
endif

asan: build/asan/manifiesto build/asan/corromper build/asan/prueba_guion
	./build/asan/corromper $(JUEGO)
ifdef JUEGO
	./build/asan/manifiesto "$(JUEGO)" > /dev/null
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles" registros
	./build/asan/prueba_guion "$(JUEGO)/HD/CDFiles"
endif

clean:
	rm -rf build manifiesto corromper prueba_guion comparar_traza

.PHONY: all comparar test asan clean
