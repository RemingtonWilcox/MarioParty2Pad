# Build and package the iPad developer preview

These are maintainer instructions. Players should use
[INSTALL_IPA.md](INSTALL_IPA.md) and never need Xcode or a terminal.

## Prepared build tree

The build requires:

- macOS with current Xcode and command-line tools;
- CMake;
- the pinned N64ModernRuntime and RT64 source trees under `upstream/`;
- Mario Party 2's privately generated N64Recomp output under
  `generated/marioparty2/`; and
- the precompiled iPhoneOS Metal shader set under
  `build-rt64-ios-shaders/`.

The game ROM, rebuilt ROM, ELF, generated sources, and local build directories
are ignored and must not enter the public repository or release attachment.

## Build a signed personal-device copy

```sh
PARTYPAD_GAME=marioparty2 \
DEVELOPMENT_TEAM=ABCDE12345 \
DEVICE_ID=00000000-0000000000000000 \
BUNDLE_ID=com.yourname.marioparty2pad \
scripts/Build-and-Install-iPad.sh
```

Replace the team and device identifiers with values from Xcode. This path
builds, signs, installs, and launches directly on that registered device.

## Build the unsigned preview IPA

```sh
PARTYPAD_GAME=marioparty2 \
VERSION=0.1.0 \
BUILD_NUMBER=1 \
PREVIEW_NUMBER=1 \
scripts/Package-iPad-Preview.sh
```

Outputs:

```text
dist/MarioParty2Pad-0.1.0-preview.1-unsigned.ipa
dist/MarioParty2Pad-0.1.0-preview.1-unsigned.ipa.sha256
```

The script performs an unsigned generic-device build, packages one arm64 app,
embeds the rights notice and discovered dependency licenses, rejects signing
material and game data, audits the final IPA, and records its SHA-256.

Run an audit independently with:

```sh
scripts/Audit-iPad-Package.sh dist/MarioParty2Pad-0.1.0-preview.1-unsigned.ipa
```

## Required physical checks

Before attaching an IPA to any release:

1. Re-sign the exact audited IPA with AltStore Classic.
2. Install it over the preceding version and confirm the imported ROM and save
   survive.
3. Install under a temporary bundle identifier to get a clean app container.
4. Confirm the first screen shows **Choose ROM**.
5. Import both a raw `.z64` and a `.zip` in separate clean-container tests.
6. Confirm a wrong ROM is rejected and does not replace a valid ROM.
7. Complete representative board and minigame play with audio.
8. Confirm the controller diagnostic panel identifies each connected player.
9. Record device model, iPadOS version, Xcode version, commit, tag, and IPA
   SHA-256 in the release notes.

Public distribution is blocked until the licensing gate in
[RIGHTS_AND_LICENSES.md](../RIGHTS_AND_LICENSES.md) is resolved.
