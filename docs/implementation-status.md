# RetroLaunch implementation status

## Current position

- Specification version: 1.1
- Current milestone: M5 UI implemented; M6-M9 cryptographic/network work blocked
- Work batch: integrated implementation pass
- Repository source revision: working tree
- Release status: not release-ready; external hardware and dependency validation pending

## Implemented

- C99 Unicode Win32 application with profile, version, Java, diagnostics, and Friends/fail-closed status UI
- Build scripts for i686 MinGW-w64 and command-line PE/import/instruction audits
- PE32/i386, XP subsystem, and imported-DLL verifier
- Decoder-based x86 disassembly check that rejects XMM instructions outside the SSE1 allowlist
- Profile-name validation, Java-compatible UUID v3 construction through XP CryptoAPI, and Windows path-safety checks
- Portable-versus-installed data selection, persistent mode marker, and separate data directories
- Architecture, initial security model, repository instructions, and lock-file placeholders
- CI host tests and an Ubuntu cross-compiler smoke-build job
- Pure host-testable offline UUID MD5-v3 implementation validated against Java fixture
- Atomic profile list persistence and create/rename/delete/select operations
- Storage conflict prompt preserving both portable and installed markers
- Bounded JSON string extraction, Minecraft `${...}` substitution, and archive path safety
- SHA-1 cache integrity primitive and Java PE32/PE64 registry discovery scaffolding
- NSIS per-user installer/uninstaller with data-preservation default and explicit data removal
- Stronger PE import/offset/subsystem validation and PE32 architecture checks in auditors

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

Current final host evidence:

```text
make clean
make test
PASS
python3 -m unittest discover -s tests -p 'test_*.py'
Ran 4 tests
OK
python3 -m py_compile tools/verify-pe.py tools/verify-instruction-set.py tests/test_pe_audit.py
PASS
```

Additional implementation batch:

- Added Minecraft OS/architecture allow/disallow rule parsing with unknown-rule fail closed.
- Added Windows CreateProcess argument quoting with control-character rejection.
- Added UTF-8 rotating-log write interface and build script integration.
- Profile persistence now builds `profiles/profiles.txt` with a separator-safe join.
- Added a module-oriented repository handoff structure under `src/*`, test
  directories, license/certificate/localization reserves, and continuation docs.

The Java fixture was generated with `UUID.nameUUIDFromBytes("OfflinePlayer:test".getBytes(UTF_8))` and equals `530fa97a-357f-3c19-94d3-0c5c65c18fe8`. The Windows CryptoAPI path has not yet been compiled or run on Windows.

## Toolchain and dependency state

- i686 MinGW-w64 is unavailable in this execution environment; only host GCC is installed.
- NSIS is unavailable.
- Compiler revision/checksum and third-party dependency checksums have not been independently established; lock files are intentionally marked incomplete.
- The CI cross-compiler is a smoke-test environment, not the pinned release toolchain.
- No audited XP-compatible Noise implementation is pinned. F2F cryptographic work must not proceed by inventing primitives or state handling.
- The latest GitHub Actions run (commit `42c1cf1`) is `action_required` with no jobs started. The hosted Windows smoke-build has therefore not run; repository action approval is outside this session's access.

## Blocked work and safe external dependencies

- BearSSL/TLS 1.2, Monocypher/Noise, KCP, and miniupnpc are not pinned. This is a hard security boundary:
  no self-written cipher, fake Noise handshake, or certificate-bypass implementation is permitted.
- Official Minecraft metadata/download transport is therefore not release-implemented until the pinned
  TLS/CA implementation is established and endpoint compatibility is proven.
- NSIS source is present but NSIS and Windows packaging validation are unavailable on this host.
- F2F is represented as blocked in the UI and protocol documentation. No LAN tunnel or relay claims are made.

## Validation boundary

The host C tests, PE-auditor unit tests, Python syntax checks, and decoder smoke check passed locally. The Win32 launcher and storage modules have not been compiled. Do not infer Windows compatibility from the host checks.

## External validation still required

- Real XP SP3/Pentium III (no SSE2)
- Windows 10 x86 and x64
- Installer on XP and Windows 10
- Minecraft metadata/download/launch matrix
- LAN and cross-network F2F, NAT, relay, approval, and server-isolation scenarios

## Next actions

1. Establish an exact i686 MinGW-w64/MSVCRT distribution, package checksums, and compiler/binutils versions.
2. Pin and independently verify BearSSL, a full Noise implementation or audited Monocypher-backed implementation,
   KCP, and miniupnpc revisions, licenses, source hashes, build flags, CRT, and SSE evidence.
3. Implement official manifest/download/cache integration only after TLS certificate/SNI/endpoint gates pass.
4. Build and manually validate the launcher and NSIS installer on Windows XP SP3/Pentium III and Windows 10.
