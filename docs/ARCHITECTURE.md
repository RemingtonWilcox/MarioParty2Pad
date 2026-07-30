# Architecture

The concrete Apple-platform gap analysis and acceptance order are tracked in
[IPADOS_PORT.md](IPADOS_PORT.md).

## What HarkinianPad actually did

HarkinianPad did not decompile Ocarina of Time from scratch. It starts from
Ship of Harkinian/Shipwright, an already mature native source port, then
maintains an iOS integration layer:

- arm64 iOS CMake/Xcode configuration and signing;
- SDL lifecycle/window handling;
- an existing Fast3D-to-Metal renderer;
- Files-visible game-data import;
- UIKit touch controls bridged into the existing controller system;
- iOS audio, pause/resume, safe-area, and packaging fixes.

That is why the result feels substantially better than generic emulation:
game logic is native code and the app can expose port-specific UI, rendering,
input, and quality-of-life features.

HarkinianPad's original patches are all-rights-reserved. MarioPartyPad uses
the design lessons, not copied implementation.

## Selected Mario Party route

```mermaid
flowchart LR
    ROM["User's clean US .z64"] --> ELF["Mario Party matching-decomp ELF"]
    ELF --> RECOMP["N64Recomp"]
    RECOMP --> GAME["Ahead-of-time C/C++ game code"]
    GAME --> RUNTIME["N64ModernRuntime / librecomp"]
    RUNTIME --> PLATFORM["MarioPartyPad platform layer"]
    PLATFORM --> DESKTOP["Windows test app"]
    PLATFORM --> IOS["arm64 iPadOS app"]
    DESKTOP --> RENDERER["N64 display-list renderer"]
    IOS --> METAL["Metal backend"]
```

The decomp is valuable even before every function has friendly source: its
linker layout, symbols, and 131 overlay definitions can produce the ELF
metadata the static recompiler needs. N64Recomp then converts MIPS functions
to portable C and emits relocation/lookup tables for overlays.

## Components

### Game-code input

Pinned source: `mariopartyrd/marioparty`.

Expected output: `build/marioparty.elf`. It requires the user's exact ROM to
split assets and verify the matching build. Generated data stays local.

### Static recompiler

Pinned source: `N64Recomp/N64Recomp`.

Host executables:

- `N64Recomp.exe` converts the game ELF to portable C/C++.
- `RSPRecomp.exe` converts the game's RSP microcode.

`recomp/marioparty.us.toml` specifies the ELF, entrypoint, host replacements,
stubs, and generated output paths. `recomp/aspMain.us.toml` separately
recompiles Mario Party's audio RSP program at the IMEM address selected by its
boot microcode.

### Runtime

Pinned source: `N64Recomp/N64ModernRuntime`.

- `ultramodern` reimplements core libultra behavior: threads, message queues,
  timers, controllers, audio, VI timing, and RSP tasks.
- `librecomp` bridges generated code to ultramodern and handles overlays,
  saves, and other N64 services.
- Project callbacks supply controller input, audio output, filesystem paths,
  and rendering.

### Rendering

The Windows baseline now uses pinned RT64 with its Direct3D/Vulkan backends.
RT64 is not an iPad Metal backend.

Milestones:

1. Use RT64 on desktop to prove that recompiled game logic, overlays, audio,
   and input boot correctly. This milestone is complete.
2. Define a renderer boundary that consumes the runtime's RSP/display-list
   tasks without leaking desktop APIs into game code.
3. Implement the iPad backend with Metal, ahead-of-time CPU code, SDL/UIKit
   lifecycle integration, and no executable-code generation.

An alternative worth prototyping is adapting an existing portable Fast3D
Metal implementation, subject to its license and the differences between
Mario Party's microcode and Shipwright's renderer contract.

### iPad app shell

The iPad target will:

- be an arm64, iPadOS 14+ Xcode/CMake target;
- import/validate the user's ROM through Files;
- extract only into the app's Documents/Application Support container;
- use SDL for controller/audio/window plumbing where it remains useful;
- provide an original UIKit touch overlay suitable for four-player controls;
- preserve save data across AltStore refreshes and in-place upgrades;
- ship no ROM or ROM-derived playable data.

All CPU game code is compiled ahead-of-time. Metal shader compilation is GPU
shader compilation and is separate from prohibited runtime CPU JIT behavior.

## Milestone gates

1. **Input gate:** exact ROM hash passes.
2. **ELF gate:** decomp builds a matching ROM and symbol-rich ELF.
3. **Recomp gate:** all main and overlay functions emit without unresolved
   fatal errors.
4. **Desktop boot gate:** stable title screen with video, audio, input, save.
5. **Gameplay gate:** complete a board and representative minigames.
6. **iOS compile gate:** unsigned arm64 app links on macOS/Xcode.
7. **Device gate:** Files import and gameplay work on the physical iPad.
8. **Packaging gate:** reproducible, ROM-free unsigned IPA.
