# Verified status

Date: 2026-07-29

## Pinned upstream revisions

| Component | Revision | License observed |
|---|---|---|
| `mariopartyrd/marioparty` | `26dca4f3cf2dab1839bc1de3579b7227b65b9ee6` | No license file |
| `N64Recomp/N64Recomp` | `ffb39cdad1da5de07eaaa48bd1db4a89a7986771` | MIT |
| `N64Recomp/N64ModernRuntime` | `ae1ffbb909d9f93c88c41830deb539f7feef5ed2` | GPL-3.0 |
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
  section/overlay registration, and diagnostic renderer/RSP callbacks.
- Hudson's `setjmp`/`longjmp` process scheduler is bridged to resumable Windows
  fibers, retaining each process's native host stack across guest yields.
- Mario Party code DMA now registers the dynamically loaded overlay with
  N64ModernRuntime before indirect function dispatch.
- A ten-second RelWithDebInfo probe validates the US ROM, enters the recompiled
  entrypoint, starts eight guest threads, and exits cleanly on a timer.
- Runtime tracing confirmed that Mario Party registers its VI retrace message
  and that N64ModernRuntime repeatedly delivers and consumes it.
- The verified probe submits 727 N64 graphics display lists and 593 other RSP
  tasks without a crash.

## Current gate

The game-code and dynamic-overlay path now advances far enough to submit real
graphics work. The current callback only counts and discards display lists.
The next gate is a desktop renderer backend that turns those lists into a
visible title-screen frame, followed by audio and controller input. iPadOS
remains the second platform target after the desktop runtime is visibly and
interactively proven.
