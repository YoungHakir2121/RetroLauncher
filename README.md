# RetroLaunch

RetroLaunch is a native Windows launcher project for Minecraft: Java Edition. The authoritative product contract is [`docs/RETROLAUNCH_SPECIFICATION.md`](docs/RETROLAUNCH_SPECIFICATION.md).

## Current implementation

The repository includes an initial C99/Win32 window, explicit portable/installed storage selection and directory setup, profile-name and path-validation foundations, a Windows CryptoAPI-backed offline UUID routine, and build/audit scripts. The reusable task prompt is [`retrolaunch-implement.prompt.md`](retrolaunch-implement.prompt.md). This is not a complete launcher and is not release-ready. See [`docs/implementation-status.md`](docs/implementation-status.md) for verified work and outstanding acceptance checks.

## Local checks

Run host-independent checks with:

```sh
make test
```

For the launcher smoke build, install a compatible i686 MinGW-w64/MSVCRT toolchain and GNU binutils, then run:

```sh
tools/build-launcher.sh
```

On Windows, `tools/build-launcher.bat` uses the same compatibility baseline. Both scripts run the PE and instruction-set audits. Passing a smoke build is not proof of Windows XP/Pentium III compatibility; that requires the pinned toolchain and the real hardware tests in the specification.

The CI cross-compiler is used only for smoke builds. `toolchain.lock` remains incomplete until the exact compiler package, version, revision, and checksum have been established.
