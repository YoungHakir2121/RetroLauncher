# RetroLaunch repository instructions

- Source of truth: `docs/RETROLAUNCH_SPECIFICATION.md`.
- Use `docs/implementation-status.md` as the authoritative continuation ledger.
- Implement ISO C99/Win32 code only. No C++ or managed/browser runtimes.
- Preserve Windows XP SP3, Pentium III/no-SSE2, MSVCRT, loopback-only server, and security requirements.
- Keep all blocking I/O, process waiting, archive work, and network I/O off the UI thread.
- Never weaken TLS validation or encryption, or bundle Minecraft/Java files.
