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
  Party's shared overlay address use the runtime active-section lookup.
- `MarioPartyPad.exe` now supplies a Win32 shell, game registration, generated
  section/overlay registration, and diagnostic renderer/RSP callbacks.
- A five-second Release probe validates the US ROM, enters the recompiled
  entrypoint, starts seven guest threads, and exits cleanly on a timer.
- Runtime tracing confirmed that Mario Party registers its VI retrace message
  and that N64ModernRuntime repeatedly delivers and consumes it.
- The probe currently submits zero display lists and zero other RSP tasks.

## Current gate

Mario Party's Hudson process scheduler uses guest `setjmp`/`longjmp` to suspend
and resume gameplay coroutines. Literal C recompilation restores the emulated
registers but cannot recreate the discarded native C call stack, so the first
gameplay process does not yet advance far enough to submit a graphics task.

The next patch should map those Hudson processes to resumable host contexts
(Windows fibers are the leading desktop approach), while preserving the guest
process structure and yield values. Once the first display list arrives, the
diagnostic renderer can be replaced with a real N64 display-list backend.
iPadOS remains the second platform target after this game-code gate is solved.
