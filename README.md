# PartyPad

An experimental, ROM-free native port platform for the Nintendo 64 Mario
Party games, targeting Windows and iPadOS. Mario Party 1 is the first working
game module; Mario Party 2 Deluxe is now in bootstrap development.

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
- [x] Render Mario Party through RT64 in a desktop window.
- [x] Recompile the audio RSP program and send native audio through SDL.
- [x] Add keyboard and four-player SDL controller input.
- [ ] Add the iPadOS app shell, Metal renderer, Files import, and touch input.
- [ ] Build a ROM-free unsigned `.ipa` and validate it on physical hardware.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design and
[docs/STATUS.md](docs/STATUS.md) for exact revisions and verified results.
The physical-device path is tracked in
[docs/IPADOS_PORT.md](docs/IPADOS_PORT.md).
The second-game plan and Harkinian-style feature roadmap are tracked in
[docs/MARIO_PARTY_2_DELUXE.md](docs/MARIO_PARTY_2_DELUXE.md).

On a Mac with Xcode, compile the generated game/runtime core for a physical
arm64 iOS device with:

```sh
scripts/Build-iOS-Core.sh
```

This produces a ROM-free `libMarioPartyRecompiledCode.a`. It does not yet build
the app shell or an IPA.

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
when necessary. The Windows renderer also uses the recursively initialized
RT64 checkout at `upstream/Zelda64Recomp/lib/rt64`.

Regenerate the CPU and audio-RSP sources after the matching ELF exists:

```powershell
.\scripts\Generate-RecompiledCode.ps1 `
    -RomPath "C:\path\to\Mario Party (USA).z64"
```

## Build and play on Windows

After the matching ELF and recompiler output exist under `generated/`:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MarioPartyPad -j 8
```

The verified outputs are `build/Release/MarioPartyRecompiledCode.lib` and
`build/Release/MarioPartyPad.exe`.

After the ROM has been validated and privately copied to
`runtime-data/marioparty.us.z64`, launch the game by double-clicking
`build/Release/MarioPartyPad.exe` or run:

```powershell
.\build\Release\MarioPartyPad.exe
```

The executable finds the private ROM relative to either the project or itself,
so it does not depend on the terminal's current directory. EEPROM progress is
kept in `runtime-data/saves/marioparty.us.bin`.

Run a bounded diagnostic session with:

```powershell
.\scripts\Run-RuntimeProbe.ps1 `
    -RomPath ".\roms\Mario Party (USA).z64" `
    -Seconds 10
```

The probe validates and privately copies the ROM, starts the recompiled game,
and reports runtime milestones. A verified Release run renders the intro
through RT64, executes hundreds of recompiled audio tasks, and queues native
stereo audio through SDL.

Controller support accepts up to four SDL-compatible gamepads. The left stick
is the N64 stick, the right stick is the C buttons, the left trigger is Z,
shoulders are L/R, and the face buttons map to A/B plus extra C-up/C-down
bindings. Player 1 also has a keyboard fallback: arrows for the stick,
`X`/`Z`/`C` for A/B/Z, `Enter` for Start, `Q`/`E` for L/R, and
`I`/`J`/`K`/`L` for the C buttons.

Gamepads take player slots in connection order. If a controller briefly drops
and reconnects, its Windows device path is used to restore the same slot when
possible. Connect all controllers before choosing the number of human players
for the clearest setup.

## Licensing boundary

N64Recomp is MIT-licensed and N64ModernRuntime is GPL-3.0. The Mario Party
decomp currently has no repository license, so public redistribution of its
code is not assumed to be permitted. HarkinianPad's original integration code
is all-rights-reserved. We can study its architecture, but this project must
write its own implementation unless explicit permission or a compatible
license is obtained.

Mario Party, Nintendo 64, iPad, and related marks belong to their respective
owners. No Nintendo game data is included.
