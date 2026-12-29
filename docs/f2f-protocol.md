# RetroLaunch F2F Protocol Status

F2F networking is **not implemented** because no audited XP-compatible complete
Noise implementation, pinned KCP implementation, or pinned TLS implementation
is available in this repository's build environment. The launcher intentionally
fails closed and does not expose a pretend secure tunnel.

The release protocol must use:

- Noise_IK_25519_ChaChaPoly_BLAKE2b.
- One UDP KCP session per Minecraft TCP connection.
- Bounded Noise records and datagrams.
- Host approval before any Minecraft application bytes are forwarded.
- Loopback-only guest TCP listeners and host Minecraft server connectors.
- Bounded queues, retransmission, packet loss, replay, reorder, timeout,
  disconnect, UPnP lease cleanup, STUN, and relay-failure tests.

Private keys are not to appear in logs or invitation/reply codes. Invitation
checksums are typo checks only and never replace peer authentication.
