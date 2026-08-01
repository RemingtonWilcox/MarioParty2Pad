#!/usr/bin/env bash
# Build and package a ROM-free unsigned IPA for user-side re-signing.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PARTYPAD_GAME="${PARTYPAD_GAME:-marioparty2}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-ios-preview}"
OUTPUT_DIR="${OUTPUT_DIR:-$ROOT/dist}"
VERSION="${VERSION:-0.1.0}"
BUILD_NUMBER="${BUILD_NUMBER:-1}"
PREVIEW_NUMBER="${PREVIEW_NUMBER:-1}"
DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET:-16.0}"
RT64_DIR="$ROOT/upstream/Zelda64Recomp/lib/rt64"
RT64_PATCH="$ROOT/patches/rt64-ios-build.patch"
SHADER_DIR="$ROOT/build-rt64-ios-shaders"

if [[ "$PARTYPAD_GAME" == "marioparty2" ]]; then
    APP_NAME="Mario Party 2 Pad"
    PRODUCT_SLUG="MarioParty2Pad"
    BUNDLE_ID="${BUNDLE_ID:-com.remington.marioparty2pad}"
else
    APP_NAME="Mario Party Pad"
    PRODUCT_SLUG="MarioPartyPad"
    BUNDLE_ID="${BUNDLE_ID:-com.remington.mariopartypad}"
fi

if ! grep -q "RT64_PREGENERATED_SHADER_DIR" "$RT64_DIR/CMakeLists.txt"; then
    patch -d "$RT64_DIR" -p1 < "$RT64_PATCH"
fi

if [[ "$(find -L "$SHADER_DIR" -name '*.metal.c' 2>/dev/null | wc -l | tr -d ' ')" -lt 56 ]]; then
    "$ROOT/scripts/Build-RT64-iOS-Shaders.sh"
fi

cmake -S "$ROOT" -B "$BUILD_DIR" -GXcode \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$DEPLOYMENT_TARGET" \
    -DPARTYPAD_GAME="$PARTYPAD_GAME" \
    -DMARIO_PARTY_PAD_BUNDLE_ID="$BUNDLE_ID" \
    -DMARIO_PARTY_PAD_VERSION="$VERSION" \
    -DMARIO_PARTY_PAD_BUILD_NUMBER="$BUILD_NUMBER"

xcodebuild \
    -project "$BUILD_DIR/MarioPartyPad.xcodeproj" \
    -scheme MarioPartyPadIOS \
    -configuration Release \
    -destination 'generic/platform=iOS' \
    CODE_SIGNING_ALLOWED=NO \
    CODE_SIGNING_REQUIRED=NO \
    build

SOURCE_APP="$BUILD_DIR/Release-iphoneos/$APP_NAME.app"
if [[ ! -d "$SOURCE_APP" ]]; then
    echo "Built app was not found: $SOURCE_APP" >&2
    exit 1
fi

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/partypad-package.XXXXXX")"
cleanup() {
    case "$STAGE" in
        "${TMPDIR:-/tmp}"/partypad-package.*) rm -rf -- "$STAGE" ;;
        *) echo "Refusing to remove unexpected package path: $STAGE" >&2 ;;
    esac
}
trap cleanup EXIT

mkdir -p "$STAGE/Payload" "$OUTPUT_DIR"
ditto "$SOURCE_APP" "$STAGE/Payload/$APP_NAME.app"
PACKAGED_APP="$STAGE/Payload/$APP_NAME.app"
rm -rf -- "$PACKAGED_APP/_CodeSignature"
rm -f -- "$PACKAGED_APP/embedded.mobileprovision"
codesign --remove-signature "$PACKAGED_APP" >/dev/null 2>&1 || true

if [[ ! -f "$ROOT/RIGHTS_AND_LICENSES.md" ]]; then
    echo "Missing RIGHTS_AND_LICENSES.md." >&2
    exit 1
fi
cp "$ROOT/RIGHTS_AND_LICENSES.md" "$PACKAGED_APP/RIGHTS_AND_LICENSES.md"

LICENSE_DIR="$PACKAGED_APP/ThirdPartyLicenses"
mkdir -p "$LICENSE_DIR"
LICENSE_COUNT=0
while IFS= read -r -d '' license; do
    relative="${license#"$ROOT/"}"
    destination="$LICENSE_DIR/$relative"
    mkdir -p "$(dirname "$destination")"
    cp "$license" "$destination"
    LICENSE_COUNT=$((LICENSE_COUNT + 1))
done < <(find \
    "$ROOT/upstream/N64ModernRuntime" \
    "$ROOT/upstream/Zelda64Recomp/lib/rt64" \
    "$BUILD_DIR/_deps" \
    -type f \( -iname 'LICENSE*' -o -iname 'COPYING*' -o -iname 'NOTICE*' \) \
    -print0 2>/dev/null)
if [[ "$LICENSE_COUNT" -eq 0 ]]; then
    echo "No third-party license files were found; refusing to package." >&2
    exit 1
fi

"$ROOT/scripts/Audit-iPad-Package.sh" "$PACKAGED_APP"

IPA_NAME="$PRODUCT_SLUG-$VERSION-preview.$PREVIEW_NUMBER-unsigned.ipa"
IPA="$OUTPUT_DIR/$IPA_NAME"
rm -f -- "$IPA" "$IPA.sha256"
(
    cd "$STAGE"
    ditto -c -k --norsrc --keepParent Payload "$IPA"
)

"$ROOT/scripts/Audit-iPad-Package.sh" "$IPA"
(
    cd "$OUTPUT_DIR"
    shasum -a 256 "$IPA_NAME" > "$IPA_NAME.sha256"
)

echo "Created unsigned ROM-free preview:"
echo "  $IPA"
echo "  $IPA.sha256"
echo "  Included $LICENSE_COUNT third-party license files"
