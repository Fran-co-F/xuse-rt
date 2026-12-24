# xuse-rt.apk (arm64-v8a y x86_64), desde Linux y sin gradle. Antes, una vez: tools/deps_android.sh. Ver docs/android.md.
#   make android                      deja dist/xuse-rt.apk, firmado con una clave de prueba propia de esta maquina
#   make probar_bionic JUEGO=...      las pruebas sin SDL, compiladas para Android x86_64 y corridas aca: el mismo procesador y kernel, la libc de Android
# ANDROID_NDK_HOME y ANDROID_HOME, como en tools/local.sh.example
AND = terceros/android
AND_API = 24
AND_ABIS = arm64-v8a x86_64
AND_TC = $(ANDROID_NDK_HOME)/toolchains/llvm/prebuilt/linux-x86_64/bin
AND_BT = $(ANDROID_HOME)/build-tools/35.0.0
AND_JAR = $(ANDROID_HOME)/platforms/android-35/android.jar
AND_CLAVE = $(AND)/prueba.keystore
AND_arm64-v8a = aarch64-linux-android$(AND_API)
AND_x86_64 = x86_64-linux-android$(AND_API)
# las cuentas con decimales, como en Linux: sin juntar multiplicacion y suma, que en ARM es lo normal y cambia el ultimo bit
AND_CFLAGS = -std=c11 -O2 -fPIC -ffp-contract=off -ffunction-sections -fdata-sections -Wall -Wextra -MMD -MP -DXUSE_FREETYPE
AND_SRC = $(PROG) $(PANT) $(MOTOR_SRC) src/cd.c src/xarc.c src/bin.c src/mods.c src/cadena.c programa/android.c programa/rutas.c
AND_PRUEBAS = manifiesto corromper prueba_guion prueba_ops prueba_texto prueba_ui prueba_guardar prueba_lectura prueba_mineria prueba_mezcla prueba_partida prueba_gestos prueba_fuente prueba_mods
AND_HDR = $(AND)/sdl/prefab/modules/SDL3-Headers/include

define AND_ABI
AND_SHADERC_$(1) := $$(wildcard $(AND)/$(1)/lib/libshaderc_combined.a)
build/android/$(1)/%.o: %.c | $(AND)/$(1)/lib/libfreetype.a
	@mkdir -p $$(@D)
	$(AND_TC)/$(AND_$(1))-clang $(AND_CFLAGS) $$(if $$(AND_SHADERC_$(1)),-DXUSE_SHADERC) -I$(AND)/$(1)/include -I$(AND)/$(1)/include/freetype2 -I$(AND_HDR) \
	    $$(if $$(filter programa/main.c,$$<),-DSDL_main=xuse_principal) $$(if $$(filter tools/manifiesto.c,$$<),-D_POSIX_C_SOURCE=200809L) -c -o $$@ $$<
build/android/$(1)/programa/ampliar.o: $$(AND_SHADERC_$(1))
$(AND)/$(1)/lib/libfreetype.a:
	@echo "faltan las dependencias: corre antes tools/deps_android.sh" >&2; exit 1
build/android/apk/lib/$(1)/libmain.so: $(AND_SRC:%.c=build/android/$(1)/%.o)
	@mkdir -p $$(@D)
	$(AND_TC)/$(AND_$(1))-clang++ -shared -static-libstdc++ -s -o $$@ $$^ -Wl,--wrap=fopen,--wrap=SDL_CreateWindow -Wl,--gc-sections,--exclude-libs,ALL,-Bsymbolic,--no-undefined \
	    -Wl,-z,max-page-size=16384 -L$(AND)/$(1)/lib -lvorbisfile -lvorbis -logg -lfreetype $$(AND_SHADERC_$(1)) -L$(AND)/sdl/prefab/modules/SDL3-shared/libs/android.$(1) -lSDL3 -lz -lm
	cp $(AND)/sdl/prefab/modules/SDL3-shared/libs/android.$(1)/libSDL3.so $$(@D)/
endef
$(foreach a,$(AND_ABIS),$(eval $(call AND_ABI,$(a))))

android: dist/xuse-rt.apk
$(AND_CLAVE):
	keytool -genkeypair -keystore $@ -storepass android -keypass android -alias xuse-rt -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=xuse-rt (prueba)"
dist/xuse-rt.apk: $(AND_ABIS:%=build/android/apk/lib/%/libmain.so) android/AndroidManifest.xml $(AND_CLAVE) $(shell find android/res -type f) $(wildcard shaders/*)
	mkdir -p build/android/dex build/android/assets/licencias build/android/assets/shaders dist
	cp shaders/* build/android/assets/shaders/; (cd shaders && ls *.glsl) > build/android/assets/shaders/lista.txt; cp $(AND)/licencias/*.txt build/android/assets/licencias/
	$(AND_BT)/aapt2 compile --dir android/res -o build/android/res.zip
	$(AND_BT)/aapt2 link -o build/android/base.apk --manifest android/AndroidManifest.xml -I $(AND_JAR) -A build/android/assets \
	    --min-sdk-version $(AND_API) --target-sdk-version 35 build/android/res.zip
	$(AND_BT)/d8 --release --min-api $(AND_API) --lib $(AND_JAR) --output build/android/dex $(AND)/sdl/classes.jar
	cd build/android/dex && zip -q ../base.apk classes.dex
	cd build/android/apk && zip -q -r ../base.apk lib
	$(AND_BT)/zipalign -f 4 build/android/base.apk build/android/alineada.apk
	$(AND_BT)/apksigner sign --ks $(AND_CLAVE) --ks-pass pass:android --ks-key-alias xuse-rt --out $@ build/android/alineada.apk

# ejecutables estaticos: llevan adentro la libc de Android y no necesitan un sistema Android alrededor
build/android/x86_64/libtodo.a: $(patsubst %.c,build/android/x86_64/%.o,$(filter-out programa/%,$(AND_SRC)) src/gaf.c tools/sha256.c programa/rutas.c)
	$(AND_TC)/llvm-ar rcs $@ $^
AND_ESTATICO = $(AND_TC)/$(AND_x86_64)-clang -static -o $@ $^ -L$(AND)/x86_64/lib -lvorbisfile -lvorbis -logg -lfreetype -lz -lm
$(AND_PRUEBAS:%=build/android/bionic/%): build/android/bionic/%: build/android/x86_64/tools/%.o build/android/x86_64/libtodo.a
	@mkdir -p $(@D)
	$(AND_ESTATICO)
build/android/bionic/comparar_traza: build/android/x86_64/tools/comparar/comparar_traza.o build/android/x86_64/libtodo.a
	@mkdir -p $(@D)
	$(AND_ESTATICO)
pruebas_bionic: $(AND_PRUEBAS:%=build/android/bionic/%) build/android/bionic/comparar_traza
probar_bionic: pruebas_bionic
	sh tools/probar_bionic.sh build/android/bionic "$(JUEGO)"

# los dedos y el ciclo de vida, en Linux: la traduccion de gestos sola, y despues el programa entero con eventos simulados (hace falta el juego)
GESTOS = src/gestos.c programa/rutas.c
prueba_gestos: tools/prueba_gestos.c $(GESTOS) src/gestos.h programa/rutas.h src/xuse.h
	$(CC) $(CFLAGS) -o $@ tools/prueba_gestos.c $(GESTOS) -lm
build/asan/prueba_gestos: tools/prueba_gestos.c $(GESTOS) src/gestos.h programa/rutas.h src/xuse.h | build/asan
	$(CC) $(ASAN_FLAGS) -o $@ tools/prueba_gestos.c $(GESTOS) -lm
PRUEBA_MOVIL = tools/prueba_movil.c $(filter-out programa/main.c,$(PROG)) $(PANT)
prueba_movil: $(PRUEBA_MOVIL) programa/main.c $(PROG_HDR) $(MOTOR_OBJ) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(CFLAGS) -o $@ $(PRUEBA_MOVIL) $(MOTOR_OBJ) $(PROG_LIBS)
build/asan/prueba_movil: $(PRUEBA_MOVIL) programa/main.c $(PROG_HDR) $(ASAN_MOTOR_OBJ) $(PANT_HDR) $(DIBUJO_HDR) $(MOTOR_HDR)
	$(CC) $(ASAN_FLAGS) -o $@ $(PRUEBA_MOVIL) $(ASAN_MOTOR_OBJ) $(PROG_LIBS)
prueba_fuente: tools/prueba_fuente.c $(TEXTO_SRC) $(TEXTO_HDR)
	$(CC) $(CFLAGS) $(FT_CFLAGS) -o $@ tools/prueba_fuente.c $(TEXTO_SRC) $(FT_LIBS)
build/asan/prueba_fuente: tools/prueba_fuente.c $(TEXTO_SRC) $(TEXTO_HDR) | build/asan
	$(CC) $(ASAN_FLAGS) $(FT_CFLAGS) -o $@ tools/prueba_fuente.c $(TEXTO_SRC) $(FT_LIBS)
# la misma familia que trae Android, si esta en esta PC (paquete noto-fonts-cjk)
NOTO := $(firstword $(wildcard /usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc))
test: probar_gestos
asan: probar_gestos_asan
probar_gestos: prueba_gestos $(if $(and $(NOTO),$(FT_LIBS)),prueba_fuente)
	mkdir -p build/rutas; ./prueba_gestos build/rutas
	$(if $(and $(NOTO),$(FT_LIBS)),./prueba_fuente $(NOTO) $(XUSE_FUENTE))
probar_gestos_asan: build/asan/prueba_gestos $(if $(and $(NOTO),$(FT_LIBS)),build/asan/prueba_fuente)
	mkdir -p build/asan/rutas; ./build/asan/prueba_gestos build/asan/rutas
	$(if $(and $(NOTO),$(FT_LIBS)),./build/asan/prueba_fuente $(NOTO) $(XUSE_FUENTE))
ifeq ($(CON_SDL),1)
ifdef JUEGO
test: probar_movil
asan: probar_movil_asan
endif
endif
probar_movil: prueba_movil
	mkdir -p build/datos_movil; $(SIN_NADA) ./prueba_movil "$(JUEGO)" build/datos_movil
probar_movil_asan: build/asan/prueba_movil
	mkdir -p build/datos_movil_asan; $(SIN_NADA) ./build/asan/prueba_movil "$(JUEGO)" build/datos_movil_asan

-include $(shell find build/android -name '*.d' 2>/dev/null)
.PHONY: android pruebas_bionic probar_bionic probar_gestos probar_gestos_asan probar_movil probar_movil_asan
