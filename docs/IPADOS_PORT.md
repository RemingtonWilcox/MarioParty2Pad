# iPadOS port plan

This document records the verified platform gaps between the working Windows
runtime and a native arm64 iPadOS build. The iPad app will continue to use the
same statically recompiled Mario Party code. It will not emulate the N64 CPU,
generate executable CPU code at runtime, or bundle a ROM.

## Verified reusable pieces

- Mario Party's 27,741 generated functions are ordinary ahead-of-time C code
  and can be compiled for arm64.
- N64ModernRuntime already has Apple implementations for native thread names,
  memory allocation, timers, semaphores, and its renderer window-handle type.
- RT64 contains a Metal backend with explicit iOS conditionals.
- The recompiled Mario Party audio microcode is ordinary generated C++ and is
  not architecture-specific.
- EEPROM persistence is isolated behind the runtime data path and can point at
  the app container's Documents directory.

## Required platform work

### Same-thread Mario Party processes

Mario Party's `HuPrc` process manager is stackful. The Windows implementation
uses fibers so each process keeps its native call stack while all processes
remain on the owning N64ModernRuntime game thread.

The iPad implementation must preserve that same-thread invariant. Mapping each
process to a separate host thread was tested on Windows and rejected: it
correctly reached the scheduler, then failed because N64ModernRuntime's current
game-thread identity is thread-local.

The arm64 backend therefore needs a small stack-switching context that:

- switches stacks without allocating executable memory;
- saves the AArch64 callee-saved integer and floating-point registers;
- preserves FPCR/FPSR;
- keeps every Mario Party process on its owning host thread;
- deletes a suspended process without resuming its discarded guest stack.

RetroArch's public-domain `libco` AArch64 backend is a useful reference, but its
context definition must be audited for floating-point preservation before use.

### RT64's iOS shader build

RT64's renderer source recognizes iOS, but the pinned CMake shader pipeline is
currently a macOS build pipeline:

- it invokes the macOS Metal SDK;
- it builds helper executables inside the target build and then runs them;
- it produces embedded macOS `.metallib` data.

The iPad build must be split into host and target stages. Host-native tools
generate MSL, then `xcrun -sdk iphoneos metal` and `metallib` compile an
iOS-targeted library for embedding. The app must never attempt to execute an
iOS helper binary on the Mac during its build.

### App shell

The iPad target needs:

- an SDL/UIKit entry point and landscape Metal window;
- iOS SDL audio with interruption/background handling;
- up to four iOS-supported Bluetooth game controllers;
- a Files-visible Documents folder and first-run ROM import;
- SHA-1 validation of the exact USA ROM before launch;
- EEPROM saves under Documents so app refreshes preserve progress;
- a unique bundle identifier, Info.plist, icons, and unsigned IPA packaging.

Touch controls are a later input provider using the same four N64 port
callbacks. Physical controllers remain the first multiplayer acceptance gate.

## Build and acceptance order

1. Compile the generated CPU and audio-RSP libraries for arm64 iOS.
2. Compile and unit-test the same-thread arm64 process backend.
3. Produce iOS Metal shader blobs with host-native tools.
4. Link and install a signed ROM-free shell on the physical iPad.
5. Import and validate the private ROM through Files.
6. Reach the title screen with native video and audio on physical hardware.
7. Verify four-controller assignment, reconnects, and rumble where exposed.
8. Create progress, terminate the app, relaunch, and verify EEPROM persistence.
9. Exercise background/foreground and audio-route interruption handling.
10. Package a ROM-free unsigned IPA for personal signing.

Simulator success is useful but does not close the renderer, audio, controller,
or persistence gates. Those require the physical iPad.

## Device shell

`scripts/Build-and-Install-iPad.sh` configures an arm64 Xcode build, lets Xcode
manage the development provisioning profile, installs the resulting app with
`devicectl`, and launches it. The shell deliberately contains no ROM and makes
its Documents directory visible in Files. It links the same recompiled-code
target used by the eventual game app, establishing the signing, deployment,
architecture, and app-container path before renderer integration.
