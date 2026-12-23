CC ?= gcc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra
TOOLS_CFLAGS = $(CFLAGS) -D_POSIX_C_SOURCE=200809L
ASAN_FLAGS = -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer

LIB_SRC = src/bin.c src/xarc.c src/gaf.c src/cd.c
LIB_HDR = src/bin.h src/xarc.h src/gaf.h src/cd.h
LIB_OBJ = $(LIB_SRC:src/%.c=build/%.o)
ASAN_LIB_OBJ = $(LIB_SRC:src/%.c=build/asan/%.o)

all: manifiesto corromper

build:
	mkdir -p build

build/asan:
	mkdir -p build/asan

build/%.o: src/%.c $(LIB_HDR) | build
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

build/asan/%.o: src/%.c $(LIB_HDR) | build/asan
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

test: manifiesto corromper
	./corromper $(JUEGO)
ifdef JUEGO
	./manifiesto "$(JUEGO)" > /dev/null
endif

asan: build/asan/manifiesto build/asan/corromper
	./build/asan/corromper $(JUEGO)
ifdef JUEGO
	./build/asan/manifiesto "$(JUEGO)" > /dev/null
endif

clean:
	rm -rf build manifiesto corromper

.PHONY: all test asan clean
