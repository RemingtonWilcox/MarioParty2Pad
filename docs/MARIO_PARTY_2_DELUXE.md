# Mario Party 2 Deluxe

## Product target

Mario Party 2 Deluxe is a native PC and iPad port built from the US release of
Mario Party 2. The first objective is exact, stable gameplay; the long-term
objective is a polished port with a Harkinian-style settings surface and
carefully selected ideas from Mario Party 3.

It is a separate game target, not a ROM loaded by the Mario Party 1 app. The
shared platform layer will provide rendering, audio, controllers, storage,
settings, and Apple lifecycle integration to both games.

## Verified starting point

| Input | Pinned value |
|---|---|
| Decomp | `mariopartyrd/marioparty2` |
| Revision | `020a95ae0021a5d6d4e39cf98628cb86faba129a` |
| Region | North America / USA |
| ROM SHA-1 | `166eda1c05670d337e2c3f15a5db528ae1e5d6e3` |
| Entrypoint | `0x80000400` |
| Expected ELF | `build/marioparty2.elf` |

The upstream layout contains 421 C subsegments and two assembly subsegments.
At the pinned revision, 410 C files still use assembly inclusion. That is
adequate for producing a symbol-rich matching ELF and statically recompiling
the original machine code, but it is not equivalent to a fully readable
source port.

No ROM, extracted asset, generated ELF, or generated playable data belongs in
Git.

## Architecture

```mermaid
flowchart LR
    MP1["Mario Party 1 game module"] --> SHARED["PartyPad platform"]
    MP2["Mario Party 2 game module"] --> SHARED
    MODS["Deluxe patches and options"] --> MP2
    SHARED --> VIDEO["RT64 / Metal video"]
    SHARED --> AUDIO["SDL audio"]
    SHARED --> INPUT["Four controller slots"]
    SHARED --> STORAGE["Saves and settings"]
    SHARED --> PC["Windows app"]
    SHARED --> IPAD["Signed iPad app"]
```

Game-specific code owns the entrypoint, overlay table, RSP programs,
scheduler bridges, save format, patches, and option hooks. Shared code owns
host lifecycle, renderer presentation, audio output, controller discovery,
settings persistence, and diagnostics.

This boundary avoids pretending that MP1 and MP2 have identical Hudson engine
internals while preserving the expensive platform work already proven on the
iPad.

## Delivery gates

1. Validate the user's clean US ROM and reproduce the matching MP2 ELF.
2. Generate CPU and RSP code with N64Recomp.
3. Boot the unmodified game on Windows using the shared platform layer.
4. Stabilize video, audio, overlays, saves, and four local controllers.
5. Compile the same game module ahead-of-time for arm64 iPadOS.
6. Finish a representative board and minigame suite on physical hardware.
7. Add the Deluxe settings shell and independently test each patch.
8. Package a reproducible ROM-free signed personal build.

## Deluxe feature order

### Tier 1: port fundamentals

- Per-player controller assignment, hot-plug recovery, and complete remapping.
- Integer, original-aspect, widescreen, and full-panel presentation modes.
- Audio latency and volume controls.
- Autosave-safe settings stored separately from the original EEPROM.
- Frame pacing and performance overlay.
- Quick restart, pause behavior, and skip-intro options.

### Tier 2: party-night quality of life

- Faster text, movement, roulette, CPU turns, and board-event animations.
- Optional minigame explanations and practice behavior.
- Configurable turn count and bonus-star rules.
- Controller test screen with four visible player slots.
- Presets: Original, Fast Party, Family, and Competitive.

### Tier 3: curated MP3 ideas

- Optional three-item inventory, implemented only after board state and UI
  extension points are understood.
- Duel and economy rule presets inspired by MP3 without blindly replacing
  MP2's board identity.
- Expanded custom rules and item availability.
- Extra boards, minigames, and cosmetic packs only when their code/data can be
  authored or supplied legally.

The initial release should preserve MP2 mechanics by default. Every gameplay
change must be opt-in, versioned, and visible in the match summary so players
know which rules are active.

## Immediate build contract

Prepare the upstream source and optionally validate a ROM:

```powershell
.\scripts\Bootstrap-MarioParty2.ps1 `
    -RomPath "C:\path\to\Mario Party 2 (USA).z64"
```

The script pins the known upstream revision and never copies the ROM into Git.
After the ROM gate passes, the next implementation step is the MP2 matching
ELF and N64Recomp configuration, followed by a desktop boot.

The reproducible local pipeline is:

```powershell
.\scripts\Build-MarioParty2Elf.ps1 `
    -RomPath "C:\path\to\Mario Party 2 (USA).z64"

.\scripts\Generate-MarioParty2RecompiledCode.ps1 `
    -RomPath "C:\path\to\Mario Party 2 (USA).z64"
```

The ELF build uses the installed WSL environment because the matching decomp
requires a Linux MIPS cross-toolchain. The generated code receives its own
directory so it cannot overwrite the working Mario Party 1 build.
