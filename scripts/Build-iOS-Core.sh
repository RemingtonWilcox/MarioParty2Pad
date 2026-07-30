#!/usr/bin/env bash
# Compile the ROM-free Mario Party and N64ModernRuntime libraries for arm64 iOS.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-ios-core}"
DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET:-16.0}"
PARTYPAD_GAME="${PARTYPAD_GAME:-marioparty1}"
N64RECOMP="$ROOT/upstream/N64ModernRuntime/N64Recomp"
IOS_PATCH="$ROOT/patches/n64modernruntime-ios-sljit-build.patch"

if ! command -v xcodebuild >/dev/null 2>&1; then
    echo "Xcode is required to build the iOS target." >&2
    exit 1
fi

if git -C "$N64RECOMP" apply --reverse --check -p2 "$IOS_PATCH" \
    >/dev/null 2>&1; then
    echo "iOS SLJIT compile guard is already applied."
else
    git -C "$N64RECOMP" apply --check -p2 "$IOS_PATCH"
    git -C "$N64RECOMP" apply -p2 "$IOS_PATCH"
fi

cmake -S "$ROOT" -B "$BUILD_DIR" -GXcode \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$DEPLOYMENT_TARGET" \
    -DCMAKE_BUILD_TYPE=Release \
    -DPARTYPAD_GAME="$PARTYPAD_GAME"

cmake --build "$BUILD_DIR" \
    --target MarioPartyRecompiledCode \
    --config Release -- \
    -destination generic/platform=iOS \
    CODE_SIGNING_ALLOWED=NO \
    CODE_SIGNING_REQUIRED=NO

ARCHIVE="$BUILD_DIR/Release-iphoneos/libMarioPartyRecompiledCode.a"
test -f "$ARCHIVE"
xcrun lipo -info "$ARCHIVE"
echo "Built: $ARCHIVE"
