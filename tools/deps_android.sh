#!/bin/sh
# Dependencias para compilar xuse-rt.apk desde Linux con el NDK, en terceros/android/ (fuera de git). Ver docs/android.md.
#
#   tools/deps_android.sh             # todo, para arm64-v8a y x86_64: SDL3 (el .aar oficial), ogg, vorbis, FreeType y shaderc (estaticas)
#   SHADERC=0 tools/deps_android.sh   # sin shaderc: mucho mas rapido, pero sin los filtros bicubico y Anime4K
#
# Hace falta ANDROID_NDK_HOME (tools/local.sh.example). zlib es la de Android, que trae el NDK. Cada archivo es de una version fija y se
# comprueba con su SHA-256; si no coincide, no se usa. No instala nada en el sistema.
set -eu

: "${ANDROID_NDK_HOME:?falta ANDROID_NDK_HOME (tools/local.sh.example)}"
API=24
ABIS=${ABIS:-"arm64-v8a x86_64"}
J=${J:-4}
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
DEST=$RAIZ/terceros/android
DL=$DEST/descargas
OBRA=$DEST/obra
mkdir -p "$DL" "$DEST/licencias"
for q in cmake curl tar unzip; do command -v "$q" > /dev/null || { echo "falta $q" >&2; exit 1; }; done
[ -f "$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" ] || { echo "ANDROID_NDK_HOME no es un NDK: $ANDROID_NDK_HOME" >&2; exit 1; }

# Las mismas versiones que en Windows (tools/deps_win.sh, donde dice de donde sale cada suma). La del zip de SDL es la del release de GitHub.
SDL_V=3.4.22
SDL_SHA=803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907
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
armar() {   # fuentes, abi, y despues opciones de cmake propias. -ffile-prefix-map: que los __FILE__ no se lleven la carpeta de quien compila
    F=$1; A=$2; shift 2
    paso "$F.log" cmake -S "$F" -B "$F/_$A" -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$A" -DANDROID_PLATFORM="android-$API" -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DCMAKE_C_FLAGS="-ffile-prefix-map=$OBRA=. -ffunction-sections -fdata-sections" -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$OBRA=. -ffunction-sections -fdata-sections" \
        -DCMAKE_INSTALL_PREFIX="$DEST/$A" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH="$DEST/$A" -DCMAKE_FIND_ROOT_PATH="$DEST/$A" \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=OFF "$@"
    paso "$F.log" cmake --build "$F/_$A" -j "$J"
}

rm -rf "$OBRA"; mkdir -p "$OBRA"
echo "SDL $SDL_V"
bajar "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_V/SDL3-devel-$SDL_V-android.zip" "SDL3-devel-$SDL_V-android.zip" "$SDL_SHA"
rm -rf "$DEST/sdl"; mkdir -p "$DEST/sdl" "$OBRA/sdl"
# el .aar trae las cabeceras, libSDL3.so por ABI y las clases de Java (SDLActivity)
unzip -q -j "$DL/SDL3-devel-$SDL_V-android.zip" "SDL3-$SDL_V.aar" "*LICENSE.txt" -d "$OBRA/sdl"
unzip -q "$OBRA/sdl/SDL3-$SDL_V.aar" classes.jar 'prefab/*' -d "$DEST/sdl"
cp "$OBRA/sdl/LICENSE.txt" "$DEST/licencias/SDL3.txt"

echo "ogg $OGG_V y vorbis $VORBIS_V"
bajar "https://downloads.xiph.org/releases/ogg/libogg-$OGG_V.tar.xz" "libogg-$OGG_V.tar.xz" "$OGG_SHA"
bajar "https://downloads.xiph.org/releases/vorbis/libvorbis-$VORBIS_V.tar.xz" "libvorbis-$VORBIS_V.tar.xz" "$VORBIS_SHA"
abrir "libogg-$OGG_V.tar.xz" "$OBRA/ogg"; abrir "libvorbis-$VORBIS_V.tar.xz" "$OBRA/vorbis"
for a in $ABIS; do
    armar "$OBRA/ogg" "$a" -DBUILD_TESTING=OFF -DINSTALL_DOCS=OFF; paso "$OBRA/ogg.log" cmake --install "$OBRA/ogg/_$a"
    armar "$OBRA/vorbis" "$a"; paso "$OBRA/vorbis.log" cmake --install "$OBRA/vorbis/_$a"
done
cp "$OBRA/ogg/COPYING" "$DEST/licencias/libogg.txt"; cp "$OBRA/vorbis/COPYING" "$DEST/licencias/libvorbis.txt"

echo "FreeType $FT_V"
bajar "https://download.savannah.gnu.org/releases/freetype/freetype-$FT_V.tar.xz" "freetype-$FT_V.tar.xz" "$FT_SHA"
abrir "freetype-$FT_V.tar.xz" "$OBRA/freetype"
for a in $ABIS; do
    armar "$OBRA/freetype" "$a" -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
    paso "$OBRA/freetype.log" cmake --install "$OBRA/freetype/_$a"
done
cp "$OBRA/freetype/docs/FTL.TXT" "$DEST/licencias/freetype.txt"

if [ "${SHADERC:-1}" = 1 ]; then
    command -v python3 > /dev/null || { echo "falta python3 (lo usa SPIRV-Tools; si no, SHADERC=0)" >&2; exit 1; }
    echo "shaderc $SHADERC_V (tarda varios minutos)"
    S=$OBRA/shaderc
    bajar "https://codeload.github.com/google/shaderc/tar.gz/refs/tags/v$SHADERC_V" "shaderc-$SHADERC_V.tar.gz" "$SHADERC_SHA"
    bajar "https://codeload.github.com/KhronosGroup/glslang/tar.gz/$GLSLANG_C" "glslang-$GLSLANG_C.tar.gz" "$GLSLANG_SHA"
    bajar "https://codeload.github.com/KhronosGroup/SPIRV-Headers/tar.gz/$HEADERS_C" "spirv-headers-$HEADERS_C.tar.gz" "$HEADERS_SHA"
    bajar "https://codeload.github.com/KhronosGroup/SPIRV-Tools/tar.gz/$TOOLS_C" "spirv-tools-$TOOLS_C.tar.gz" "$TOOLS_SHA"
    abrir "shaderc-$SHADERC_V.tar.gz" "$S"
    abrir "glslang-$GLSLANG_C.tar.gz" "$S/third_party/glslang"
    abrir "spirv-headers-$HEADERS_C.tar.gz" "$S/third_party/spirv-headers"
    abrir "spirv-tools-$TOOLS_C.tar.gz" "$S/third_party/spirv-tools"
    for a in $ABIS; do
        armar "$S" "$a" -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_EXECUTABLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
            -DSPIRV_SKIP_EXECUTABLES=ON -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF -DENABLE_GLSLANG_BINARIES=OFF
        mkdir -p "$DEST/$a/include/shaderc" "$DEST/$a/lib"
        cp "$S/libshaderc/include/shaderc/"*.h "$DEST/$a/include/shaderc/"
        cp "$S/_$a/libshaderc/libshaderc_combined.a" "$DEST/$a/lib/"
    done
    { cat "$S/LICENSE"; printf '\n\n---------- glslang ----------\n\n'; cat "$S/third_party/glslang/LICENSE.txt"
      printf '\n\n---------- SPIRV-Tools ----------\n\n'; cat "$S/third_party/spirv-tools/LICENSE"
      printf '\n\n---------- SPIRV-Headers ----------\n\n'; cat "$S/third_party/spirv-headers/LICENSE"; } > "$DEST/licencias/shaderc.txt"
fi
rm -rf "$OBRA"
echo "listo: $DEST"
