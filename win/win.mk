# xuse-rt.exe para Windows de 64 bits, desde Linux con mingw-w64. Antes, una vez: tools/deps_win.sh. Ver docs/windows.md.
#   make windows                       deja dist/xuse-rt-windows/, lista para copiar
#   make probar_windows JUEGO=...      la prueba con Wine, sin ventana y con un prefijo propio
WIN = terceros/win64
WIN_T = x86_64-w64-mingw32-
WIN_DIST = dist/xuse-rt-windows
WIN_CFLAGS = -std=c11 -O2 -Wall -Wextra -MMD -MP -DXUSE_FREETYPE -I$(WIN)/include -I$(WIN)/include/freetype2 -I$(WIN)/sdl/x86_64-w64-mingw32/include
WIN_SHADERC := $(wildcard $(WIN)/lib/libshaderc_combined.a)
ifneq ($(WIN_SHADERC),)
WIN_CFLAGS += -DXUSE_SHADERC
WIN_SHADERC += -lstdc++
endif
# --wrap: programa/windows.c. --stack: 8 MB como en Linux (lo normal ahi es 1 o 2); vale tambien para los hilos
WIN_LDFLAGS = -s -static -static-libgcc -Wl,--wrap=fopen,--wrap=rename,--wrap=remove,--wrap=getenv -Wl,--stack,8388608
WIN_LIBS = -L$(WIN)/lib -lvorbisfile -lvorbis -logg -lfreetype -lz $(WIN)/sdl/x86_64-w64-mingw32/lib/libSDL3.dll.a $(WIN_SHADERC) -lws2_32 -lm
WIN_COMUN = build/win/programa/windows.o build/win/recursos.o
WIN_PROG = $(PROG:%.c=build/win/%.o) $(PANT:%.c=build/win/%.o) $(WIN_MOTOR)
WIN_MOTOR = $(MOTOR_SRC:%.c=build/win/%.o) build/win/src/cd.o build/win/src/xarc.o build/win/src/bin.o

build/win/%.o: %.c | $(WIN)/lib/libz.a
	@mkdir -p $(@D)
	$(WIN_T)gcc $(WIN_CFLAGS) $(if $(filter tools/%,$<),-DSDL_MAIN_HANDLED) $(if $(filter tools/manifiesto.c,$<),-D_POSIX_C_SOURCE=200809L) -c -o $@ $<
build/win/programa/ampliar.o: $(wildcard $(WIN)/lib/libshaderc_combined.a)
$(WIN)/lib/libz.a:
	@echo "faltan las dependencias: corre antes tools/deps_win.sh" >&2; exit 1
build/win/recursos.o: win/xuse-rt.rc win/xuse-rt.manifest
	@mkdir -p $(@D)
	$(WIN_T)windres -I win -O coff -o $@ $<

windows: $(WIN_DIST)/xuse-rt.exe
$(WIN_DIST)/xuse-rt.exe: $(WIN_PROG) $(WIN_COMUN) $(wildcard shaders/*) win/LEEME.txt win/licencias.txt
	rm -rf $(WIN_DIST); mkdir -p $(WIN_DIST)/licencias
	cp $(WIN)/sdl/x86_64-w64-mingw32/bin/SDL3.dll $(WIN_DIST)/
	cp -r shaders $(WIN_DIST)/
	cp $(WIN)/licencias/*.txt $(WIN_DIST)/licencias/; cp win/licencias.txt $(WIN_DIST)/licencias/otras.txt
	sed 's/$$/\r/' win/LEEME.txt > $(WIN_DIST)/LEEME.txt
	$(WIN_T)gcc -mwindows $(WIN_LDFLAGS) -o $@ $(WIN_PROG) $(WIN_COMUN) $(WIN_LIBS)

# las pruebas de make test y make probar_programa, cada una con todo lo que podria usar: el enlazador saca lo que sobra
WIN_PRUEBAS = manifiesto corromper prueba_guion prueba_ops prueba_texto prueba_ui prueba_guardar prueba_lectura prueba_mineria prueba_mezcla prueba_partida prueba_video prueba_opciones prueba_movil comparar_traza comparar_fotos
WIN_EXES = $(WIN_PRUEBAS:%=build/win/%.exe)
build/win/libtodo.a: $(filter-out build/win/programa/main.o,$(WIN_PROG)) build/win/src/gaf.o build/win/tools/sha256.o
	rm -f $@; $(WIN_T)ar rcs $@ $^
$(filter-out build/win/comparar_%,$(WIN_EXES)): build/win/%.exe: build/win/tools/%.o build/win/libtodo.a $(WIN_COMUN) | build/win/SDL3.dll
	$(WIN_T)gcc $(WIN_LDFLAGS) -o $@ $< $(WIN_COMUN) build/win/libtodo.a $(WIN_LIBS)
$(filter build/win/comparar_%,$(WIN_EXES)): build/win/%.exe: build/win/tools/comparar/%.o build/win/libtodo.a $(WIN_COMUN) | build/win/SDL3.dll
	$(WIN_T)gcc $(WIN_LDFLAGS) -o $@ $< $(WIN_COMUN) build/win/libtodo.a $(WIN_LIBS)
build/win/SDL3.dll:
	@mkdir -p $(@D)
	cp $(WIN)/sdl/x86_64-w64-mingw32/bin/SDL3.dll $@
pruebas_windows: $(WIN_EXES)
probar_windows: windows pruebas_windows xuse-rt $(WIN_PRUEBAS)
	python3 -I tools/probar_windows.py

-include $(shell find build/win -name '*.d' 2>/dev/null)
.PHONY: windows pruebas_windows probar_windows
