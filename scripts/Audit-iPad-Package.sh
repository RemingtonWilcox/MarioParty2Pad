#!/usr/bin/env bash
# Verify that a PartyPad .app or .ipa is arm64, installable, and game-data-free.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 /path/to/MarioParty2Pad.app-or.ipa" >&2
    exit 2
fi

INPUT="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
if [[ ! -e "$INPUT" ]]; then
    echo "Package does not exist: $INPUT" >&2
    exit 2
fi

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/partypad-audit.XXXXXX")"
cleanup() {
    case "$STAGE" in
        "${TMPDIR:-/tmp}"/partypad-audit.*) rm -rf -- "$STAGE" ;;
        *) echo "Refusing to remove unexpected audit path: $STAGE" >&2 ;;
    esac
}
trap cleanup EXIT

if [[ -d "$INPUT" && "$INPUT" == *.app ]]; then
    APP="$INPUT"
elif [[ -f "$INPUT" && "$INPUT" == *.ipa ]]; then
    ditto -x -k "$INPUT" "$STAGE/unpacked"
    APP_COUNT="$(find "$STAGE/unpacked/Payload" -mindepth 1 -maxdepth 1 -type d -name '*.app' | wc -l | tr -d ' ')"
    if [[ "$APP_COUNT" -ne 1 ]]; then
        echo "Expected exactly one app in Payload; found $APP_COUNT." >&2
        exit 1
    fi
    APP="$(find "$STAGE/unpacked/Payload" -mindepth 1 -maxdepth 1 -type d -name '*.app' | head -n 1)"
else
    echo "Expected an .app directory or .ipa file: $INPUT" >&2
    exit 2
fi

INFO="$APP/Info.plist"
if [[ ! -f "$INFO" ]]; then
    echo "Missing app Info.plist." >&2
    exit 1
fi

EXECUTABLE_NAME="$(plutil -extract CFBundleExecutable raw "$INFO")"
EXECUTABLE="$APP/$EXECUTABLE_NAME"
if [[ ! -f "$EXECUTABLE" ]]; then
    echo "Missing app executable: $EXECUTABLE_NAME" >&2
    exit 1
fi

if [[ ! -f "$APP/RIGHTS_AND_LICENSES.md" ||
      ! -d "$APP/ThirdPartyLicenses" ]]; then
    echo "Package is missing its rights notice or third-party licenses." >&2
    exit 1
fi
LICENSE_COUNT="$(find "$APP/ThirdPartyLicenses" -type f | wc -l | tr -d ' ')"
if [[ "$LICENSE_COUNT" -eq 0 ]]; then
    echo "Package contains no third-party license texts." >&2
    exit 1
fi

ARCHS="$(lipo -archs "$EXECUTABLE")"
if [[ "$ARCHS" != "arm64" ]]; then
    echo "Expected a device-only arm64 executable; found: $ARCHS" >&2
    exit 1
fi
if ! vtool -show-build "$EXECUTABLE" | grep -Eq 'platform +IOS$'; then
    echo "Expected an iPhoneOS device executable, not a Simulator product." >&2
    exit 1
fi

if [[ -e "$APP/embedded.mobileprovision" || -d "$APP/_CodeSignature" ]]; then
    echo "Package contains signing material; preview IPAs must be unsigned." >&2
    exit 1
fi

if codesign --verify --strict "$APP" >/dev/null 2>&1; then
    echo "Package still has a valid signature; preview IPAs must be unsigned." >&2
    exit 1
fi

FORBIDDEN_NAMES="$(find "$APP" -type f \( \
    -iname '*.z64' -o -iname '*.n64' -o -iname '*.v64' -o \
    -iname '*.rom' -o -iname '*.elf' -o -iname '*.map' \
    \))"
if [[ -n "$FORBIDDEN_NAMES" ]]; then
    echo "Package contains forbidden game/build data:" >&2
    printf '%s\n' "$FORBIDDEN_NAMES" | sed 's/^/  /' >&2
    exit 1
fi

while IFS= read -r candidate; do
    hash="$(shasum "$candidate" | awk '{print tolower($1)}')"
    case "$hash" in
        166eda1c05670d337e2c3f15a5db528ae1e5d6e3|1159bd56730094bfc71be30113e1cfc8bacf34f3)
            echo "Package contains a supported game ROM: $candidate" >&2
            exit 1
            ;;
    esac
done < <(find "$APP" -type f -size 33554432c)

if find "$APP" -type f \( -name '*.p12' -o -name '*.cer' -o -name '*.mobileprovision' \) \
    | grep -q .; then
    echo "Package contains a certificate or provisioning profile." >&2
    exit 1
fi

BUNDLE_ID="$(plutil -extract CFBundleIdentifier raw "$INFO")"
VERSION="$(plutil -extract CFBundleShortVersionString raw "$INFO")"
BUILD="$(plutil -extract CFBundleVersion raw "$INFO")"
DEVICE_FAMILY="$(plutil -extract UIDeviceFamily json -o - "$INFO" | tr -d '[:space:]')"
if [[ "$DEVICE_FAMILY" != "[2]" ]]; then
    echo "Expected an iPad-only package (UIDeviceFamily [2]); found: $DEVICE_FAMILY" >&2
    exit 1
fi
SIZE="$(du -sh "$APP" | awk '{print $1}')"

echo "Package audit passed."
echo "  Bundle:  $BUNDLE_ID"
echo "  Version: $VERSION ($BUILD)"
echo "  Arch:    $ARCHS"
echo "  Device:  iPad"
echo "  Size:    $SIZE"
echo "  Game data and signing material: absent"
echo "  Third-party licenses: $LICENSE_COUNT"
