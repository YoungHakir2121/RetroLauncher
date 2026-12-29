# Specification audit and implementation risks

## Genuine contradictions or blocking decisions

1. The repository package is a specification-only source tree and contains no implementation.
2. The current execution environment has no i686 MinGW-w64/MSVCRT toolchain, NSIS, or Windows runtime. It cannot verify a 32-bit PE, XP imports, or Pentium III instructions.
3. No approved cryptographic implementation dependency is pinned or available. The project must not invent Noise or cryptographic primitives; F2F cryptography remains blocked until a separately auditable XP-compatible implementation is established.
4. The specification requires an exact compiler package and dependency source checksums. These cannot be invented and must be obtained from the real pinned build environment.
5. Real XP, Pentium III, Windows 10, and network-topology tests require external hardware and cannot be performed here.

## Architecture

- `platform/`: Win32 and host portability boundaries.
- `src/app/`: application state and module orchestration.
- `src/profiles/`: profile validation and offline UUID generation.
- `src/minecraft/`: metadata and launch argument processing.
- `src/download/`: bounded downloader and cache interfaces.
- `src/java/`: Java discovery and compatibility.
- `src/f2f/`: identity, invitation, handshake, and tunnel interfaces.
- `src/ui/`: native Win32 UI.
- `installer/`: NSIS installer.
- `tests/`: host-independent unit tests.

## Module boundary principle

Untrusted metadata, archives, commands, and network records enter only at bounded module interfaces. Filesystem and network operations stay off the UI thread. Cryptographic and transport implementations must expose explicit state machines and fail closed.
