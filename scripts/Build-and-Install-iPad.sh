#!/usr/bin/env bash
# Build, sign, install, and launch the ROM-free Mario Party Pad iOS shell.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-ios-app}"
DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET:-16.0}"
DEVELOPMENT_TEAM="${DEVELOPMENT_TEAM:?Set DEVELOPMENT_TEAM to your Apple team ID}"
DEVICE_ID="${DEVICE_ID:?Set DEVICE_ID to the paired iPad identifier}"
BUNDLE_ID="${BUNDLE_ID:-com.remington.mariopartypad}"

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
