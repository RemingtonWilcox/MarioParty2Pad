# Verified status

Date: 2026-08-01

## Pinned upstream revisions

| Component | Revision | License observed |
|---|---|---|
| `mariopartyrd/marioparty` | `26dca4f3cf2dab1839bc1de3579b7227b65b9ee6` | No license file |
| `mariopartyrd/marioparty2` | `020a95ae0021a5d6d4e39cf98628cb86faba129a` | No license file |
| `N64Recomp/N64Recomp` | `ffb39cdad1da5de07eaaa48bd1db4a89a7986771` | MIT |
| `N64Recomp/N64ModernRuntime` | `ae1ffbb909d9f93c88c41830deb539f7feef5ed2` | GPL-3.0 |
| `rt64/rt64` | `23cab603c4f9f4a8b369b38e036f1aa484603878` | MIT |
| `chrissotraidis/harkinianpad` | `bcc650378bd50c70be3aceb4a4900727e94fa247` | Original integration all-rights-reserved |

## Local verification

- Windows 11, Visual Studio 2022 Build Tools, CMake 4.3.2.
- `N64Recomp.exe`, `RSPRecomp.exe`, and supporting targets built in Release.
- `ultramodern.lib` and `librecomp.lib` built in Release after applying
  `patches/n64modernruntime-msvc.patch`.
- Mario Party's configuration declares `build/marioparty.elf`.
- The decomp contains 616 C files and 131 overlay segments.
- The expected US ROM/build SHA-1 is
  `1159bd56730094bfc71be30113e1cfc8bacf34f3`.
- The supplied ROM passed header and SHA-1 validation.
- The decomp rebuilt the complete ROM byte-for-byte and produced a 39.4 MiB
  symbol-rich MIPS ELF with 30,210 symbols.
- N64Recomp parsed 27,741 symbols/functions and generated 142 C translation
  units plus the overlay lookup implementation (about 72.4 MiB total).
- `MarioPartyRecompiledCode.lib` compiled successfully with MSVC and is
  15,079,996 bytes.
- The initial configuration is tracked at `recomp/marioparty.us.toml`.
- `__LeoBootGame2` is stubbed because the matching ELF labels scrambled 64DD
  IPL data as a function; it is outside the normal cartridge path.
- `patches/n64recomp-static-overlay-jal.patch` makes a direct jump to Mario
  Party's shared overlay address use the runtime active-section lookup and
  fixes upstream's missing comma between its `longjmp` and Banjo symbol names;
  the runtime's pinned nested N64Recomp gets the equivalent comma fix from
  `patches/n64modernruntime-n64recomp-longjmp.patch`.
- `MarioPartyPad.exe` now supplies a Win32 shell, game registration, generated
  section/overlay registration, an RT64 renderer, SDL audio, and SDL input.
- Hudson's `setjmp`/`longjmp` process scheduler is bridged to resumable Windows
  fibers, retaining each process's native host stack across guest yields.
- Mario Party code DMA now registers the dynamically loaded overlay with
  N64ModernRuntime before indirect function dispatch.
- Mario Party's audio ABI program is recompiled from ROM offset `0xB8730` at
  its boot-selected IMEM address `0x04001080`. The host snapshots the game's
  transient double-buffered command lists before guest scheduling can recycle
  them.
- Two no-argument probes launched successfully from both the project directory
  and the executable directory while resolving the same private ROM and save.
- An eight-second Release regression probe validates the US ROM, enters the recompiled
  entrypoint, starts eight guest threads, and exits cleanly on a timer.
- Runtime tracing confirmed that Mario Party registers its VI retrace message
  and that N64ModernRuntime repeatedly delivers and consumes it.
- The verified probe renders 1,477 N64 graphics display lists and executes 872
  recompiled audio RSP tasks without a crash.
- SDL received the first native 800-frame stereo buffer during the probe.
- Controller hot-plugging retains player slots by Windows device path when a
  disconnected controller returns, with connection and disconnection logs.
- Visual QA showed the rendered Mario Party opening scene and dialogue in the
  RT64 window.
- Xcode 26.3 successfully compiled all 142 generated translation units and
  N64ModernRuntime for a physical `iphoneos` arm64 target. The resulting
  `libMarioPartyRecompiledCode.a` is a 9.5 MiB arm64 archive with 144 objects.
- The native iPad app now boots Mario Party's recompiled entrypoint on physical
  hardware, creates an RT64 Metal swap chain on a UIKit `CAMetalLayer`, and
  processes the game's real display lists.
- All 56 RT64 shaders are precompiled for `air64-apple-ios16.0` and embedded in
  the arm64 iPhoneOS static library. The complete signed app installs and
  launches through Xcode without AltStore.
- SDL's iOS backends provide native audio and four Bluetooth controller slots.
  Physical-device verification detected an Xbox Wireless Controller as Player
  1 and queued the first 800-frame stereo N64 buffer.
- The iOS audio latency report is capped to one VI interval so Mario Party's
  signed 16-bit buffer request cannot underflow when iOS temporarily reports a
  larger host queue.
- The pinned SLJIT Apple allocator needed a missing no-op write/execute guard
  definition to compile for iOS. Live code mods remain unused; removing the
  live-recompiler subsystem entirely is required before a distribution build.

## Current gate

The desktop boot gate has real video, audio, keyboard input, four SDL
controller slots, one-click private-ROM discovery, and a correctly sized
512-byte EEPROM save at `runtime-data/saves/marioparty.us.bin`. The physical
iPad gate now has native Metal video, audio, and Bluetooth controller discovery.
The remaining verification gate is representative board/minigame play,
four-player input assignment, and EEPROM save persistence on the iPad.

## Mario Party 2 Deluxe bootstrap

- The clean US ROM passed SHA-1 validation:
  `166eda1c05670d337e2c3f15a5db528ae1e5d6e3`.
- The pinned decomp rebuilt the ROM byte-for-byte and produced a 41,121,128
  byte symbol-rich MIPS ELF.
- N64Recomp parsed 52,872 functions and generated 172 translation units plus
  relocation metadata for 115 overlays.
- RSPRecomp generated MP2's `aspMain` audio microcode from ROM offset
  `0xBF560`.
- The native `MarioParty2Pad.exe` links as a separate target while sharing the
  RT64, SDL, controller, and host-runtime platform with Mario Party 1.
- A clean 10-second Windows probe started nine native game threads, submitted
  622 display lists, ran 590 non-graphics RSP tasks, and queued the first
  640-frame native stereo audio buffer.
- The MP2-selected arm64 target builds, signs, installs, and launches as
  `com.remington.marioparty2pad` on the physical iPad.
- An in-app diagnostics panel reports four independent Bluetooth controller
  slots with live N64 buttons and analog-stick values without consuming input.
- Audio telemetry records queue depth, empty-queue observations, producer gaps,
  and sample-rate changes. Identical sample-rate requests no longer rebuild the
  SDL conversion stream.
- MP2's own audio-task constructor is replaced with a host bridge that
  snapshots both transient command buffers into isolated 64 KiB slots before
  the guest scheduler can recycle them. A 20-second warm regression processed
  1,190 audio RSP tasks with every observed command list snapshotted.
- The iPad renderer now uses a fixed 4x internal resolution and double
  buffering. The prior automatic mode rounded the 2048-pixel display height up
  to a wasteful 9x N64 render target, which overloaded framebuffer-heavy board
  previews and star flyovers.
- Matching Windows and iPad renderer telemetry records display-list counts,
  VI register transitions, and the most recent graphics task so scene-specific
  RT64 Metal artifacts can be compared against the desktop backend.
- The next gate is a physical two-to-four-controller test and a captured
  reproduction of the map-selection/star-location audio and graphics artifacts.

## Developer-preview distribution work

- The iPad shell no longer starts its one-shot runtime before validating game
  input. A first-launch UIKit screen opens Apple's Files picker, accepts either
  a raw `.z64` or a ZIP, locates a 32 MiB candidate inside the archive, verifies
  the exact Mario Party 2 USA SHA-1, and only then persists and launches it.
- Imports use a validated staging file and atomic replacement. A wrong game,
  wrong revision, unreadable provider file, oversized input, or ZIP without the
  supported ROM cannot overwrite a valid installed ROM.
- Existing validated ROMs still boot automatically. Imported ROMs are excluded
  from iCloud backup and remain inside the Files-visible app container with
  settings and EEPROM data.
- The target is now explicitly iPad-only and includes an original app icon,
  versioned build metadata, an empty-data-collection privacy manifest, and the
  existing fullscreen/drawable synchronization fixes.
- `Package-iPad-Preview.sh` builds an unsigned generic-device app, strips stale
  signing state, embeds the scoped rights notice and discovered dependency
  licenses, creates an IPA, audits it, and writes a SHA-256 sidecar.
- `Audit-iPad-Package.sh` rejects Simulator/non-arm64 products, non-iPad
  products, signing material, ROM-like files, and known supported-ROM hashes.
- Windows MP2 was rebuilt after these shared build changes. A fresh 12-second
  regression processed 902 display lists and 710 other RSP tasks cleanly.
- Xcode compiled the new UIKit importer from a clean generic-device build. The
  resulting 0.1.0 preview IPA is arm64, iPad-only, unsigned, and 19 MiB
  uncompressed; both the app and final IPA passed the package audit with 58
  embedded third-party license files and no game/signing data.
- A deliberate negative-package test inserted a ROM into a temporary unpacked
  IPA. The release audit rejected that exact file, and the temporary test tree
  was removed afterward.
- A separately identified signed import-test build installed on the physical
  iPad without replacing the working app. Its clean first-launch screen and
  Files-based **Choose ROM** flow were confirmed manually.
- Remaining technical acceptance items are raw/ZIP import, wrong-ROM
  preservation, in-place update, representative gameplay, and multi-controller
  testing on the physical iPad.
- Public distribution remains blocked by the unlicensed Mario Party 2 decomp
  and corresponding-source review described in `RIGHTS_AND_LICENSES.md`.
