# RetroLaunch — GitHub Copilot repository instructions

## Source of truth
- Read `docs/RETROLAUNCH_SPECIFICATION.md` before making changes.
- The specification is the product and engineering contract. Preserve all MUST and MUST NOT requirements.
- If the specification conflicts with existing code, do not silently change either. Identify the conflict and propose the smallest safe resolution.
- `docs/implementation-status.md` is the authoritative progress ledger. Read it before work and update it after each meaningful batch.

## Non-negotiable engineering constraints
- Launcher: ISO C99 and native Win32 API; one 32-bit x86 PE executable.
- Compatibility targets: Windows XP SP3 x86, Windows 10 x86 and x64; Pentium III-class CPU without SSE2.
- Use the pinned i686 MinGW-w64/MSVCRT toolchain. Do not introduce UCRT, .NET, C++, Go, Rust, Electron, browser runtimes, or bundled Java.
- Do not statically import APIs unavailable on Windows XP SP3. Newer APIs require dynamic resolution and a tested XP fallback.
- Audit all final binaries and static dependencies for PE architecture/subsystem, imports, runtime dependencies, and SSE2-or-newer instructions.
- Keep blocking network, disk, archive, and process-wait operations off the UI thread.
- Bound all untrusted input, buffers, allocations, queues, packets, retries, JSON, and archive processing.
- Validate all metadata-derived and archive paths against traversal and escape.

## Minecraft and security
- Do not bundle or redistribute Minecraft game files, assets, libraries, server JARs, or Java runtimes.
- Never bypass Microsoft authentication, claim offline profiles are Microsoft-authenticated, or claim unsupported public-server compatibility.
- Never disable TLS certificate validation or silently accept an EULA.
- F2F traffic must be authenticated and encrypted on LAN and Internet paths. Do not invent cryptography.
- Complete the specified Noise protocol correctly and verify official test vectors.
- Host Minecraft server and guest TCP proxy must bind to loopback only. Never expose the offline-mode server to LAN/public interfaces.
- Do not forward Minecraft application data before Noise handshake completion and explicit host approval.
- Never put private keys, invitation secrets, or credentials in logs.

## Continuous autonomous implementation
- Progress through milestones M0–M11 in dependency order. A milestone boundary is a quality gate, not a reason to stop or request permission.
- After each milestone: implement, build what is buildable, run relevant tests, fix regressions, record evidence, then proceed to the next independent task.
- Hardware/network tests that cannot be run in the current environment must be marked pending; continue independent work. Never fabricate results.
- Stop only for a genuine hard blocker: unresolved mandatory contradiction, unsafe cryptographic uncertainty, unverified mandatory dependency with no safe alternative, destructive action requiring authorization, or an unisolatable architecture/legal decision.
- Do not use stubs, TODO-only implementations, pseudocode, fake success paths, or empty handlers for required behavior.
- If output/context limits interrupt work, update `docs/implementation-status.md` with the exact continuation point and resume from it without restarting or asking the user to say “continue”.
- Never claim a build or test ran unless it actually ran. Distinguish implemented, built, automated-tested, manually-tested, and externally unverified.
- Do not mark the product release-ready while any release-blocking acceptance test remains pending.

## Required progress ledger
Maintain `docs/implementation-status.md` with:
- current milestone and work batch;
- milestone state and completed/remaining files;
- exact build/test commands and observed results;
- pending manual hardware/network tests;
- known defects, risks, and unresolved decisions;
- next three concrete actions;
- truthful release-readiness status.

## Coding standards
- Check return values and error paths.
- Prefer small, explicit C modules with documented interfaces.
- Use UTF-8 internally and Unicode Win32 W APIs at OS boundaries.
- Keep dependency versions, licenses, checksums, patches, and build flags pinned in lock files.
- Add tests for malformed inputs, state transitions, timeouts, replay/reordering, resource exhaustion, and cleanup.
- Update relevant architecture/security documentation when behavior or interfaces change.
