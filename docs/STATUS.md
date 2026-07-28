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

## Current blocker

Generating the game ELF requires the user's legally acquired clean US ROM.
No matching Mario Party ROM was found in the currently inspected download
location. Once supplied, the next command path is ROM validation, decomp
setup/build, ELF inspection, and creation of the first N64Recomp config.

