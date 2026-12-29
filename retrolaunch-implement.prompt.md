# RetroLaunch autonomous implementation prompt

Implement RetroLaunch according to `docs/RETROLAUNCH_SPECIFICATION.md` and the repository instructions.

Start by auditing real contradictions and risks, then establish module interfaces and pin the toolchain/dependencies. Implement M0, verify it, and continue through M11 without waiting for milestone-by-milestone approval. Maintain `docs/implementation-status.md` as the continuation ledger.

For every milestone:
1. Implement all deliverables in full; no stubs, pseudocode, TODO placeholders, or fake success paths.
2. Build affected targets where possible using the pinned toolchain.
3. Run relevant automated checks and fix implementation-caused failures.
4. Record exact commands and observed outputs.
5. Mark hardware/network tests that cannot be performed as pending, and continue independent work.
6. Move to the next milestone unless a genuine hard blocker prevents safe progress.

Never claim tests ran unless they actually ran. Never weaken XP/Pentium III compatibility, cryptographic correctness, memory safety, or Minecraft service/legal constraints. Do not call the product release-ready until every release-blocking acceptance criterion has been verified.
