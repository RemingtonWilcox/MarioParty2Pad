# Verified status

Date: 2026-07-28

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

## Current gate

The next milestone is a desktop executable that registers the generated
section/overlay tables and supplies N64ModernRuntime's platform callbacks.
Rendering remains the largest component: the initial Windows proof can use a
desktop N64 display-list renderer, while the iPad target ultimately needs a
Metal backend and an original iPad app shell.
