# RetroLaunch implementation status

## Current position

- Current milestone: M1 foundation in progress
- Repository baseline: specification-only files; native application source has now been added
- Release status: not release-ready

## Implemented

- C99 Unicode Win32 window entry point and XP-oriented application manifest
- Build scripts for i686 MinGW-w64 and command-line PE/import/instruction audits
- PE32/i386, XP subsystem, and imported-DLL verifier
- Decoder-based x86 disassembly check that rejects XMM instructions outside the SSE1 allowlist
- Profile-name validation, Java-compatible UUID v3 construction through XP CryptoAPI, and Windows path-safety checks
- Portable-versus-installed data selection, persistent mode marker, and separate data directories
- Architecture, initial security model, repository instructions, and lock-file placeholders
- CI host tests and an Ubuntu cross-compiler smoke-build job

## Local verification evidence

Commands and observed output:

```text
make clean
make test
PASS
python3 -m unittest discover -s tests -p 'test_*.py'
....
----------------------------------------------------------------------
Ran 4 tests in 0.003s

OK

python3 -m py_compile tools/verify-pe.py tools/verify-instruction-set.py tests/test_pe_audit.py
PASS (exit 0)

python3 tools/verify-instruction-set.py build/tests
PASS: decoder inspected 625 instructions; no non-SSE1 XMM opcode found

python3 tools/verify-pe.py /bin/ls
FAIL: missing DOS header
PASS: rejected non-PE input
```

`build/tests` is the Linux host test executable, not RetroLaunch.exe. The instruction-set result above does not validate the launcher binary. The Windows application/storage sources have not yet been compiled because the exact i686 toolchain is unavailable locally.

The Java fixture was generated with `UUID.nameUUIDFromBytes("OfflinePlayer:test".getBytes(UTF_8))` and equals `530fa97a-357f-3c19-94d3-0c5c65c18fe8`. The Windows CryptoAPI path has not yet been compiled or run on Windows.

## Toolchain and dependency state

- i686 MinGW-w64 is unavailable in this execution environment; only host GCC is installed.
- NSIS is unavailable.
- Compiler revision/checksum and third-party dependency checksums have not been independently established; lock files are intentionally marked incomplete.
- The CI cross-compiler is a smoke-test environment, not the pinned release toolchain.
- No audited XP-compatible Noise implementation is pinned. F2F cryptographic work must not proceed by inventing primitives or state handling.
- The latest GitHub Actions run (commit `42c1cf1`) is `action_required` with no jobs started. The hosted Windows smoke-build has therefore not run; repository action approval is outside this session's access.

## Validation boundary

The host C tests, PE-auditor unit tests, Python syntax checks, and decoder smoke check passed locally. The Win32 launcher and storage modules have not been compiled. Do not infer Windows compatibility from the host checks.

## External validation still required

- Real XP SP3/Pentium III (no SSE2)
- Windows 10 x86 and x64
- Installer on XP and Windows 10
- Minecraft metadata/download/launch matrix
- LAN and cross-network F2F, NAT, relay, approval, and server-isolation scenarios

## Next actions

1. Establish and verify the exact MSVCRT compiler distribution, revision, and checksums.
2. Resolve and pin audited, compatible TLS/Noise/transport dependencies before networking implementation.
3. Use the pinned toolchain for the real launcher PE/import/SSE audit, then complete profile persistence and logging.
