#!/bin/sh
# Dependencias para compilar xuse-rt.exe desde Linux con mingw-w64, en terceros/win64/ (fuera de git). Ver docs/windows.md.
#
#   tools/deps_win.sh             # todo: SDL3 (la dll oficial), zlib, ogg, vorbis, FreeType y shaderc (estaticas)
#   SHADERC=0 tools/deps_win.sh   # sin shaderc: mucho mas rapido, pero sin los filtros bicubico y Anime4K
#
# Cada archivo es de una version fija y se comprueba con su SHA-256; si no coincide, no se usa. No instala nada en el sistema.
set -eu

T=x86_64-w64-mingw32
J=${J:-4}
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
DEST=$RAIZ/terceros/win64
DL=$DEST/descargas
OBRA=$DEST/obra
mkdir -p "$DL" "$DEST/licencias" "$DEST/include" "$DEST/lib"
for q in "$T-gcc" "$T-g++" cmake curl tar; do command -v "$q" > /dev/null || { echo "falta $q" >&2; exit 1; }; done

# De donde sale cada suma. SDL: la del release de GitHub. ogg y vorbis: SHA256SUMS de xiph.org. zlib: la publicada en zlib.net.
# FreeType: el mismo archivo en savannah.gnu.org y en sourceforge.net. shaderc: calculada al bajarlo de GitHub; los otros tres son
# los commits que pide su archivo DEPS.
SDL_V=3.4.22
SDL_SHA=ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0
ZLIB_V=1.4
ZLIB_SHA=4f11c512053d7bab8d9e9b89bde3575add3e4c50a383b42ef6cb837035fc5a7c
OGG_V=1.3.6
OGG_SHA=5c8253428e181840cd20d41f3ca16557a9cc04bad4a3d04cce84808677fa1061
VORBIS_V=1.3.7
VORBIS_SHA=b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b
FT_V=2.15.0
FT_SHA=93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5
SHADERC_V=2026.5
SHADERC_SHA=3fc77a44b18ab866009575675fb0cfd0c2953677d78d78e99b787f898c8b0d4b
GLSLANG_C=d1af4663be4afac702c852479b233a93272165b9
GLSLANG_SHA=74806a9792383a064bff66be49fa205aaef241a13b4fb517ccb3a41b0a089413
HEADERS_C=fb1379425b16e58dcbdda7be0f8604a7f5cdce78
HEADERS_SHA=392a1bdee677e72186fa1bebca50231bc66a3c266ea3288a8aec5f2ff61e0074
TOOLS_C=bae21b0eccf2959ae63addd37723403a30eb1070
TOOLS_SHA=a8dc95612d2d8f75b3b5a71030043f3bfb72e5038c446d6ca49a997b50482521

bajar() {   # url archivo sha256
    if [ ! -f "$DL/$2" ]; then curl -fL --retry 3 -o "$DL/$2.part" "$1"; mv "$DL/$2.part" "$DL/$2"; fi
    echo "$3  $DL/$2" | sha256sum -c --quiet -
}
abrir() {   # archivo carpeta: lo descomprime sin su primera carpeta
    rm -rf "$2"; mkdir -p "$2"; tar -xf "$DL/$1" -C "$2" --strip-components=1
}
paso() {    # registro, orden...: callado, salvo que falle
    R=$1; shift
    "$@" >> "$R" 2>&1 || { tail -40 "$R" >&2; echo "fallo: $*" >&2; exit 1; }
}
armar() {   # fuentes, y despues opciones de cmake propias
    F=$1; shift
    paso "$F.log" cmake -S "$F" -B "$F/_win" -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="$OBRA/mingw.cmake" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$DEST" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH="$DEST" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=OFF "$@"
    paso "$F.log" cmake --build "$F/_win" -j "$J"
}

rm -rf "$OBRA"; mkdir -p "$OBRA"
# -ffile-prefix-map: que los __FILE__ de las bibliotecas no se lleven la carpeta de quien compila
cat > "$OBRA/mingw.cmake" <<FIN
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER $T-gcc)
set(CMAKE_CXX_COMPILER $T-g++)
set(CMAKE_RC_COMPILER $T-windres)
set(CMAKE_C_FLAGS_INIT "-ffile-prefix-map=$OBRA=.")
set(CMAKE_CXX_FLAGS_INIT "-ffile-prefix-map=$OBRA=.")
set(CMAKE_FIND_ROOT_PATH /usr/$T "$DEST")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
FIN

echo "SDL $SDL_V"
bajar "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_V/SDL3-devel-$SDL_V-mingw.tar.gz" "SDL3-devel-$SDL_V-mingw.tar.gz" "$SDL_SHA"
abrir "SDL3-devel-$SDL_V-mingw.tar.gz" "$DEST/sdl"
cp "$DEST/sdl/LICENSE.txt" "$DEST/licencias/SDL3.txt"

echo "zlib $ZLIB_V"
bajar "https://github.com/madler/zlib/releases/download/v$ZLIB_V/zlib-$ZLIB_V.tar.xz" "zlib-$ZLIB_V.tar.xz" "$ZLIB_SHA"
abrir "zlib-$ZLIB_V.tar.xz" "$OBRA/zlib"
paso "$OBRA/zlib.log" make -C "$OBRA/zlib" -f win32/Makefile.gcc -j "$J" PREFIX="$T-" CFLAGS=-O2 libz.a
cp "$OBRA/zlib/zlib.h" "$OBRA/zlib/zconf.h" "$DEST/include/"; cp "$OBRA/zlib/libz.a" "$DEST/lib/"
cp "$OBRA/zlib/LICENSE" "$DEST/licencias/zlib.txt"

echo "ogg $OGG_V y vorbis $VORBIS_V"
bajar "https://downloads.xiph.org/releases/ogg/libogg-$OGG_V.tar.xz" "libogg-$OGG_V.tar.xz" "$OGG_SHA"
abrir "libogg-$OGG_V.tar.xz" "$OBRA/ogg"
armar "$OBRA/ogg" -DBUILD_TESTING=OFF -DINSTALL_DOCS=OFF
paso "$OBRA/ogg.log" cmake --install "$OBRA/ogg/_win"
bajar "https://downloads.xiph.org/releases/vorbis/libvorbis-$VORBIS_V.tar.xz" "libvorbis-$VORBIS_V.tar.xz" "$VORBIS_SHA"
abrir "libvorbis-$VORBIS_V.tar.xz" "$OBRA/vorbis"
armar "$OBRA/vorbis"
paso "$OBRA/vorbis.log" cmake --install "$OBRA/vorbis/_win"
cp "$OBRA/ogg/COPYING" "$DEST/licencias/libogg.txt"; cp "$OBRA/vorbis/COPYING" "$DEST/licencias/libvorbis.txt"

echo "FreeType $FT_V"
bajar "https://download.savannah.gnu.org/releases/freetype/freetype-$FT_V.tar.xz" "freetype-$FT_V.tar.xz" "$FT_SHA"
abrir "freetype-$FT_V.tar.xz" "$OBRA/freetype"
armar "$OBRA/freetype" -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
paso "$OBRA/freetype.log" cmake --install "$OBRA/freetype/_win"
cp "$OBRA/freetype/docs/FTL.TXT" "$DEST/licencias/freetype.txt"

if [ "${SHADERC:-1}" = 1 ]; then
    command -v python3 > /dev/null || { echo "falta python3 (lo usa SPIRV-Tools; si no, SHADERC=0)" >&2; exit 1; }
    echo "shaderc $SHADERC_V (tarda unos minutos)"
    S=$OBRA/shaderc
    bajar "https://codeload.github.com/google/shaderc/tar.gz/refs/tags/v$SHADERC_V" "shaderc-$SHADERC_V.tar.gz" "$SHADERC_SHA"
    bajar "https://codeload.github.com/KhronosGroup/glslang/tar.gz/$GLSLANG_C" "glslang-$GLSLANG_C.tar.gz" "$GLSLANG_SHA"
    bajar "https://codeload.github.com/KhronosGroup/SPIRV-Headers/tar.gz/$HEADERS_C" "spirv-headers-$HEADERS_C.tar.gz" "$HEADERS_SHA"
    bajar "https://codeload.github.com/KhronosGroup/SPIRV-Tools/tar.gz/$TOOLS_C" "spirv-tools-$TOOLS_C.tar.gz" "$TOOLS_SHA"
    abrir "shaderc-$SHADERC_V.tar.gz" "$S"
    abrir "glslang-$GLSLANG_C.tar.gz" "$S/third_party/glslang"
    abrir "spirv-headers-$HEADERS_C.tar.gz" "$S/third_party/spirv-headers"
    abrir "spirv-tools-$TOOLS_C.tar.gz" "$S/third_party/spirv-tools"
    armar "$S" -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_EXECUTABLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
        -DSPIRV_SKIP_EXECUTABLES=ON -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF -DENABLE_GLSLANG_BINARIES=OFF
    mkdir -p "$DEST/include/shaderc"
    cp "$S/libshaderc/include/shaderc/"*.h "$DEST/include/shaderc/"
    cp "$S/_win/libshaderc/libshaderc_combined.a" "$DEST/lib/"
    { cat "$S/LICENSE"; printf '\n\n---------- glslang ----------\n\n'; cat "$S/third_party/glslang/LICENSE.txt"
      printf '\n\n---------- SPIRV-Tools ----------\n\n'; cat "$S/third_party/spirv-tools/LICENSE"
      printf '\n\n---------- SPIRV-Headers ----------\n\n'; cat "$S/third_party/spirv-headers/LICENSE"; } > "$DEST/licencias/shaderc.txt"
fi
rm -rf "$OBRA"
echo "listo: $DEST"
