<!-- Converted from RetroLaunch Engineering Specification v1.1 DOCX. Review tables and code formatting before treating this as a release artifact. -->

# RETROLAUNCH
## Product Requirements, Technical Architecture and Implementation Specification
Document version: 1.0
Status: Implementation baseline
Date: 29 December 2026
Working product name: RetroLaunch
Target implementation model: GLM-5.3-Flash, milestone-based code generation
Primary game: Minecraft: Java Edition

### Document purpose
This document is the authoritative product and engineering specification for RetroLaunch. It defines what must be built, which platforms must be supported, how the launcher and its installer are expected to behave, how friend-to-friend (F2F) networking is structured, and how completion is verified.
The specification deliberately separates launcher compatibility from Minecraft game compatibility. A 32-bit launcher executable must run on Windows XP SP3 and Windows 10 (both x86 and x64). This does not mean that every Minecraft version or Java runtime can run on every one of those systems.
The terms MUST, MUST NOT, SHOULD, and MAY are normative requirements. A MUST requirement is a release blocker unless this document is formally revised.
### 1. Product vision
RetroLaunch is a small, native Windows launcher for Minecraft: Java Edition. It is designed to be useful on old x86 hardware while remaining practical on Windows 10. Its priorities are:
1. Legacy compatibility. The launcher must run on Windows XP SP3, including a real Pentium III system without SSE2.
2. Low resource use. The launcher must remain responsive and lightweight. Performance targets must never justify unsafe code or broken compatibility.
3. Offline-first operation. Once a game version and its required files have been downloaded and validated, the launcher must be able to start that installed version without an Internet connection.
4. Friend-to-friend multiplayer. Friends should be able to connect without a mandatory central account, matchmaking, or hosting service. Direct connectivity is attempted first; an optional relay is used where configured and reachable.
5. Secure networking. Every RetroLaunch F2F tunnel, including a tunnel between computers on the same LAN, must be authenticated and encrypted.
6. Simple installation. Users must be able to run the portable executable or install the application through a separate, straightforward Windows installer.
7. Transparent limitations. The application must explain compatibility and network failures in understandable language rather than silently failing or claiming unsupported functionality.
8. Respect for Minecraft rights and services. RetroLaunch must not bundle or redistribute Minecraft game files, must not impersonate an official Mojang or Microsoft product, and must not bypass Microsoft account authentication or other access controls.
### 2. Scope and release boundaries
#### 2.1 Version 1 scope
Version 1 includes:
• Native Win32 desktop interface in English and Russian.
• Local offline profiles.
• Minecraft Java Edition version manifest and version metadata handling.
• Download, validation, caching, and offline reuse of game files.
• Java runtime discovery and compatibility checks.
• Launching supported Minecraft versions.
• F2F friend identities based on public keys.
• Copy-and-paste invitation and reply codes exchanged through any external messenger.
• Encrypted F2F networking over UDP, with a direct-connectivity ladder and optional relay support.
• Hosting a supported official Minecraft server JAR on loopback only, subject to explicit EULA acceptance.
• Portable mode and a separate Windows installer/uninstaller.
• Diagnostics, safe logging, and clear error messages.
#### 2.2 Explicitly out of scope for Version 1
Unless a later version of this specification changes the scope, Version 1 does not include:
• Microsoft account login, password collection, or token storage.
• Authenticated access to online-mode Minecraft servers.
• Skins, entitlement checks, or Microsoft/Xbox online services.
• Mod loaders, mod-pack management, or automatic mod installation.
• Voice chat.
• Automatic self-update of the launcher.
• Public matchmaking, a central friend directory, or a mandatory RetroLaunch account.
• A centrally operated public relay service.
• Guaranteed connectivity through every NAT, carrier-grade NAT, firewall, VPN, or UDP-blocking network.
Important authentication limitation: Version 1 uses local offline profiles and an offline-mode Minecraft server for the private F2F hosting feature. This does not authenticate a Microsoft account or prove ownership of a Minecraft username. It must not be presented as a way to bypass official authentication. Users are responsible for owning and using Minecraft in accordance with the applicable terms.
### 3. Deliverables and executable model
The product consists of two Windows executables with separate responsibilities.
#### 3.1 RetroLaunch.exe — the launcher
The launcher MUST:
• Be a native 32-bit x86 PE executable.
• Run on Windows XP SP3 x86, Windows 10 x86, and Windows 10 x64.
• Be written in C99 using the Win32 API.
• Have no dependency on .NET, Electron, Java for the launcher itself, UCRT, or third-party runtime DLLs.
• Use only Windows system DLLs that are available on Windows XP SP3, unless an API is dynamically resolved and a verified XP-compatible fallback exists.
• Support portable mode without installation.
• Keep its user interface responsive while downloading, extracting, launching, or operating a network tunnel.
• Store no Microsoft passwords, access tokens, or private credentials.
A single 32-bit launcher binary is the compatibility target. On Windows 10 x64, the launcher may start a 64-bit Java runtime as a separate process. On Windows 10 x86 and Windows XP x86, only compatible 32-bit Java runtimes can be used.
#### 3.2 RetroLaunch-Setup.exe — the installer
The installer MUST be a separate, lightweight 32-bit Windows executable. NSIS is the selected installer technology, subject to a real Windows XP SP3 test of the exact compiler/runtime used to build the installer.
The installer MUST provide:
• English and Russian interface text.
• Installation directory selection.
• Per-user installation by default, without administrator privileges.
• An optional all-users installation only when the user explicitly chooses it and has sufficient permissions.
• Start Menu shortcut creation.
• Optional Desktop shortcut creation.
• Registration in the standard Windows installed-programs list where supported.
• A proper uninstaller.
• Upgrade installation that preserves user data.
• An uninstall choice to keep or remove user data. Keeping data must be the safe default.
• Clear error messages when the destination is not writable or a file is locked.
The installer MUST NOT bundle Minecraft JARs, assets, libraries, server JARs, or Java runtimes. It installs RetroLaunch files only.
#### 3.3 Portable and installed modes
Portable mode stores application data under a dedicated data directory beside the launcher executable. It MUST NOT silently write to AppData, Program Files, or another external directory. If the portable directory is read-only, the launcher must explain the problem and offer a clear alternative; it must not silently switch modes.
Installed mode stores mutable user data in the current user's AppData location. Program binaries may reside under the selected installation directory, but profiles, game files, settings, logs, friend keys, and worlds MUST NOT require write access to Program Files.
The first launch must make the selected storage mode clear to the user.
### 4. Platform and compatibility requirements
#### 4.1 Required launcher platforms
| Operating system / hardware | Launcher | Java / Minecraft expectations |
| --- | --- | --- |
| Windows XP SP3 x86, Pentium III | Full launcher support; no SSE2 may be assumed | Legacy game versions only, limited by a compatible 32-bit Java runtime, OpenGL driver, CPU, and memory |
| Windows XP SP3 x86, newer CPU | Full launcher support | Versions supported by the installed 32-bit Java runtime and hardware; no modern-version guarantee |
| Windows 10 x86 | Full launcher support | Only game versions for which a compatible 32-bit Java runtime and native libraries exist |
| Windows 10 x64 | Full launcher support | Broadest game-version support; launcher may start 64-bit Java |


Windows XP is a legacy target. Current official Minecraft services and current game releases may require newer operating systems and runtimes. RetroLaunch must not claim that current Minecraft releases are supported on XP.
#### 4.2 Minecraft compatibility decision
The launcher must determine eligibility per selected game version. It must consider, where the metadata or a maintained compatibility rule provides the information:
• Required Java major version.
• Java process architecture (32-bit or 64-bit).
• Windows architecture.
• CPU instruction-set requirements.
• Required native libraries.
• Known OpenGL/GPU limitations.
• Version-specific launch-argument format.
If a version's requirements cannot be determined reliably, the launcher must label compatibility as unknown and must not describe it as tested. An advanced override may let an informed user attempt a version, but the default list must hide or clearly mark known-incompatible versions.
The absence of an SSE2 processor is a launcher build constraint. It does not imply that a Java runtime or Minecraft client will run without SSE2.
#### 4.3 Hardware baseline
The minimum hardware validation target is a real Pentium III-class x86 system with Windows XP SP3 and no SSE2. The launcher must not require SSE2, SSE3, SSSE3, SSE4, AVX, or later instructions.
A virtual machine running on a modern host CPU is not sufficient proof of CPU-instruction compatibility.
### 5. Build system and binary constraints
#### 5.1 Language and API
• Implementation language: ISO C99.
• Platform API: Win32 API.
• No C++, Go, Rust, .NET, Electron, browser UI, or embedded web runtime.
• Use Unicode Win32 entry points and APIs (W functions) at the Windows boundary.
• Internal text encoding: UTF-8.
• All filesystem paths and user-visible text must handle Cyrillic correctly.
#### 5.2 Toolchain
Use a 32-bit i686 MinGW-w64 GCC toolchain configured for MSVCRT, not UCRT. The exact compiler package, GCC version, MinGW-w64 revision, binutils version, threading model, exception model, CRT configuration, and checksums MUST be recorded in toolchain.lock before feature development begins.
Do not assume that any arbitrary MinGW-w64 release is XP-compatible. Verify the generated executable's PE subsystem, imports, runtime dependencies, and instruction set. Do not mix static libraries built against incompatible CRT configurations. Rebuild all C dependencies with the pinned toolchain wherever practical.
The launcher must not require libgcc, libwinpthread, UCRT, or other non-system runtime DLLs at execution time. Static linking is required for third-party runtime dependencies; Windows system DLLs remain normal OS imports.
#### 5.3 Compiler baseline
The build must target Pentium III-class x86 while explicitly preventing SSE2 and newer code generation. The following are baseline flags to validate against the pinned GCC version:
`-std=c99`
`-Os`
`-march=pentium3`
`-mtune=pentium3`
`-mno-sse2`
`-mfpmath=387`
`-D_WIN32_WINNT=0x0501`
`-DWINVER=0x0501`
`-static`
`-mwindows`
`-municode`
`-Wl,--major-subsystem-version,5,--minor-subsystem-version,1`
The toolchain may require additional flags to disable later instruction sets. Any flag change must be recorded and justified. Do not add a compiler flag merely because it appears in an example; verify that the pinned compiler accepts it and that it produces the intended code.
SSE1 instructions are permitted because Pentium III supports SSE1. SSE2 and all newer instruction sets are forbidden in the final executable and every statically linked dependency.
#### 5.4 Windows API compatibility
Do not statically import Vista-or-later APIs. Examples of APIs that MUST NOT be required include:
• GetTickCount64
• inet_pton / inet_ntop
• SRW locks
• Condition variables
• InitOnceExecuteOnce
• BCrypt APIs
• SHGetKnownFolderPath
• IFileDialog
Use XP-compatible alternatives. If an optional newer API is dynamically resolved, the XP fallback must be implemented and tested. Do not rely on optional Windows updates or POSReady updates.
Use GetTickCount for ordinary elapsed-time measurement where appropriate, and compare elapsed durations using wrap-safe unsigned arithmetic. GetTickCount wraps after approximately 49.7 days. Timeouts and keepalive logic MUST remain correct across this wraparound.
#### 5.5 Imports and dependencies
Maintain an explicit, reviewed allowlist of imported Windows system DLLs and functions. The initial expected DLL set is:
kernel32.dll
user32.dll
gdi32.dll
comctl32.dll
comdlg32.dll
shell32.dll
ole32.dll
advapi32.dll
ws2_32.dll
iphlpapi.dll
msvcrt.dll
This is a review baseline, not permission to import any function from those DLLs without checking its minimum supported Windows version. Additional imports require a written compatibility justification and XP test.
Candidate C libraries, subject to pinning, license review, and XP/SSE verification:
• BearSSL for TLS.
• cJSON for JSON parsing.
• miniz for ZIP handling.
• Monocypher for cryptographic primitives.
• KCP for reliable transport over UDP.
• miniupnpc for UPnP IGD discovery and port mapping.
The selected libraries do not provide the complete application. In particular, Monocypher is a primitive library; it is not a complete Noise Protocol Framework implementation. KCP is a reliable ARQ component and does not replace the application's framing, security, congestion policy, or peer authorization.
For every dependency, dependencies.lock MUST record the exact upstream project, release tag or commit hash, source URL, license, source archive checksum, local patches, build flags, and verification results. Do not use an unpinned master branch in a release build.
#### 5.6 Application manifest
Use a Windows application manifest with common controls version 6 and DPI-awareness settings compatible with XP and Windows 10. Include only compatibility declarations that are appropriate and harmless on XP. The launcher must not request elevation by default.
### 6. Application data, profiles, and storage
#### 6.1 Offline profiles
The user can create, rename, delete, and select local profiles.
For Version 1, Minecraft profile names must be 3 to 16 characters and match:
[A-Za-z0-9_]{3,16}
Generate the offline UUID using the Java UUID.nameUUIDFromBytes version-3 algorithm for the UTF-8 bytes of:
OfflinePlayer:<name>
The implementation must be validated against test fixtures generated by a reference Java implementation. Apply the RFC 4122 version and variant bits exactly as Java does.
Some Minecraft versions require an access-token argument even in offline launch flows. If such an argument is required, use a clearly non-secret placeholder appropriate to that version. Never present it as a valid Microsoft or Mojang token, never send it to a server, and never store a user password or real access token.
#### 6.2 Profile and friend data
Store profiles, settings, logs, game metadata, downloaded libraries, assets, and friend identities in separate directories. Private F2F keys must be stored separately from ordinary logs and configuration exports.
Private keys MUST NOT be included in logs, crash reports, installer diagnostics, invitation codes, or exported settings. Do not log invitation tokens. Diagnostic export must redact sensitive values by default.
#### 6.3 File-system safety
All paths derived from remote metadata or archive entries must be validated before use. Reject absolute paths, drive prefixes, UNC paths, .. traversal, invalid path components, and any archive entry that could write outside the intended extraction root. Normalize and verify the final destination before creating a file.
Downloaded JSON, ZIP archives, and network responses must have explicit size and nesting limits. Never allocate memory based solely on an untrusted declared length.
### 7. Minecraft metadata, downloads, and offline operation
#### 7.1 Official metadata sources
Use the official Java Edition version manifest:
`https://piston-meta.mojang.com/mc/game/version_manifest_v2.json`
Download the per-version JSON identified by the manifest. Use its metadata to identify the client JAR, libraries, native classifiers, asset index, asset objects, Java requirement, and server JAR when one is provided.
For asset objects, use the official content-addressed asset endpoint:
`https://resources.download.minecraft.net/<first-two-hash-characters>/<full-hash>`
Use the library and artifact URLs present in official version metadata, including the official Minecraft library host where specified. Do not invent download URLs or rely on obsolete endpoints.
#### 7.2 Version JSON compatibility
Support both legacy minecraftArguments and modern arguments formats. Implement:
• OS and architecture rules.
• allow and disallow actions.
• Feature conditions used by version metadata.
• Variable substitution for all supported placeholders.
• Library downloads and native classifiers.
• Asset index download and asset object mapping.
• Legacy asset layouts, including virtual and map_to_resources, where required by the version.
• Version-specific logging configuration where supplied.
Unknown rule forms must fail safely and be reported. Do not silently interpret an unknown rule as allow.
#### 7.3 HTTPS client
Use WinSock with BearSSL as the initial TLS backend, subject to the compatibility gate below. BearSSL 0.6 supports TLS up to 1.2, not TLS 1.3. The application must therefore test every required official endpoint with the selected TLS configuration and must not claim that future TLS 1.3-only endpoints will work.
TLS requirements:
• TLS 1.2 must be enabled.
• TLS 1.0 and TLS 1.1 must be disabled for the launcher downloader.
• Certificate-chain validation must be enabled.
• Hostname validation and SNI must be correct.
• HTTPS redirects must remain HTTPS and must be restricted to approved Mojang/Microsoft-controlled download hosts or explicitly documented hosts in official metadata.
• Reject redirects to HTTP, loopback, private-network targets, unexpected ports, and hosts outside the allowlist.
• Limit redirect count.
• Never provide an option to disable certificate verification.
• Handle system clock errors with a clear message.
Because Windows XP certificate stores are old, use a reviewed CA root bundle compiled with the application. Document its source, retrieval date, checksum, and update process. A stale CA bundle must be treated as an operational risk. Version 1 has no automatic launcher updater, so root-bundle updates are delivered through signed/verified application releases or another explicitly documented update mechanism.
If the selected TLS library cannot validate certificates correctly on XP or cannot connect to required official endpoints, stop and present the issue as an architecture blocker. Do not lower TLS security to make downloads appear to work.
#### 7.4 Download engine
The downloader must support:
• At most two simultaneous downloads by default.
• Connect, response, and overall timeouts.
• Retry with bounded exponential backoff.
• Resume using HTTP Range only when response semantics prove that the resumed bytes match the existing partial file.
• Correct handling of HTTP 200, 206, 3xx, 4xx, 5xx, and 416 responses.
• Safe handling of Content-Length and chunked transfer encoding.
• Bounded headers and response bodies.
• Cancellation and cleanup.
• Progress reporting that does not block the UI thread.
• Atomic finalization: download to a temporary file, validate it, then rename it into the cache.
Verify every file against the checksum supplied by official metadata. Use SHA-1 when that is the only official checksum supplied for that object; use a stronger official checksum when the metadata provides one. A checksum is an integrity check against the metadata source, not a substitute for HTTPS authentication.
#### 7.5 Offline-first behavior
Once a version's complete required file set has been downloaded and validated, starting that version must not require an Internet connection. The launcher must not perform an online check merely to display the Play button or start a fully installed version.
If a required file is missing or fails validation while offline, explain exactly which dependency is unavailable and offer the user a way to reconnect and repair the installation.
Cache the version manifest and per-version metadata. A stale manifest must not invalidate an already installed version.
### 8. Java discovery and game launching
#### 8.1 Java discovery
Find Java runtimes through:
• Windows registry (including the appropriate 32-bit and 64-bit views where available).
• A runtime directory beside the executable, if the user has placed a runtime there.
• A path selected by the user.
• A manually configured path stored in settings.
Do not bundle Java in Version 1.
For each candidate runtime:
• Verify that the executable exists and is runnable.
• Determine the Java major version.
• Determine the executable architecture from its PE header or another reliable method.
• Check whether that architecture can run on the current Windows architecture.
• Compare the runtime against the selected Minecraft version requirements.
• Do not infer architecture from the launcher architecture.
If old metadata has no javaVersion object, use a documented compatibility table for known versions. Mark any inference as inferred, not metadata-confirmed.
#### 8.2 CPU and version filtering
Detect the processor instruction set safely. The launcher itself must not execute SSE2 to perform this check. On a Pentium III-class system, the launcher must remain functional and should show only tested legacy versions by default. Provide an advanced “Show incompatible or unverified versions” option with clear warnings.
The launcher cannot guarantee OpenGL support from CPU information alone. Where graphics compatibility is unknown, explain that the game may fail because of the driver or GPU.
#### 8.3 Launch process
• Build the command line from the selected version metadata and the profile values.
• Quote Windows arguments correctly; do not concatenate untrusted values into a shell command.
• Start Java with CreateProcessW.
• Keep the launcher UI responsive.
• Capture stdout/stderr where possible and write bounded, rotating logs.
• Show a useful crash summary and the last relevant log lines.
• Clean up per-launch native extraction safely.
• Do not delete user worlds or configuration as part of crash cleanup.
Set default heap values conservatively using available physical memory and system architecture. Let the user edit the maximum heap. Apply JVM flags only when supported by the selected Java version. -XX:+UseSerialGC may be considered for single-core or low-memory machines, but must be compatibility-tested rather than blindly appended.
#### 8.4 Game launch arguments
Use version metadata as the primary source of launch arguments. For multiplayer quick-join arguments, use a version-specific implementation only when the selected version is confirmed to support it. If no supported quick-join argument exists, display the loopback address and port for the user to enter in Minecraft manually. Do not assume one set of --server, --port, or quick-play arguments works across every Minecraft version.
### 9. Friend-to-friend multiplayer architecture
#### 9.1 Design principles
F2F multiplayer must:
• Work without a mandatory central RetroLaunch account or matchmaking server.
• Use invitation and reply codes that users exchange through an external messenger.
• Authenticate peers by cryptographic public key.
• Encrypt every tunnel, including LAN tunnels.
• Attempt direct connectivity before using a configured relay.
• Never expose the offline-mode Minecraft server directly to the LAN or public Internet.
• Explain when network conditions prevent a direct connection.
The F2F feature provides connectivity between invited RetroLaunch peers. It is not a replacement for official Minecraft account authentication and does not authenticate users on arbitrary public servers.
#### 9.2 Peer identity
Each installation generates a long-term X25519 static key pair using a cryptographically secure random-number source. The public key is the peer's stable network identity. A friend entry contains:
• Public key.
• User-supplied nickname.
• Optional note.
• First-seen and last-seen timestamps.
• Approval/trust state.
The private key must be generated using the Windows CryptoAPI CryptGenRandom API on XP-compatible builds (or another source proven to exist on XP). It must fail closed if secure randomness cannot be obtained. Do not use rand(), timestamps, process IDs, MAC addresses, or a home-grown PRNG as a key-generation source.
CryptGenRandom is deprecated on current Windows in favor of newer APIs, but it is documented as available on Windows XP. Do not statically import a newer BCrypt function into the XP binary. If a later Windows-specific RNG path is added, it must be dynamically resolved and the XP path must remain fully functional.
Store private keys in the user's data directory with restrictive file permissions where supported. Provide a deliberate key backup/export and restore mechanism only if it can protect private material safely. A key reset must warn that friends will see a new identity.
#### 9.3 Invitation and reply codes
Use a versioned, bounded, Base32 text format suitable for copy-and-paste. The encoded structure must include only the fields required for connection setup, such as:
• Format/protocol version.
• Invitation identifier.
• Host static public key.
• One-time cryptographically random invitation token.
• Host network candidates (when known).
• Creation and expiry times.
• Checksum for typo detection.
The guest reply code must include the invitation identifier/token, guest public key, and the guest's available network candidates.
Requirements:
• Codes must have a strict maximum decoded size and strict field-length limits.
• Unknown versions and malformed fields must be rejected.
• Expired and already-consumed invitation tokens must be rejected.
• A checksum is only for detecting typing errors; it is not authentication.
• The invitation token is not a substitute for Noise authentication or host approval.
• The UI must warn that invitation/reply codes may contain public IP addresses and should be shared privately.
• Do not include private keys, Microsoft tokens, or passwords in codes.
• Use explicit user actions to copy, paste, display, and consume codes.
The host must approve every new peer key before any Minecraft application data is forwarded. A pending peer may exchange only the bounded handshake and approval metadata required to identify the peer. Unknown peers must not receive game data, worlds, files, or other application data before approval.
#### 9.4 Cryptographic handshake
Use the Noise Protocol Framework pattern:
Noise_IK_25519_ChaChaPoly_BLAKE2b
The host's static public key is carried in the invitation so the guest can authenticate the intended host. The Noise handshake must be implemented according to the published Noise specification. Monocypher may provide the required primitives, but the project must implement the Noise state machine correctly or use a separately audited, XP-compatible Noise implementation.
Requirements:
• Match the official Noise protocol definition exactly.
• Verify published test vectors for the selected pattern and cipher suite.
• Correctly handle handshake state, transcript hash, key derivation, and transport keys.
• Use the Noise transport state and nonce counters correctly.
• Never reuse a transport nonce with the same key.
• Reject malformed, truncated, oversized, replayed, or out-of-state messages.
• Use authenticated encryption; do not invent a cipher, MAC, key exchange, or handshake variant.
• Do not forward Minecraft payload until the handshake is complete and the host has approved the peer.
The implementation must document exactly how invitation tokens are bound to a handshake/session. Do not treat a public key or checksum as proof that an invitation has not been copied.
#### 9.5 Tunnel transport and TCP proxy
Minecraft Java Edition game traffic uses TCP. The F2F layer must expose a local TCP endpoint to the guest and forward the byte stream through an encrypted UDP transport to the host.
The logical data path is:
Guest Minecraft client
-> guest loopback TCP listener
-> framed Noise transport records
-> reliable ordered KCP transport
-> encrypted UDP datagrams
-> host UDP transport
-> KCP reassembly / ordered delivery
-> Noise decryption
-> host TCP connector bound to 127.0.0.1
-> local Minecraft server
The implementation must define and document record framing, maximum record size, maximum datagram size, session identifiers, timeout rules, and error handling. KCP must be used as a reliable ordered transport component, not as a security layer. The exact layering must preserve the ordering required by the Noise transport counters; do not feed out-of-order datagrams directly into a sequential Noise transport state.
Use conservative datagram sizing to avoid IP fragmentation. The exact KCP MTU and record limits must be configurable or selected from tested values. Implement bounded queues, back-pressure, send pacing, per-peer rate limits, and memory limits. KCP does not remove the need for an application-level congestion and resource policy.
Version 1 should use one KCP session per Minecraft TCP connection. Do not add multiplexing until the single-session protocol is stable and tested.
The guest loopback listener must bind only to 127.0.0.1 (and ::1 only if IPv6 loopback is fully supported). It must never bind to 0.0.0.0 or a public/LAN address.
#### 9.6 Connection strategy
Use this connection sequence:
1. Same LAN: discover and try direct private-address candidates. The traffic remains authenticated and encrypted.
2. UPnP IGD: request a temporary UDP mapping where the router supports it. Record the mapping and remove it when the session ends or the application exits cleanly.
3. STUN and UDP hole punching: discover server-reflexive candidates through configurable STUN services, exchange candidates through the invite/reply workflow, synchronize connection attempts, and test reachability.
4. Optional relay: if direct connection fails and the user has configured a compatible relay, send the already-encrypted tunnel records through it.
5. Failure report: if no path works, show the likely reason and a useful next step. Do not claim that every NAT topology can be traversed.
STUN is an auxiliary discovery service, not a mandatory account or matchmaking service. The STUN server operator can observe the public IP address and request metadata. Provide a configurable server list and a privacy notice. Do not silently depend on an undocumented public STUN server.
#### 9.7 UPnP and Windows Firewall
UPnP router mapping does not guarantee that Windows Firewall will permit traffic. The launcher must:
• Report the local UDP port and the detected mapping status.
• Detect common local bind/socket failures.
• Explain when Windows Firewall may be blocking traffic.
• Offer clear manual instructions.
• Avoid silently changing system firewall policy.
• Work without administrator privileges where possible.
• Use a random or user-configurable UDP port and avoid assuming that port 25565 is the F2F UDP port.
Only open the minimum required UDP mapping. Remove mappings on shutdown where possible and use a bounded lease so abandoned mappings expire.
#### 9.8 Relay behavior
A relay forwards opaque encrypted tunnel packets. It must not terminate the Noise session or decrypt Minecraft payload. A relay can still observe source IP addresses, connection times, packet sizes, and traffic volume; the UI and documentation must say so.
Version 1 supports a user-configured relay endpoint. No public RetroLaunch relay service is required or implied. A reference relay server may be delivered as a separate optional component, but it must not be confused with the Windows launcher executable or made a prerequisite for direct F2F connectivity.
The relay protocol must include authentication/rate limiting, bounded packet sizes, connection quotas, idle timeouts, and abuse controls. If UDP is blocked by the network, Version 1 may still fail even when a UDP relay is configured. A TCP/TLS relay fallback is a future extension and must be specified and tested separately; do not claim it exists until implemented.
#### 9.9 Hosting the Minecraft server
The host may start an official Minecraft server JAR only when the selected version metadata provides a server download and a compatible Java runtime exists.
Server requirements:
• The server binds to 127.0.0.1 only.
• online-mode=false is used only for the private, loopback-only server behind the authenticated F2F tunnel.
• The server must never listen on a public or LAN interface.
• RCON must be disabled unless a later, separately secured management design is approved.
• The user must explicitly review and accept the current Minecraft EULA before the launcher writes an accepted EULA state.
• Do not silently accept the EULA.
• Do not expose server console commands to remote peers.
• Do not grant operator privileges to guests by default.
• Use the server whitelist where supported, while clearly explaining that offline-mode usernames are not cryptographically authenticated.
• Host performance requirements must be checked separately. A Pentium III is a join-only target by default; do not recommend it as a server host.
Identity limitation: Noise authenticates the RetroLaunch peer key. An offline-mode Minecraft username can still be spoofed by an authenticated peer unless the launcher implements and validates a version-aware Minecraft login-protocol parser that binds the peer key to the login name. Version 1 must not claim such a binding unless it is implemented and tested for every supported protocol version. Until then, the UI must state that the peer key is the network identity and the Minecraft name is not proof of account identity. Guest operator privileges must remain disabled by default.
#### 9.10 F2F diagnostics
Show meaningful stages and failure reasons, for example:
• Invitation invalid or expired.
• Peer key changed.
• Waiting for host approval.
• Local UDP socket unavailable.
• LAN candidate failed.
• UPnP unsupported or mapping failed.
• STUN unavailable.
• Hole punching timed out.
• Relay not configured or unreachable.
• Remote peer did not complete Noise handshake.
• Host Minecraft server is not running.
• Host loopback TCP connection failed.
Do not label every failure “NAT problem”. Diagnostics must distinguish the layer that failed where the available evidence permits.
### 10. Security requirements
The following are release-blocking:
• No hard-coded cryptographic secrets.
• No homemade cryptography or custom cipher suites.
• No private keys, invitation secrets, or access tokens in logs.
• No unbounded network reads, JSON parsing, ZIP extraction, or allocations.
• No path traversal in archives or metadata-derived paths.
• No public/LAN bind for the private Minecraft server or guest loopback proxy.
• No Minecraft data forwarding before successful Noise handshake and explicit host approval.
• No TLS certificate-verification bypass.
• No remote server console or RCON exposure.
• No silent EULA acceptance.
• No silent change to Windows Firewall settings.
• No unsupported claim that the offline profile is a Microsoft-authenticated identity.
All cryptographic and networking modules must have tests for malformed inputs, state transitions, timeouts, replay/reordering behavior, resource exhaustion, and disconnect cleanup.
### 11. User interface and performance
#### 11.1 Main window
Use a native Win32 interface. The UI must remain readable at 800 x 600. The main window should include:
• Profile selector and profile management.
• Minecraft version selector.
• Play button.
• Download/repair progress.
• Friends tab.
• Host / Join actions.
• Settings.
• Log and diagnostics view.
All primary actions must be discoverable without reading a manual. Use consistent labels and clear progress/error states. English and Russian must be complete, not partially translated.
#### 11.2 Responsiveness
The UI thread must never perform blocking network, disk, archive extraction, Java process waiting, or tunnel I/O. Use XP-compatible synchronization primitives and bounded worker queues. Do not import Vista-only threading APIs.
#### 11.3 Performance targets
The following are optimization targets, not permission to weaken security or compatibility:
• Launcher executable target: approximately 2 MB or smaller, if achievable without removing required security or compatibility functionality.
• Idle launcher memory target: below 20 MB on a representative clean start, measured consistently.
• Warm start target: below 2 seconds on a Pentium III 800 MHz system with storage and OS conditions recorded.
If a target cannot be achieved, report measured results and the reason. Do not use UPX or another executable packer unless the packed binary passes antivirus, import, startup, XP, and instruction-set tests. Binary size is subordinate to correctness and security.
### 12. Installer acceptance requirements
The installer must be tested separately from the launcher on:
• Windows XP SP3 x86.
• Windows 10 x86.
• Windows 10 x64.
Test at minimum:
1. Fresh per-user installation without elevation.
2. Installation into a path containing spaces.
3. Installation into a path containing Cyrillic characters.
4. Start Menu and optional Desktop shortcuts.
5. Normal launch after installation.
6. Upgrade over an existing installation without losing profiles or keys.
7. Uninstall while preserving user data.
8. Uninstall with explicit removal of user data.
9. Repair/reinstall after a partially failed installation.
10. Installation failure due to insufficient disk space or a locked file.
The installer must not modify global PATH, replace system DLLs, install drivers, or require a reboot for a normal installation.
### 13. Testing and release acceptance
#### 13.1 Build verification
For every release build:
• Record source revision, toolchain lock, dependency lock, compiler commands, and output hashes.
• Verify PE machine type is 32-bit x86.
• Verify PE subsystem version is compatible with Windows XP SP3.
• List every imported DLL and imported function.
• Confirm every statically linked dependency was built with the pinned CRT and instruction-set policy.
• Scan the final executable for SSE2 and later instructions using a decoder-aware disassembly or equivalent instruction-set audit. A simple grep of a short mnemonic list is not sufficient.
• Confirm there are no unresolved runtime dependencies on UCRT, libgcc, libwinpthread, or non-system DLLs.
• Run the executable on real Windows XP SP3 hardware and Windows 10 x86/x64.
#### 13.2 Functional test matrix
| Area | Required tests |
| --- | --- |
| Startup | XP SP3 Pentium III; Windows 10 x86; Windows 10 x64 |
| UI | 800 x 600; English; Russian; Cyrillic paths and profile names where supported |
| Profiles | Create, rename, delete, select; offline UUID test fixtures |
| Downloads | Fresh download, interrupted download, resume, retry, bad checksum, offline cache |
| Security | Invalid TLS certificate, wrong hostname, redirect to non-HTTPS, oversized response, path traversal archive |
| Java | 32-bit and 64-bit runtimes; wrong major version; missing Java; invalid Java path |
| Launch | At least one real legacy Minecraft version on XP; supported version on Windows 10 x86; supported current/modern version on Windows 10 x64 where runtime and hardware permit |
| F2F LAN | Two separate PCs; encrypted tunnel; disconnect/reconnect; host approval |
| F2F Internet | Two different home networks; direct connection attempt; UPnP; STUN; hole punching |
| Relay | Configured relay; server unreachable; timeout; bandwidth and resource limits |
| Server isolation | Verify server listens only on 127.0.0.1; verify no public/LAN exposure |
| Installer | Full matrix in Section 12 |


A virtual machine may be used for ordinary regression tests, but it does not replace the real Pentium III acceptance test.
#### 13.3 F2F test scenarios
At minimum, test:
• Same subnet.
• Two different home routers.
• One side behind double NAT, where available.
• One side behind carrier-grade NAT, where available.
• UPnP disabled.
• Windows Firewall blocking the UDP port.
• UDP packet loss, delay, duplication, and reordering.
• Host application shutdown during a session.
• Guest application shutdown during a session.
• Expired invitation and reused invitation token.
• Unknown key and rejected friend.
• Peer key changed after reinstall.
• Relay loss during active gameplay.
Record the network topology and test outcome. Do not claim universal NAT traversal from a small number of successful tests.
### 14. Development milestones
Every milestone is a review gate. GLM must stop after the milestone deliverables and wait for the user's build/test results before generating the next milestone.
| Milestone | Deliverable | Exit criteria |
| --- | --- | --- |
| M0 | Pinned build environment, empty native window, build and audit scripts | Runs on XP SP3 and Windows 10; x86 PE; imports and instruction-set checks pass |
| M1 | Data paths, settings, local profiles, logging | Portable/installed path separation; Cyrillic paths; UUID fixtures pass |
| M2 | HTTPS/TLS and metadata parser | Official manifest and version JSON load on XP; certificate validation and limits pass |
| M3 | Downloader and cache | Download, resume, validation, offline reuse, ZIP safety pass |
| M4 | Java discovery and game launch | One tested legacy version launches offline; Windows 10 launch path works |
| M5 | Complete main UI and localization | English/Russian UI; worker-thread responsiveness; 800 x 600 layout |
| M6 | F2F identity, invite/reply codes, Noise handshake | Test vectors pass; unknown peers blocked; peer approval works |
| M7 | LAN encrypted tunnel and loopback TCP proxies | Two PCs on one LAN play through the encrypted tunnel |
| M8 | STUN, UPnP, UDP hole punching, diagnostics | Two different home networks connect in documented supported cases |
| M9 | Configurable relay support | Relay forwards opaque ciphertext; limits and failure handling pass |
| M10 | NSIS installer and uninstaller | XP and Windows 10 installation matrix passes; data preservation works |
| M11 | Hardening, performance, release packaging | Full test matrix, real Pentium III audit, final documentation and release hashes |


Milestones may be split into smaller sub-milestones, but must not be silently skipped or declared complete with stubs.
### 15. Release checklist
A release candidate is acceptable only when all of the following are true:
• The launcher binary runs on real Windows XP SP3 Pentium III hardware.
• The same launcher binary runs on Windows 10 x86 and x64.
• No SSE2 or newer instructions are required by the launcher or its statically linked code.
• There are no unapproved Vista-or-later imports.
• At least one documented legacy Minecraft version starts offline on the XP test system with a compatible Java runtime and graphics driver.
• The downloader validates official metadata and files and handles interruption safely.
• Offline launch works after a complete installation.
• LAN F2F traffic is encrypted and authenticated.
• Host approval is enforced before Minecraft traffic is forwarded.
• The Minecraft server binds only to loopback.
• Cross-network tests and relay limitations are documented honestly.
• The installer works on all required Windows targets and preserves data by default.
• No game files or Java runtimes are bundled in the product distribution.
• Known limitations are visible in the documentation and UI.
### 16. Required project files
The implementation repository should contain, at minimum:
`/README.md`
`/CHANGELOG.md`
`/LICENSES/`
`/docs/`
architecture.md
security-model.md
f2f-protocol.md
compatibility-matrix.md
build-and-test.md
`/toolchain.lock`
`/dependencies.lock`
`/build/`
build-launcher.bat
build-installer.bat
verify-pe.bat
verify-imports.bat
verify-instruction-set.bat
`/src/`
`/app/`
`/ui/`
`/profiles/`
`/minecraft/`
`/download/`
`/java/`
`/f2f/`
`/platform/`
`/resources/`
`/locales/`
`/certificates/`
`/installer/`
RetroLaunch.nsi
`/tests/`
`/unit/`
`/integration/`
`/fixtures/`
`/dist/`
The exact file tree may evolve, but dependency locks, build scripts, verification scripts, tests, and architecture/security documentation are mandatory.
### 17. External technical references
These sources define important external interfaces and constraints. The implementation team must re-check them when pinning dependencies and before release because external services and documentation can change.
• Minecraft Java Edition system requirements and current OS support: https://help.minecraft.net/hc/en-us/articles/4409225939853-Minecraft-Java-Edition-System-Requirements
• Minecraft EULA: https://www.minecraft.net/en-us/eula
• Minecraft Usage Guidelines: https://www.minecraft.net/en-us/usage-guidelines
• Minecraft Java version manifest format: https://minecraft.wiki/w/Version_manifest.json
• Minecraft version JSON format: https://minecraft.wiki/w/Client.json
• Noise Protocol Framework: https://noiseprotocol.org/noise.html
• Monocypher documentation: https://monocypher.org/
• BearSSL supported protocol versions: https://bearssl.org/support.html
• BearSSL X.509 validation: https://bearssl.org/x509.html
• KCP upstream project: https://github.com/skywind3000/kcp
• miniupnp / miniupnpc upstream project: https://github.com/miniupnp/miniupnp
• NSIS features and Windows compatibility: https://nsis.sourceforge.io/Features
• MinGW-w64 MSVCRT vs UCRT notes: https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-doc/howto-build/ucrt-vs-msvcrt.txt
• Microsoft `CryptGenRandom` API and minimum client version: https://learn.microsoft.com/en-us/windows/desktop/api/Wincrypt/nf-wincrypt-cryptgenrandom
• Microsoft `GetTickCount` rollover behavior: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-gettickcount

## 18. Master implementation prompt for GLM-5.3-Flash
Use the complete specification above as the project contract. Paste the following prompt together with this document when starting a GLM session.
You are a senior Windows systems programmer, C99 engineer, and network-protocol implementer. You are building RetroLaunch according to the attached Product Requirements, Technical Architecture and Implementation Specification.

The specification is the source of truth. Do not silently change its requirements, replace functionality with stubs, or claim that untested code works.

NON-NEGOTIABLE PRODUCT REQUIREMENTS

1. Produce two executables:
- RetroLaunch.exe: one native 32-bit x86 launcher executable for Windows XP SP3, Windows 10 x86, and Windows 10 x64.
- RetroLaunch-Setup.exe: a separate lightweight installer that is compatible with Windows XP SP3 and Windows 10.
2. Use C99 and the Win32 API for the launcher. No C++, Go, Rust, .NET, Electron, browser runtime, or bundled Java.
3. The launcher must not require SSE2 or newer CPU instructions. The real minimum CPU test is a Pentium III.
4. Use a pinned i686 MinGW-w64 toolchain configured for MSVCRT, not UCRT. Record exact versions and checksums before implementation.
5. Do not statically import APIs that are unavailable on Windows XP SP3. Do not use Vista-or-later APIs unless dynamically resolved with a tested XP fallback.
6. Use the named third-party libraries only after pinning their exact source revisions, licenses, checksums, and build settings. Do not invent cryptography.
7. Monocypher supplies cryptographic primitives; it is not a complete Noise implementation. Implement the specified Noise protocol correctly or identify and justify a compatible audited implementation.
8. The F2F tunnel must remain encrypted on LAN and over the Internet. Host approval must occur before Minecraft application data is forwarded.
9. The host Minecraft server must bind to 127.0.0.1 only. Never expose an offline-mode server to a LAN or public interface.
10. The installer must preserve user data by default and provide an explicit choice to remove it.
11. Do not bundle Minecraft files, assets, libraries, server JARs, or Java runtimes.
12. Do not claim Microsoft-account authentication, official online-server compatibility, universal NAT traversal, or key-to-Minecraft-name binding unless the corresponding functionality is actually implemented and tested.

HOW TO WORK

A. Start by auditing the specification. List only genuine contradictions, missing decisions, and implementation risks. Do not repeat requirements as if they were problems.
B. Propose a concrete module architecture and complete repository file tree. Define module interfaces before implementing interdependent modules.
C. Create toolchain.lock and dependencies.lock first. For every dependency, give the upstream URL, exact tag/commit, license, source checksum, build flags, CRT choice, and XP/SSE verification method. If an exact compatible revision cannot be verified, stop and explain the blocker rather than inventing a version.
D. Deliver M0 only in the first implementation response. Do not start M1 or later milestones until the user supplies test results and explicitly asks you to continue.
E. For each milestone, output every new or changed project file in full. Do not use ellipses, omitted sections, TODO placeholders, pseudocode in place of implementation, or phrases such as "rest unchanged".
F. Do not retype third-party library source. Provide exact pinned upstream references, build scripts, and configuration patches instead.
G. Check all return values and error paths. Bound all buffers, input lengths, archive entries, JSON sizes, queues, network packets, retries, and memory allocations.
H. Keep blocking disk, network, process-wait, and archive operations off the UI thread.
I. Never claim that you ran or tested the program. State clearly which tests are automated, which commands the user must run, and which hardware tests remain outstanding.
J. If an instruction in the specification is technically impossible or conflicts with another requirement, stop at that point, explain the conflict precisely, and propose the smallest safe change. Do not silently weaken the requirement.

REQUIRED FORMAT FOR EACH MILESTONE RESPONSE

1. Milestone scope and short implementation plan.
2. Architecture decisions and module interfaces relevant to this milestone.
3. Complete contents of every new or changed file, each preceded by its repository path.
4. Exact build commands for the pinned toolchain.
5. Exact verification commands and expected results:
- PE machine type and subsystem version.
- Full imported DLL/function list.
- Runtime dependency check.
- Decoder-aware audit for SSE2 and newer instructions in the final executable and statically linked code.
- Relevant unit and integration tests.
6. Manual test instructions for Windows XP SP3 and Windows 10, with expected results.
7. Known limitations and tests not yet performed.
8. A clear statement that the milestone is awaiting the user's test results.

QUALITY GATES

- Never mark a milestone complete if it contains stubs for required behavior.
- Never call LAN-only transport a completed Internet F2F implementation.
- Never call an unauthenticated or unencrypted tunnel secure.
- Never treat a checksum as a replacement for TLS certificate validation or peer authentication.
- Never accept an EULA silently.
- Never claim the launcher supports a Minecraft version merely because its metadata can be downloaded.
- Never trade XP compatibility, memory safety, or cryptographic correctness for a smaller executable.

BEGIN NOW

First provide the specification audit, module architecture, repository file tree, toolchain/dependency pinning plan, and M0 implementation only. Stop after M0.

End of specification.

## 19. Continuous autonomous development protocol (v1.1)
Status: Normative amendment. This section supersedes any conflicting instruction in Sections 14 and 18 that requires the AI implementation agent to stop after a milestone, wait for user test results, or ask the user to explicitly authorize the next milestone. All technical, security, compatibility, licensing, and product requirements elsewhere in this specification remain in force.
### 19.1 Primary objective: continue until the project is implemented
- The implementation agent MUST work autonomously through milestones M0–M11 in dependency order and continue after completing each milestone.
- The agent MUST NOT stop merely because a milestone has ended, because a response has become long, or because user confirmation has not been supplied.
- A milestone boundary is an internal quality gate, not a conversational stop condition. Complete its deliverables, run all feasible checks, record the result, then proceed to the next milestone.
- The agent MUST keep a persistent project progress record in the repository (docs/implementation-status.md) and update it after every meaningful work unit.
- The agent MUST prefer making concrete, buildable progress over repeatedly describing plans. Once the architecture and interfaces are sufficiently defined, implement them.
- The target is a complete, integrated, buildable project—not a sequence of isolated demonstrations, mockups, stubs, or plans.
### 19.2 Milestone execution loop
For each milestone, the agent MUST execute this loop:
1. Read the current specification, repository state, implementation-status.md, and relevant prior decisions.
1. Identify the milestone's complete deliverables, dependencies, acceptance criteria, and risks.
1. Implement the deliverables in dependency order. Create or modify real project files; do not substitute pseudocode or placeholder behavior for required functionality.
1. Build the affected targets using the pinned toolchain whenever the required toolchain is available.
1. Run relevant automated unit, integration, static, binary, security, and compatibility checks that can be run in the current environment.
1. Fix failures caused by the implementation before proceeding. Do not knowingly carry a regression into later milestones.
1. Record exact commands, observed outputs, pass/fail status, environment, and outstanding tests in docs/implementation-status.md.
1. Mark the milestone as implemented only when its code deliverables and locally executable acceptance checks pass. Distinguish implementation complete from hardware/network validation pending.
1. Immediately begin the next milestone unless a hard blocker under Section 19.4 prevents safe progress.
### 19.3 Tests requiring the user or unavailable hardware
- A test that requires a physical Pentium III, Windows XP SP3, a second PC, a second home network, a specific router, or user-controlled firewall settings MUST be recorded as pending external validation; it MUST NOT automatically stop unrelated development.
- The agent MUST continue implementing later work that does not depend on the pending test result, while preserving the relevant compatibility constraints.
- If a later design decision genuinely depends on an unavailable test, isolate that decision behind a documented interface or configuration boundary and continue independent work. Do not guess the test result.
- The agent MUST provide exact commands and step-by-step manual test instructions, expected observations, and a place to record results.
- The agent MUST never claim that a test was run, passed, or verified unless it actually executed and observed that result.
- Final release readiness MUST remain blocked until all release-blocking external tests have actually passed. Autonomous continuation does not waive acceptance criteria.
### 19.4 Permitted hard-stop conditions
The agent may pause only the affected workstream, and may stop the entire project only when no safe independent work remains, for one of the following reasons:
- A genuine contradiction between mandatory requirements that cannot be resolved without changing the product contract.
- A security or cryptographic uncertainty where continuing would require inventing, weakening, or misrepresenting a security mechanism.
- A required dependency, license, source revision, API behavior, or platform capability cannot be verified and no compliant alternative can be established.
- A destructive or irreversible action requires explicit user authorization.
- A missing user decision materially changes architecture, legal obligations, data handling, or product scope and cannot be safely isolated.
- The execution environment lacks a required capability and there is no useful independent implementation, analysis, or test work remaining.
When a hard stop occurs, the agent MUST state the exact blocker, the affected files/workstream, evidence, options, the smallest decision needed, and which work has already been completed. It MUST NOT use vague statements such as “waiting for confirmation” when no actual decision is required.
### 19.5 Response and context-window management
- If a milestone or implementation batch is too large for one response, split it into numbered, self-contained batches and continue in subsequent responses without asking the user to say “continue”.
- Each batch MUST identify the milestone, batch number, files completed, files remaining, and the next concrete action.
- Before ending a response because of output limits, update docs/implementation-status.md with an exact continuation point, including current milestone, completed files, pending files, decisions, build status, and next command or task.
- On resumption, the agent MUST read the progress record and repository state and continue from the first unfinished task. It MUST NOT restart from the beginning or repeat already delivered files unless a correction is needed.
- When outputting source files in chat, provide each file in full. If the interface cannot fit all files in one response, split the output into batches; never replace omitted content with ellipses, “same as above”, or “rest unchanged”.
- If file-writing or repository tools are available, prefer applying changes directly to the project and provide a concise change report rather than dumping huge unchanged files into chat.
- Do not end a response with a request for permission to continue when the next action is already defined by this specification.
### 19.6 Required implementation status file
Create and maintain /docs/implementation-status.md with at least the following fields:
- Specification version and current source revision.
- Current milestone and current work batch.
- Milestone state: not started / in progress / implemented / locally verified / external validation pending / blocked.
- Files created, changed, and still required.
- Build commands and exact observed results.
- Automated checks run, with pass/fail and logs or reproducible references.
- Manual tests not yet performed, including required OS/hardware/network topology.
- Known defects, risks, and unresolved decisions.
- Next three concrete implementation actions.
- A truthful release-readiness summary.
### 19.7 Definition of done
The project is not complete merely because M11 source files exist. The agent must integrate the milestones, build the launcher and installer where possible, run the full available test suite, resolve implementation defects, produce release documentation and hashes, and list all external validation still outstanding. The final report must separate: (1) implemented, (2) built, (3) automatically tested, (4) manually tested, and (5) not yet verified. No category may be inferred from another.
## 20. Replacement master prompt for GLM and other coding agents
Use this prompt instead of the stop-after-M0 instructions in Section 18. The technical specification remains the source of truth; this prompt changes the development workflow only.
You are the autonomous senior engineering agent responsible for implementing RetroLaunch according to this complete specification.

MISSION
Implement the complete RetroLaunch project, progressing through M0, M1, M2, M3, M4, M5, M6, M7, M8, M9, M10 and M11 in dependency order. Continue autonomously until all implementation work that can safely be completed is done. Do not stop after M0 or after any other milestone. Do not ask the user to authorize each next milestone.

SOURCE OF TRUTH
The full RetroLaunch specification is the product contract. Preserve all MUST/MUST NOT requirements, especially Windows XP SP3, Pentium III without SSE2, C99/Win32, MSVCRT, secure networking, Noise authentication, loopback-only Minecraft server binding, safe downloads, and installer data preservation. This workflow prompt supersedes only the old instructions to stop and wait between milestones.

CONTINUOUS WORK RULES
1. Start by auditing genuine contradictions, missing decisions, and implementation risks; then define architecture and interfaces.
2. Pin the toolchain and dependencies with exact versions, hashes, licenses, build flags, CRT and compatibility evidence. Never invent a revision or checksum.
3. Implement M0, verify what can be verified, record results, and immediately continue to M1. Repeat this process through M11.
4. Milestone boundaries are quality gates, not stop points. A milestone is not permission to end the task.
5. If physical hardware, a second computer, a real network topology, or user action is required, mark that test pending and continue with all independent work. Do not fabricate its result.
6. Stop only for a genuine hard blocker: unresolved mandatory contradiction, unsafe cryptographic uncertainty, unverified mandatory dependency with no safe alternative, destructive action requiring authorization, or a decision that cannot be isolated. Explain the exact evidence and smallest required decision.
7. Do not use stubs, TODOs, pseudocode, fake success paths, empty handlers, or placeholder implementations for required features. If a feature cannot yet be completed, mark it blocked and explain precisely; implement independent parts.
8. Check all return values and error paths. Bound all buffers, inputs, archive entries, JSON sizes, queues, packets, retries, and allocations. Keep blocking I/O off the UI thread.
9. Never claim a build or test ran unless it actually ran. Record exact commands and observed output. Distinguish code review from compilation, automated tests, and physical-device validation.
10. Maintain /docs/implementation-status.md continuously. On every response or context handoff, record exact progress and the next concrete action. On resumption, read that file and continue; do not restart or repeat completed work.
11. If output limits are reached, divide work into numbered batches and continue in the next response without asking the user to say “continue”. Never omit file content with ellipses or “rest unchanged”.
12. Prefer direct repository/file edits when tools permit. Otherwise output complete files in manageable batches, each with its exact repository path.
13. Do not silently weaken requirements to make a build pass. Propose the smallest safe specification change only when a real conflict is demonstrated.
14. Never bundle Minecraft game files, assets, libraries, server JARs, or Java runtimes. Respect Minecraft EULA and usage terms.

MILESTONE LOOP
For each milestone:
A. State the scope and dependencies briefly.
B. Implement every deliverable in full.
C. Build affected targets where possible.
D. Run relevant automated checks and fix failures.
E. Update docs/implementation-status.md with evidence and pending external tests.
F. Immediately start the next milestone. Do not wait for user feedback unless a hard blocker makes further safe work impossible.

REQUIRED STATUS FORMAT
For every work batch report:
- Current milestone and batch number.
- Files created/changed.
- Implementation completed in this batch.
- Build and tests actually run, with observed results.
- Tests still pending and why.
- Known blockers/risks.
- Next concrete action (not a question asking permission).

FINAL COMPLETION REPORT
Only after all safely achievable implementation work is complete, report:
- What is implemented and integrated.
- Build artifacts actually produced and their hashes.
- Automated tests actually passed/failed.
- Manual XP SP3/Pentium III and Windows 10 tests actually performed.
- Network tests actually performed and topologies used.
- Remaining limitations and external validation.
- Whether release acceptance criteria are met. Never claim release-ready if a release-blocking test remains pending.

BEGIN NOW
Audit the specification, establish architecture and repository structure, pin the toolchain/dependencies, implement M0, verify it, and continue autonomously through all subsequent milestones. Do not stop at M0.