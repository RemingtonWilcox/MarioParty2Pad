# Developer-preview release checklist

Every checked item must describe the exact commit and IPA being released.

## Source and licensing

- [ ] The Mario Party 2 decomp redistribution gate is resolved in writing or
      reviewed by qualified counsel.
- [ ] GPL-3.0 corresponding-source obligations are satisfied for the exact
      binary.
- [ ] `RIGHTS_AND_LICENSES.md` is current.
- [ ] The repository and its complete history contain no ROM, rebuilt ROM,
      ELF, extracted game assets, saves, certificate, or provisioning profile.
- [ ] The app icon, screenshots, and written branding are original.
- [ ] `scripts/Check-Repo-Safety.sh` passes.

## Build and package

- [ ] Build from a clean tagged commit.
- [ ] Use a stable bundle identifier and monotonically increasing build.
- [ ] `scripts/Package-iPad-Preview.sh` succeeds.
- [ ] `scripts/Audit-iPad-Package.sh` succeeds on the exact IPA.
- [ ] The IPA contains one arm64 iPhoneOS app.
- [ ] The IPA contains no valid signature, `_CodeSignature`, or
      `embedded.mobileprovision`.
- [ ] The rights notice and third-party license files are embedded.
- [ ] Record the SHA-256 generated beside the IPA.

## Device acceptance

- [ ] Re-sign and install the exact IPA through AltStore Classic.
- [ ] Clean-container `.z64` import passes.
- [ ] Clean-container `.zip` import passes.
- [ ] Wrong-ROM rejection passes without damaging an installed ROM.
- [ ] In-place update preserves ROM and EEPROM save.
- [ ] Board, minigame, audio, suspend/resume, and relaunch pass.
- [ ] Tested controller count and models are recorded accurately.

## Release

- [ ] Release is free, unsigned, ROM-free, and marked prerelease.
- [ ] Release notes state known limitations and supported ROM SHA-1.
- [ ] IPA, SHA-256 file, source snapshot, install guide, and notices are
      attached or linked.
- [ ] Download and re-audit the published IPA after upload.
