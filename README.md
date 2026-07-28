# MarioPartyPad

An experimental, ROM-free native port of the US release of Mario Party 1,
targeting Windows first and iPadOS second.

This is not an emulator configuration and it is not a HarkinianPad ROM swap.
The plan is to statically recompile Mario Party's MIPS game code, run it
against N64ModernRuntime, implement a renderer/platform shell, and then
compile the same game code ahead-of-time for arm64 iPadOS.

## Current status

- [x] Audited the Mario Party decomp and HarkinianPad architecture.
- [x] Pinned the initial upstream revisions.
- [x] Built N64Recomp and RSPRecomp on Windows.
- [x] Built N64ModernRuntime on Windows with a small MSVC compatibility patch.
- [ ] Generate the matching Mario Party ELF from a clean US `.z64`.
- [ ] Produce Mario Party recompiled C and overlay metadata.
- [ ] Reach first boot with a desktop renderer/runtime shell.
- [ ] Add the iPadOS app shell, Metal renderer, Files import, audio, and input.
- [ ] Build a ROM-free unsigned `.ipa` and validate it on physical hardware.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design and
[docs/STATUS.md](docs/STATUS.md) for exact revisions and verified results.

## Required game input

The project expects a legally acquired, unmodified, big-endian US Mario Party
ROM whose SHA-1 is:

```text
1159bd56730094bfc71be30113e1cfc8bacf34f3
```

Validate a candidate without copying it into this repository:

```powershell
.\scripts\Test-MarioPartyRom.ps1 -RomPath "C:\path\to\Mario Party (USA).z64"
```

ROMs, extracted assets, generated ROMs, and generated ELFs are ignored. They
must not be committed or distributed.

## Rebuild the host tools

```powershell
.\scripts\Build-HostTools.ps1
```

The upstream source checkouts currently live under `upstream/` and are
intentionally ignored. The script reapplies our tracked compatibility patch
when necessary.

## Licensing boundary

N64Recomp is MIT-licensed and N64ModernRuntime is GPL-3.0. The Mario Party
decomp currently has no repository license, so public redistribution of its
code is not assumed to be permitted. HarkinianPad's original integration code
is all-rights-reserved. We can study its architecture, but this project must
write its own implementation unless explicit permission or a compatible
license is obtained.

Mario Party, Nintendo 64, iPad, and related marks belong to their respective
owners. No Nintendo game data is included.

