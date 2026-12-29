# Contributing

RetroLaunch is a native C99/Win32 project. Changes must preserve the Windows XP
SP3, Pentium III, MSVCRT, 32-bit PE32, and fail-closed security constraints.

Before implementation:

1. Read `docs/RETROLAUNCH_SPECIFICATION.md`.
2. Read `docs/handoff-for-glm.md`.
3. Update `docs/implementation-status.md`.
4. Run `make test`.
5. Record external hardware or network tests separately from automated tests.

Do not add unpinned dependencies or replace cryptographic requirements with
invented implementations.
