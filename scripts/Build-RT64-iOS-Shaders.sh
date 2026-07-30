#!/usr/bin/env bash
# Generate RT64 shader blobs with macOS host tools and the iPhoneOS Metal SDK.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RT64="$ROOT/upstream/Zelda64Recomp/lib/rt64"
HOST_BUILD="${HOST_BUILD:-$ROOT/build-rt64-host}"
OUTPUT="${OUTPUT:-$ROOT/build-rt64-ios-shaders}"
DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET:-16.0}"

DXC="$RT64/src/contrib/dxc/bin/arm64/dxc-macos"
chmod +x "$DXC"

cmake -S "$RT64" -B "$HOST_BUILD" \
    -DCMAKE_BUILD_TYPE=Release \
    -DRT64_STATIC=ON \
    -DRT64_BUILD_EXAMPLES=OFF
cmake --build "$HOST_BUILD" --target rt64 --config Release -j 8

HOST_SHADERS="$HOST_BUILD/src/shaders"
IOS_SHADERS="$OUTPUT/src/shaders"
FILE_TO_C="$HOST_BUILD/src/tools/file_to_c/file_to_c"

case "$OUTPUT" in
    "$ROOT"/build-*) ;;
    *)
        echo "Refusing to replace shader output outside $ROOT/build-*" >&2
        exit 1
        ;;
esac
rm -rf "$OUTPUT"
mkdir -p "$IOS_SHADERS"

# SPIR-V blobs and preprocessed RenderParams text are platform-independent.
while IFS= read -r -d '' generated; do
    relative="${generated#"$HOST_BUILD/"}"
    destination="$OUTPUT/$relative"
    mkdir -p "$(dirname "$destination")"
    cp "$generated" "$destination"
done < <(
    find "$HOST_SHADERS" -type f \
        \( -name '*.spirv.c' -o -name '*.spirv.h' \
           -o -name '*.rw.c' -o -name '*.rw.h' \) \
        -print0
)

# Each generated MSL source becomes an iOS metallib embedded as a C blob.
while IFS= read -r -d '' metal_source; do
    relative="${metal_source#"$HOST_BUILD/"}"
    output_base="$OUTPUT/$relative"
    source_name="$(basename "$metal_source")"
    symbol_name="${source_name%%.hlsl.metal}BlobMSL"

    mkdir -p "$(dirname "$output_base")"
    xcrun -sdk iphoneos metal \
        -target "air64-apple-ios${DEPLOYMENT_TARGET}" \
        -std=ios-metal2.4 \
        -c "$metal_source" \
        -o "$output_base.air"
    xcrun -sdk iphoneos metallib \
        "$output_base.air" \
        -o "$output_base.metallib"
    "$FILE_TO_C" \
        "$output_base.metallib" \
        "$symbol_name" \
        "$output_base.c" \
        "$output_base.h"
    rm "$output_base.air" "$output_base.metallib"
done < <(find "$HOST_SHADERS" -type f -name '*.metal' -print0)

metal_count="$(find "$IOS_SHADERS" -type f -name '*.metal.c' | wc -l)"
test "$metal_count" -eq 56
echo "Generated $metal_count iPhoneOS Metal shader blobs in $OUTPUT"
