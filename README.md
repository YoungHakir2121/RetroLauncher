# RetroLaunch

RetroLaunch is a native Windows launcher project for Minecraft: Java Edition. The authoritative product contract is [`docs/RETROLAUNCH_SPECIFICATION.md`](docs/RETROLAUNCH_SPECIFICATION.md).

## Current implementation

The repository now includes a native C99/Win32 shell, profile persistence,
portable/installed storage conflict handling, offline UUID fixtures, metadata
and path helpers, Java discovery interfaces, and PE/auditor improvements.
Unpinned TLS, complete Noise, KCP, relay, and cross-network networking remain
hard blocked rather than replaced with insecure implementations. See
[`docs/implementation-status.md`](docs/implementation-status.md).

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

## Development handoff

Use [`docs/handoff-for-glm.md`](docs/handoff-for-glm.md) as the continuation
guide. Repository-wide rules are in [`AGENTS.md`](AGENTS.md), and module
interfaces are documented by the headers under `src/*/*.h`.
