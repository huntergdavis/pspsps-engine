# Real-Hardware Hardening — pspsps engine (PS1)

Adapted from the `jc_reborn` 0.9.13/0.9.14 real-hardware release marathon
(July 2026): twenty burned CD-Rs and a worn launch-era drive taught the rules
below. Every one was paid for with a coaster. This document ports those lessons
onto pspsps's PSn00bSDK subsystems so we do not re-learn them the hard way when
this engine ships to a real console.

**Scope note:** pspsps validates today through the host replay harness and
DuckStation. DuckStation proves *logic*, never *hardware* — treat every rule
here as pending until it is confirmed on real silicon. The one-line takeaway:
**an emulator-perfect change has told you nothing about the console.**

Our subsystem files this bears on: `src/ps1/p3_ps1_renderer.c`,
`src/ps1/p3_ps1_cd.c`, `src/ps1/p3_ps1_spi.c`, `src/ps1/p3_ps1_audio.c`,
`src/ps1/p3_ps1_storage.c`.

---

## Prime Directives

1. **Emulators validate logic, never hardware.** DuckStation completes transfers
   synchronously, reports status honestly, and delivers interrupts on schedule.
   Real silicon does none of these reliably. Anything that touches GPU transfers,
   SPU transfers, CD reads, or DMA must be planned for console verification.

2. **Status bits lie; DMA channel-busy (CHCR bit 24) is CPU-side truth.**
   `SPUSTAT` bit 10, `DrawSync(0)`, and `CdReadSync` all assert *early* on real
   hardware. The trustworthy completion signal is the DMA channel's CHCR busy bit,
   read from the CPU side:

   | Channel | Purpose | MADR | BCR | **CHCR** |
   |---------|---------|------|-----|----------|
   | DMA2 | GPU | 0x1F8010A0 | 0xA4 | **0x1F8010A8** |
   | DMA3 | CD-ROM | 0x1F8010B0 | 0xB4 | **0x1F8010B8** |
   | DMA4 | SPU | 0x1F8010C0 | 0xC4 | **0x1F8010C8** |

   **Verify the constant against this table the day you write it.** jc_reborn
   shipped `0xB0` (MADR) where `0xB8` (CHCR) was meant — bit 24 of a RAM address is
   always zero, so the drain returned instantly for thirteen builds. One byte, one
   week lost.

3. **A diagnostic counter stuck at zero is a smell, not a comfort.** If a counter
   never fires where you'd expect occasional hits, suspect the counter (wrong
   register) before trusting the subsystem.

4. **Every wait must be bounded, and bounds are sized in frames, not seconds.**
   An unbounded `DrawSync(0)`/`CdReadSync(0)` on wedged hardware is a freeze with
   the music still playing (SPU voices are autonomous — surviving audio means the
   CPU is spinning in the wait). A 6-second timeout that re-fires every frame is a
   slideshow the user reports as "frozen."

5. **One change per burn.** Console time is the scarcest resource in the loop.
   Single-purpose builds gave the fastest progress; sweeps gave the worst
   regressions. Applies equally to per-commit DuckStation smoke runs: change one
   hardware-facing thing at a time.

---

## GPU (`p3_ps1_renderer.c`)

- `DrawSync(0)` early-returns on real silicon — never rely on it alone before
  touching GP0.
- The SDK draw queue is invisible to hardware polls: a queued-not-started
  `LoadImage` reads idle on CHCR and satisfies `DrawSync`, then auto-starts from
  the DMA IRQ mid-way through your direct GP0 writes. Drain the queue itself with
  `DrawSync(1)` (queue-length query) before any direct-GP0 sequence.
- **Full quiesce ordering:** queue empty (`DrawSync(1)==0`) → DMA2 CHCR bit 24
  clear → GPUSTAT ready bits *sequentially* (bit 26 idle first, then bit 28
  DMA-ready). Testing `(1<<26)|(1<<28)` as an OR passes mid-transfer.
- Writing the last word is not completion — after a CPU-driven A0h upload the FIFO
  still holds the tail. Bounded-poll GPUSTAT bit 26 before returning, or the next
  `DrawOTag` wedges the GPU.
- Un-wedge with `ResetGraph(1)`, never raw GP1 01h — the raw reset leaves the SDK
  queue counter stuck non-zero forever and every later drain runs to timeout.
- GPU FILL granularity is 16-pixel-aligned columns; sub-16px fills silently no-op.
  Use exact pixel uploads for smaller erases. (Relevant to our fidelity-tier
  transitions, which erase and repaint regions.)
- Anything painted outside a per-frame full repaint (HUD, boot indicators, the
  fidelity-tier degradation overlay) must clean up with the same queue-drain
  discipline it paints with, or debris persists across frames/scenes.

## CD-ROM (`p3_ps1_cd.c`)

- Every `CdRead` ends with an async `CdlPause` whose completion IRQ resets the
  parameter FIFO. A `CdlSetloc` issued in that window is silently discarded — the
  next read comes from the wrong place with no error. Guard every Setloc with a
  bounded command-idle wait (`CdSync(1)` until `CdlComplete`/`CdlDiskError`). The
  race widens with drive fatigue: symptoms that worsen over a session are its
  signature.
- `CdlReadN` continuous reads: one data-ready event is **not** one sector. Events
  coalesce under IRQ latency and a worn drive silently re-delivers earlier sectors.
  The only defense is per-sector identity: read RAW (`CdlModeSize`, 2340-byte
  sectors), verify each sector's BCD MSF header (bytes 0-2, payload at offset 12)
  against the expected LBA before use. `CdlGetlocL` audits are unreliable (stale
  after a pause).
- Sequential streaming is drive-gentle; seeks and stop/start cycles kill worn
  sleds. Our design already preloads assets and prefers sequential reads (see
  DESIGN "CD and Storage") — keep it that way; if streaming lands later, inventory
  its seek/stop pattern.
- Adapt to *measured* first-load latency, not platform detection: fast → snappy UX,
  slow → long debounces so rapid UI navigation touches the drive zero times.
- Boot is the coldest, least reliable read window: a just-chainloaded drive misses
  completion IRQs. Boot-path reads need bounded sync + patient retries + a
  controller-only reset between attempts.
- **Policy: I/O failure never halts.** Degrade — retry bounded → skip/black-fill →
  scene change with memory wipe. Reserve fatal screens for genuine data-structure
  corruption. A blue screen over a retryable read throws away a recoverable run.

## SPU and interrupt-side memory safety (`p3_ps1_spi.c`, `p3_ps1_audio.c`)

- SPU transfers share the status-asserts-early race — use a two-phase bounded wait
  and verify uploads by readback where content matters; drop what never verifies
  rather than shipping corrupt samples.
- **IRQ-written result buffers must be `static`, never stack.**
  `CdControl(cmd, param, result)` writes `result` from the completion IRQ, which
  can land after your bounded wait gave up — into a dead stack frame. This presents
  as "impossible" distant corruption.
- **Never reprogram an active DMA channel.** Issuing the next read while DMA3 is
  still writing sends sectors to wild RAM. In jc_reborn this single bug produced
  dead audio, a loud buzz, wandering graphical bands, and red-screen boots at once.
  When symptoms look unrelated and impossible, hunt for a wild writer.

## On-console diagnosis (extends DESIGN "Debugging and Observability")

- The debug overlay must show **explicit zeros**, not just fire on nonzero.
  `P0 Q0 R0 W0 D0` is strong evidence; a blank line is weak. Mind sign characters —
  users drop minus signs when reading a CRT.
- Design counters to *partition* the failure space (GPU pace, queue/quiesce expiry,
  DMA-drain expiry, GPU un-wedges, CD failures, shell/menu lifecycle). Their value
  is the mechanisms each report *excludes*.
- A RAM-sourced test pattern through the same output path splits data-path vs
  output-path corruption in one button press.
- Watchdogs/self-heals mask root causes — count every recovery; a self-heal that
  fires often is a bug report, not a success.
- Treat user photos and observations (band position, "audio still playing," "second
  visit breaks") as precision instruments.

## Symptom → first suspect cheat sheet

| Console symptom | First suspect |
|---|---|
| Frozen picture, audio still playing | Unbounded wait on wedged GPU (DrawSync class) |
| Band, content shifted/rotated | Words injected into an active GP0 upload (queue/FIFO race) |
| Band repeating content from N rows up | Data stream slipped vs sector count (CD re-delivery) |
| Band at consistent position, worsens over session | Setloc discarded by pause-IRQ FIFO reset |
| Debris following each scene's action area | Corrupted save/restore buffers → wild writer |
| Audio dies, returns as buzzing | Corrupted SPU tables → wild DMA writer |
| Works second boot, not first | Cold-drive missed IRQ + unbounded boot wait |
| "Impossible" combo, all counters clean | Counter watches wrong register, or memory corruption |

---

*Source: `../jc_reborn/docs/ps1/real-hardware-testing-lessons.md` (companion:
`jc_reborn` `docs/ps1/TESTING.md`). This engine's application of these rules is
gated in DESIGN "Emulator and Hardware Verification" and "Build Acceptance Gates."*
