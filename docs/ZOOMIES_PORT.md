# Zoomies Port Plan

The engine's target game is a PS1 port of **zoomies** (from
`../scamper-engine/games/zoomies/`), a rooftop infinite-runner. This supersedes
the Mario-like "super munchie" platformer the build had drifted into; that state
is preserved at git tag `super-munchie-platformer`, and the port proceeds on the
`zoomies-port` branch.

## The game

Auto-run right across a procedurally generated rooftop skyline at ever-rising
speed. **Jump is the only input.** The camera follows forward and never
backtracks over a fixed horizon. **Graphics fidelity is the health bar**: you
start at the sharpest tier and each hit tears the renderer down one tier; a hit
at the lowest tier is fatal, as is falling into a gap. Steaks restore a tier.
Score is distance covered, boosted by a "pristine" multiplier that grows while
held at full fidelity. Difficulties: Cruise / Standard / Frantic.

The fidelity-as-health mechanic is the whole point of the scamper "backend
degradation" lineage this engine carries forward.

## Approach (decided 2026-07-05)

Reuse the engine substrate (render, p2d, input, audio, save/scores, storage, PS1
runtime bindings, build/CD scripts, replay harness); rewrite the gameplay layer;
retire the platformer milestones. Build to **full parity before the first
DuckStation check**.

## Controls — must match zoomies' feel

The platformer's crude integer gravity is replaced by a fixed-point port of
scamper's Player model, which is what makes the jump "bouncy and fun":

- **Dual gravity** — floaty rise (760 px/s^2 while the jump is held and still
  ascending), snappy fall (1850 px/s^2 otherwise). Variable jump height comes
  entirely from this gate; releasing jump does not cut velocity.
- **Coyote time** (~5 ticks) and **jump buffering** (~6 ticks).
- **One air (double) jump.**
- Jump speed 410 px/s, max fall 760 px/s, down-held fast-fall.

Verified in the host probe: tap rises ~46px vs hold ~108px; double jump extends
peak; auto-run falls fairly at gaps; state hashes are deterministic.

## Stages

- [x] **S0 — Safety net.** Tag `super-munchie-platformer`, branch `zoomies-port`.
- [x] **S1 — Runner core (host).** `src/core/p3_fixed.h`, `p3_sin256.h`,
      `p3_runner.{h,c}`: fixed-point physics feel, xorshift64 course generator
      with jump-envelope fairness bounds, fidelity-as-health, i-frames, treats,
      birds (sine-LUT oscillation), pristine-multiplier scoring, run outcomes,
      forward-only camera, deterministic state hash. Compiles `-Werror`, in
      `pspsps_core` (cross-builds for PS1), covered by `tests/runner`.
- [x] **S1a — Red-team hardening.** Two adversarial review rounds across four
      lenses (fixed-point correctness, host/PS1 determinism, faithfulness to
      zoomies, robustness/edge-cases). Fixed: signed-shift/overflow UB, coyote
      off-by-one, run-ending-tick mutation, heal/hit exclusivity, sub-pixel
      scoring, RNG-desync-on-cap, expanded state hash, a finish-platform
      soft-lock, and a post-end no-op hash violation. All four reviewers CLEAR;
      225k-run ASan+UBSan fuzz clean, 0 soft-locks, MAXED reachable.
- [x] **S2 — Boot into the runner + retire the platformer boot path.** `main.c`
      now runs the runner directly (auto-run, Cross = jump, restart on Cross);
      the platformer shell/game is no longer on the boot path and `--gc-sections`
      drops it from the EXE (72K → 50K). Full shell integration (menu → run →
      score card, difficulty select, attract) is deferred as S2b.
- [x] **S3 — Rendering (first pass).** `p3_runner_render.c` emits the scene:
      camera-follow rooftops (surface tile + body rect per column), player,
      hazards, treats, birds, HUD score + fidelity pips, end-of-run banner.
      Fidelity-as-health drives per-command tier flags (full → mono → dark).
      Deferred (S3b): multiplier/speed HUD, hit/heal/land fx, time-of-day sky.
- [x] **S4 — Assets (reuse).** Reuses the existing `munchii`/`prickle`/`steak`/
      `swooper` sprites and `brick` tile already in the P2D bank + procedural
      renderer. Dedicated rooftop/runner art is a later polish (S4b).
- [~] **S5 — Host tests.** Runner + render-list tests in `tests/runner` (no
      overflow across a full run). Committed replay goldens for the runner: S5b.
- [x] **S6 — PS1 wiring.** Runner bound to `src/ps1` input (Cross/Down) and the
      renderer; fidelity tiers map onto the GPU tier path. Cross-compiles for
      mipsel and links.
- [x] **S7 — Build + DuckStation.** `build-ps1` + `make-cd-image` succeed; the
      cue boots and runs in DuckStation. Host-rasterized scene preview confirms
      the layout and the fidelity-as-health degradation across tiers.

## Follow-ups / risks

- Decoration array caps (640/640/256) cover a full course across sampled seeds
  with margin; if a future tuning change raises density, revisit rather than let
  placement silently truncate.
- `P3Runner` is ~27.5 KB; fine for RAM but confirm it against the EXE/BSS budget
  once linked into the PS1 target.
- Course fairness bounds use a closed-form of scamper's jump-envelope sim; the
  generated course won't bit-match the Rust seed, but plays equivalently. The C
  sim defines its own goldens.
