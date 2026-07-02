# PS1 Memory and Debugging Workflow

Use this workflow when adding runtime systems, asset loading, rendering, or
diagnostics for `pspsps-engine`.

## Memory Budget Rules

PS1 limits:

- Main RAM: 2 MB.
- VRAM: 1 MB.
- SPU RAM: 512 KB.
- CPU has no FPU.

Project policy:

- Use region allocators for persistent, level, asset-cache, CD-staging, and
  frame-scratch memory.
- No general-purpose heap allocation during active gameplay.
- Track high-water marks for every region.
- Parse map files in validation scripts.
- Fail builds or tests when declared budgets are exceeded.

Initial main RAM gates are in `docs/DESIGN.md`. Do not raise a budget without a
design-doc update and a commit explaining why.

## Map-File Checks

When a PS1 map exists, validation should report:

- Text/rodata/data/bss totals.
- Largest symbols by size.
- Stack/heap assumptions.
- Free guard estimate.

Useful commands inside the PS1 Docker image:

```sh
mipsel-none-elf-size build-ps1/pspsps.elf
mipsel-none-elf-nm -S --size-sort build-ps1/pspsps.elf | tail -40
```

Wrap these in scripts rather than relying on manual use.

## Debug Output Policy

Preferred debugging surfaces:

- On-screen overlay.
- Colored fatal screen with compact error code.
- State hashes and render-list hashes in host tests.
- Bounded boot/load/replay milestone logs.

Avoid:

- Per-frame `printf`.
- Logs inside render, input polling, audio mixing, or hot asset loops.
- Debug-only allocation behavior that hides release bugs.

## Fatal Handling

Debug builds should halt with:

- Fatal code.
- Last subsystem.
- Optional short status string.
- Memory high-water summary if safe.

Release builds should:

- Drop asset fidelity tier for asset-budget failures when possible.
- Fatal screen for corruption, bounds, or impossible state.

## Fixed-Point Discipline

- Core gameplay uses fixed-point math.
- Do not introduce float/double into shared core files.
- Use deterministic PRNG state.
- Do not hash raw structs with padding.
- Serialize explicit fields for tests and saves.

## Review Checklist

- Core code has no PSn00bSDK includes.
- New allocations have a named region.
- New buffers are covered by a budget.
- New debug logs are gated and not per-frame.
- Host tests cover deterministic behavior before PS1-specific work.
- Generated assets have size and palette checks.

