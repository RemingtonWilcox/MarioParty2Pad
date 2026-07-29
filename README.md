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
- [x] Generate the matching Mario Party ELF from a clean US `.z64`.
- [x] Produce Mario Party recompiled C and overlay metadata.
- [x] Compile the generated game code into a native Windows static library.
- [x] Reach native execution with a diagnostic Windows runtime shell.
- [x] Submit the first Mario Party display lists and RSP tasks.
- [ ] Render the first Mario Party frame in a desktop window.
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

## Compile the Windows runtime probe

After the matching ELF and recompiler output exist under `generated/`:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MarioPartyPad -j 8
```

The verified outputs are `build/Release/MarioPartyRecompiledCode.lib` and
`build/Release/MarioPartyPad.exe`. Run a bounded diagnostic session with:

```powershell
.\scripts\Run-RuntimeProbe.ps1 `
    -RomPath ".\roms\Mario Party (USA).z64" `
    -Seconds 10
```

The probe validates and privately copies the ROM, starts the recompiled game,
and reports runtime milestones. A verified ten-second run executes the dynamic
title overlay and submits hundreds of real display lists and other RSP tasks.
The current renderer intentionally discards those lists, so this executable is
an engineering harness rather than a playable build.

## Licensing boundary

N64Recomp is MIT-licensed and N64ModernRuntime is GPL-3.0. The Mario Party
decomp currently has no repository license, so public redistribution of its
code is not assumed to be permitted. HarkinianPad's original integration code
is all-rights-reserved. We can study its architecture, but this project must
write its own implementation unless explicit permission or a compatible
license is obtained.

Mario Party, Nintendo 64, iPad, and related marks belong to their respective
owners. No Nintendo game data is included.
