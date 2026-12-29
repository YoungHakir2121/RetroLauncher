# RetroLaunch Handoff

## Start here

1. Read `AGENTS.md`.
2. Read `docs/RETROLAUNCH_SPECIFICATION.md`.
3. Read `docs/implementation-status.md`.
4. Read `docs/architecture.md` and `docs/security-model.md`.
5. Implement in source-module order: platform, profiles, minecraft, download,
   java, UI, F2F, installer, then hardening.

## Build and verify

```sh
make clean
make test
python3 -m py_compile tools/verify-pe.py tools/verify-instruction-set.py
```

Windows cross-build:

```sh
tools/build-launcher.sh
```

## Hard blockers

Do not invent cryptography or replace missing TLS/Noise dependencies with
placeholders. Do not mark Windows compatibility until the pinned i686
MinGW-w64/MSVCRT toolchain and the relevant physical systems are available.

## Module entry points

- `src/platform/`: storage, paths, logging
- `src/profiles/`: profile validation and persistence
- `src/minecraft/`: metadata parsing and launch-argument rules
- `src/download/`: cache and hash support
- `src/java/`: runtime discovery and process launch
- `src/ui/`: native Win32 presentation
- `src/f2f/`: identity, transport, and loopback proxies
- `src/app/`: startup and module orchestration

## Required behavior for new changes

- C99 only; no C++, managed code, browser runtime, or bundled game files.
- Use XP-compatible Win32 APIs and the MSVCRT build baseline.
- Keep blocking I/O off the UI thread.
- Bound every remote and file-derived length.
- Validate every metadata and archive path.
- Update `docs/implementation-status.md` after each meaningful batch.
