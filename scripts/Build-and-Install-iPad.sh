#!/usr/bin/env bash
# Build, sign, install, and launch the ROM-free Mario Party Pad iOS shell.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-ios-app}"
RT64_DIR="$ROOT/upstream/Zelda64Recomp/lib/rt64"
RT64_PATCH="$ROOT/patches/rt64-ios-build.patch"
SHADER_DIR="$ROOT/build-rt64-ios-shaders"
DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET:-16.0}"
DEVELOPMENT_TEAM="${DEVELOPMENT_TEAM:?Set DEVELOPMENT_TEAM to your Apple team ID}"
DEVICE_ID="${DEVICE_ID:?Set DEVICE_ID to the paired iPad identifier}"
BUNDLE_ID="${BUNDLE_ID:-com.remington.mariopartypad}"

if ! grep -q "RT64_PREGENERATED_SHADER_DIR" "$RT64_DIR/CMakeLists.txt"; then
    patch -d "$RT64_DIR" -p1 < "$RT64_PATCH"
fi

if [[ "$(find "$SHADER_DIR" -name '*.metal.c' 2>/dev/null | wc -l | tr -d ' ')" -lt 56 ]]; then
    "$ROOT/scripts/Build-RT64-iOS-Shaders.sh"
fi

cmake -S "$ROOT" -B "$BUILD_DIR" -GXcode \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$DEPLOYMENT_TARGET" \
    -DMARIO_PARTY_PAD_DEVELOPMENT_TEAM="$DEVELOPMENT_TEAM" \
    -DMARIO_PARTY_PAD_BUNDLE_ID="$BUNDLE_ID"

xcodebuild \
    -project "$BUILD_DIR/MarioPartyPad.xcodeproj" \
    -scheme MarioPartyPadIOS \
    -configuration Release \
    -destination "platform=iOS,id=$DEVICE_ID" \
    DEVELOPMENT_TEAM="$DEVELOPMENT_TEAM" \
    CODE_SIGN_STYLE=Automatic \
    -allowProvisioningUpdates \
    -allowProvisioningDeviceRegistration \
    build

APP="$BUILD_DIR/Release-iphoneos/Mario Party Pad.app"
test -d "$APP"

xcrun devicectl device install app \
    --device "$DEVICE_ID" \
    "$APP"

xcrun devicectl device process launch \
    --device "$DEVICE_ID" \
    --terminate-existing \
    "$BUNDLE_ID"

echo "Installed and launched: $APP"
