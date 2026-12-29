# RetroLaunch security model

RetroLaunch fails closed for malformed input, network responses, metadata, archive entries, cryptographic state, and filesystem escape attempts.

- Private keys remain outside logs and exported configuration.
- TLS certificate and hostname verification is mandatory.
- Redirect targets are HTTPS and must match an approved host policy.
- The offline Minecraft server and guest proxy bind to loopback only.
- F2F Minecraft payload is not forwarded before handshake completion and explicit approval.
- Invitation checksums detect typos but do not authenticate peers.
- No Microsoft account secret or real access token is stored.

## External blocking dependencies

A complete XP-compatible audited TLS, Noise, and KCP implementation must be pinned before those features are release-accepted. This implementation will not claim security from self-written cryptographic primitives.
