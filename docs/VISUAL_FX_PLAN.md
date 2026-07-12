# Zoomies visual effects layer plan

Status: **implementation plan**. The period-specific Munchii art and television
bezels are already in the game. This plan covers the next presentation layer:
gameplay-event effects and display-era artifacts that remain deterministic,
cheap enough for 60 Hz on a PS1, and safe during rapid fidelity changes.

The first implementation must not change collision, scoring, course generation,
fidelity rules, or audio timing. Visual effects observe the runner; they never
drive it.

## Decisions

1. **Screen effects and object transforms are separate systems.** Screen
   effects operate in display space. Object transforms operate on one drawable
   around an explicit anchor.
2. **Both systems are cosmetic deterministic state.** They live in the shared
   core so host tests can reproduce them, but outside `P3Runner` so they cannot
   enter gameplay state or its hash.
3. **The destination fidelity appears immediately.** A tier-change effect
   accents the switch for a few frames; it never delays the new art or walks
   through intermediate tiers.
4. **All gameplay-time effects are procedural GPU primitives.** They allocate no
   VRAM and issue no standalone texture, CLUT, or framebuffer-copy transfer.
   Their packets ride the renderer's normal bounded ordering-table DMA.
5. **The bezel upload path must be fixed first.** Effects are not ready to ship
   while rapid tier changes can trigger a full bezel upload during play.

## Current renderer ground truth

The plan must be based on the renderer that exists, not the earlier prototype:

- Output is `320x240` NTSC with two 16-bit framebuffers.
- `P3RenderList` holds at most 512 high-level commands.
- The PS1 renderer has a 16-entry ordering table and a 64 KiB primitive arena
  per draw buffer.
- Munchii is expanded from generated run-length art into solid `TILE`
  primitives. The largest current frame, including its optional outline, is 509
  rectangles, or 8,144 bytes at 16 bytes per `TILE`.
- A bezel is one render-list command and two textured `POLY_FT4` primitives. It
  is not a procedural 20-command cabinet.
- Each bezel texture is `320x240` 4bpp, or 38,400 bytes of texel data. All three
  textures already exist in the executable.
- The current renderer keeps only one bezel in VRAM. Switching among fidelity
  levels 1, 2, and 3 can overwrite that slot with `LoadImage` during gameplay.
- The current bezel slot at `(640,0)` overlaps the dormant generated sprite-atlas
  slot at `(640,0)`. They do not collide today only because Zoomies does not
  upload that atlas on its boot path.
- Munchii's displayed animation frame is currently selected from the PS1
  renderer frame counter. That selection is absent from the shared render
  command and can advance while the runner is paused.
- The same backend frame value also controls Munchii's post-hit blink in
  `p3_runner_render.c`, so moving only sprite-frame selection would still leave
  paused output and render hashes changing.

The last two points are architectural debt, not details for the effects code to
copy.

## Phase 0 prerequisite: remove tier-switch uploads

Rapid fidelity changes are part of the intended mechanic. A switch must become
texture selection, not disc I/O or a GPU upload.

### Required change

1. Define one authoritative PS1 VRAM layout, preferably in
   `src/ps1/p3_ps1_vram_layout.h`.
2. Reserve distinct, texture-page-aligned slots for all three bezel textures and
   one shared CLUT. Account for both 4bpp texture pages used by each 320-pixel
   image.
3. Keep the existing sprite atlas and sprite CLUT regions non-overlapping even
   though Zoomies does not currently upload them.
4. Upload all three bezel textures once during renderer initialization, before
   normal frame submission begins.
5. Make `draw_bezel_tier` select the tier's two tpages. No `LoadImage` may occur
   because fidelity changed.
6. Validate the VRAM rectangles for overlap and bounds in the artifact validator
   or a small host-side layout test.

The three textures contain 115,200 bytes of actual texel data plus one 32-byte
CLUT. Page ownership is larger because every texture spans two aligned 4bpp
tpages; the VRAM map must report the reserved pages rather than only the loaded
byte count.

Boot uploads still follow `docs/HARDWARE_HARDENING.md`: queue drain, DMA2 drain,
and GPU readiness waits are bounded and diagnostic counters are visible. Moving
an unsafe unbounded wait from gameplay to boot is not sufficient hardware
hardening.

### Phase 0 acceptance

- Repeated `3 -> 1 -> 3 -> 2 -> 4 -> 1` changes issue zero gameplay-time
  `LoadImage` calls.
- Every bezel still uses the approved viewport geometry and mask.
- Bezel, framebuffer, sprite-atlas, and CLUT regions have no overlap.
- A failed boot upload degrades visibly and does not continue with unknown VRAM
  contents.

## State ownership and deterministic event contract

### Ownership

Add a cosmetic `P3VisualFxState` to `P3RunnerShell`, not to `P3Runner`:

```c
typedef enum P3VisualFxMode {
    P3_VISUAL_FX_FULL = 0,
    P3_VISUAL_FX_REDUCED,
    P3_VISUAL_FX_OFF
} P3VisualFxMode;

typedef struct P3VisualFxState {
    uint32_t clock;
    uint32_t pattern_seed;
    uint8_t displayed_fidelity;
    uint8_t transition_from;
    uint8_t transition_to;
    uint8_t transition_age;
    uint8_t transition_duration;
    uint8_t hit_age;
    uint8_t heal_age;
    uint8_t jump_age;
    uint8_t double_age;
    uint8_t land_age;
    uint8_t mode;
} P3VisualFxState;
```

The exact packing may change, but the ownership and clocks may not:

- `p3_runner_state_hash()` remains unaffected.
- Effects use integer clocks and counter-based integer hashes. They do not use
  libc randomness, floating point, wall time, or the backend frame counter.
- `start_run()` resets the state and sets `displayed_fidelity` to the runner's
  initial fidelity. Starting a run must not produce a fake tier transition.
- The state advances only when the shell's shared presentation batch says a
  runner step occurred. The pre-step shell state, not the post-step state, owns
  this decision so terminal effects survive `PLAYING -> RESULT`.
- Pause freezes effect timers and particle positions. Rendering a paused frame
  repeatedly produces the same effect commands.
- Result screens may finish the already-authored last frame or freeze it, but
  they must not continue generating new gameplay effects.

### Source events

VFX and SFX must share one fixed-capacity `P3PresentationEventBatch` produced by
the shell. Building this batch is a prerequisite for either consumer. The
producer translates a runner-owned step-result payload containing jump, landing,
pickup, applied-hit, contact anchor, fidelity before/after, and outcome
before/after. This is necessary because a full-health pickup is consumed without
setting `event_heal`, and its position cannot be reconstructed safely afterward.
The canonical field and lifecycle contract is shared with
`docs/SOUND_EFFECTS_LAYER_PLAN.md`; neither plan authorizes a second producer.

The batch is cleared at the beginning of every shell step and includes an
explicit `runner_stepped` bit. If the pre-step state was `P3RS_PLAYING` and the
runner reaches an outcome, the terminal batch remains valid even though the
post-step shell state is `P3RS_RESULT`. Pause, result, and menu frames have
`runner_stepped == 0`, preventing stale runner flags from replaying.

`P3VisualFxState` consumes this batch; it never compares runner fidelity to infer
a second transition. `displayed_fidelity` exists only to retarget an already
active visual accent. Future mechanics, scripts, and developer controls that
change fidelity must call the same shell/core mutation helper that authors one
explicit `P3_PRESENT_FIDELITY_CHANGE { from, to }` event.

### Arbitrary and rapid tier changes

For any `from != to`:

1. Select the `to` art, palette, bezel, and audio channel on that frame.
2. Start one transition whose direction is `sign(to - from)` and whose strength
   is based on `abs(to - from)`.
3. Do not render `from + 1` or `from - 1` unless that is the actual destination.
4. If another change arrives before completion, retarget from the currently
   displayed tier, restart the short accent, and keep the effect bounded.

No transition may lengthen input latency or hold the game in an intermediate
fidelity state. The visual accent should normally last 6 to 8 ticks (100 to 133
ms at 60 Hz).

## Render-command contract

Add a semantic `P3_RENDER_FX` command rather than expanding every scanline and
noise fleck into `P3RenderList` entries. A command needs explicit deterministic
data for at least:

- effect kind
- destination fidelity/profile
- age and duration
- direction and strength
- screen or world anchor
- deterministic pattern key

Do not encode this data in a magic string. Extend `P3RenderCommand` with a small
integer parameter or define an explicit effect payload, and include every field
in `p3_render_list_hash()`.

The core owns effect selection and timing. The PS1 renderer owns expansion into
bounded primitive patterns. The backend must not invent timing from
`renderer->frame_counter`.

Munchii animation and post-hit visibility should move to the same explicit-clock
contract before object transforms are added. The selected animation phase and
i-frame blink phase must be derived from a simulation clock that freezes when no
runner step occurs, and the visible/hidden result must be represented in the
render command or its hash. Pause and render hashes must describe the exact frame
actually shown.

## Ordering-table contract

Replace effect-related magic z values with named bands. The current 16-entry OT
has enough room for this order:

| OT z | Content | Notes |
| ---: | --- | --- |
| 9 | Backdrop | Parallax skyline and windows |
| 8 | Roof surface | Walkable tile tops |
| 7 | World body / actor outline | Rooftop bodies and outline behind fill |
| 6..4 | Actors | Munchii, hazards, treats, detail |
| 3 | World effects | Dust, sparks, short trails |
| 2 | Display effects | Scanlines, noise, tier-change artifacts |
| 1 | Bezel and UI panels | Cabinet hides display effects outside its hole |
| 0 | HUD and text | Score and prompts remain readable |

Display effects must sit under the bezel and HUD. The bezel's opaque surround
then clips full-width scanline patterns to the approved television opening
without a new scissor or mask upload.

World particles are clipped by the normal display bounds and occluded by the
bezel at fidelity levels 1 through 3. They do not move the camera or HUD.

## Effect set

### Tier-change accent

This is the first effect because it supports the central switching mechanic.

- Duration: 6 to 8 ticks.
- Shape: a few horizontal tracking/tear bands and a directional wipe line.
- Direction: degradation and restoration use opposite travel directions.
- Strength: larger direct tier deltas add density, not a longer lockout.
- Budget: at most 24 `TILE` primitives.
- Reduced mode: retain the direction cue but remove flash-like full-width fills.

This is an overlay only. True framebuffer slice displacement is out of scope.

### Gameplay-event effects

| Event | Initial treatment | Duration | Maximum primitives |
| --- | --- | ---: | ---: |
| Hit | Sparse bright/dark tear close to Munchii, then existing i-frame blink | 4-6 ticks | 16 |
| Heal/steak | Feet-centered segmented ring and sparks | 10-12 ticks | 24 |
| Ground jump | Small roof dust kick | 4-6 ticks | 8 |
| Double jump | Brighter air burst and short trail | 8-10 ticks | 16 |
| Land | Two-sided dust kick; squash is deferred | 4-6 ticks | 8 |
| Pristine speed | Sparse background streaks at high speed only | continuous | 8 |

Particle positions come from fixed integer tables or a counter hash of the run
seed, effect serial, and particle index. They are never generated by consuming
the course RNG.

Hit/heal can coincide with a tier transition. The transition is retained and
lower-priority movement particles are reduced or suppressed to preserve the
transient budget.

### Display-era profiles

The persistent profile follows the currently displayed destination tier:

| Fidelity | Era | Initial profile | Maximum primitives |
| ---: | --- | --- | ---: |
| 4 | Modern / real world | Clean image; no constant overlay | 0 |
| 3 | Early-2000s LCD | Restrained digital row pattern and infrequent refresh sweep | 48 |
| 2 | 1980s CRT | One-pixel scanlines every four rows plus sparse tracking noise | 80 |
| 1 | 1950s broadcast | Denser monochrome scanlines, sparse grain/scratches, occasional roll band | 128 |

The effects should strengthen the authored art, not cover it. In particular:

- Level 4 remains the clean reference image.
- Level 3 must read as an early flat-panel display, not another CRT.
- Level 2 gets stable scanlines with restrained noise; constant snow would make
  normal play tiring.
- Level 1 can carry the strongest broadcast damage, but Munchii, hazards, and
  the roof edge must remain readable.

The current tier art already supplies palette loss and effective-resolution
changes. The effects layer must not redraw the full scene at a lower resolution.

## Deliberate PS1 limits

The first implementation does not include:

- framebuffer feedback or framebuffer-to-texture copies
- true barrel distortion or geometric curvature of the live scene
- blur or soft focus
- displaced horizontal framebuffer slices
- full-scene chroma-channel separation
- runtime palette quantization
- per-pixel static
- unbounded particle emitters
- gameplay-time texture or CLUT uploads

Sparse opaque or dithered patterns are the baseline. PS1 semi-transparency can
be evaluated later as its own measured change because it introduces draw-mode
state and background-dependent blending. The plan must not quietly assume
desktop alpha compositing.

## Runtime controls and accessibility

Expose one setting with three modes:

- `FULL`: authored era and event effects.
- `REDUCED`: no flash-like fills or roll bands, half-density noise, event cues
  retained.
- `OFF`: no `P3_RENDER_FX` commands; fidelity art and bezels remain because they
  are core visual identity, not optional post effects.

Keep R1 assigned to the existing Munchii outline toggle. Do not overload it with
effects. During development, an L1-only debug toggle is acceptable, but the
shipping control belongs in Options and should be stored with the other options
when option persistence is implemented.

## Budgets and observability

### Hard budgets

- Render-list capacity: 512 commands.
- Effects render-list allowance: at most 8 semantic `P3_RENDER_FX` commands.
- Primitive arena: 65,536 bytes per draw buffer.
- Total-frame acceptance ceiling: 49,152 bytes (75 percent of the arena).
- Persistent display effects: at most 128 expanded primitives.
- Combined transient effects: at most 64 expanded primitives.
- Total effects expansion: at most 192 `TILE`s, or 3,072 bytes.
- Gameplay-time effects VRAM: 0 bytes.
- Standalone gameplay-time effect texture/CLUT/framebuffer DMA transfers: 0.
- Effect primitive packets are included in the normal OT submission and bounded
  by the 192-primitive/3,072-byte allowance above.

The transient scheduler uses fixed priority when simultaneous requests exceed
64 primitives:

1. tier transition
2. hit or heal
3. double jump
4. landing or ground jump
5. pristine speed streaks

Dropping a low-priority cosmetic particle is acceptable. Exhausting the shared
primitive arena is not.

### Required renderer counters

Add and expose without per-frame logging:

- primitive bytes used this frame
- primitive high-water bytes
- primitives expanded for effects
- effect-budget drops
- primitive-arena overflow count

The existing next-frame red corner marker remains useful, but it is not enough
to establish headroom. Debug output must show explicit zeros as required by
`docs/HARDWARE_HARDENING.md`.

## Phased implementation

### Phase 0: switching foundation

- Define VRAM ownership.
- Preload all bezel tiers at boot.
- Remove tier-change uploads.
- Add primitive byte/high-water diagnostics.

### Phase 1: deterministic effects contract

- Add the shared, step-scoped presentation-event producer used by both VFX and
  SFX, including runner contact anchors and `runner_stepped` lifecycle gating.
- Add `P3VisualFxState` and reset/step functions.
- Add the semantic render command and hashed payload.
- Add named OT bands and bounded PS1 expansion.
- Move sprite animation and post-hit blink phase off the backend frame counter.
- Add `FULL`, `REDUCED`, and `OFF` state even if the Options row lands later in
  the same phase.

### Phase 2: switching, hit, and heal

- Implement arbitrary-delta tier accents.
- Implement hit and steak/heal effects.
- Verify in-flight retargeting and simultaneous event priority.

This is the first player-facing checkpoint. It directly supports rapid down-two
and up-two mechanics.

### Phase 3: movement effects

- Ground-jump dust.
- Double-jump burst/trail.
- Landing dust.
- Sparse pristine speed streaks.

### Phase 4: era profiles

- Level 3 digital refresh treatment.
- Level 2 scanlines/tracking treatment.
- Level 1 monochrome broadcast treatment.
- Tune in practice mode one tier at a time and sign off each tier separately.

### Phase 5: object transform layer

Object transforms remain a separate cosmetic component. Their first use should
be a small steak/heal pop or landing squash, not an obsolete gold-star event.

- Use fixed-point scale and pixel offsets around a feet-center anchor.
- Keep collision and player coordinates unchanged.
- Carry transform data in the sprite render command.
- Clamp scaled run dimensions so shrinking cannot create zero-width runs.
- Test negative offsets, screen edges, every Munchii frame, and primitive cost.
- Do not add giant screen-filling scale gags until normal transform behavior is
  stable on hardware.

The fixed-screen hand-and-steak lure remains a possible future foreground
object, but it is set dressing rather than a prerequisite for the effects
layer.

## Validation plan

### Host tests

Add focused tests for:

- initialization produces no transition
- each one-shot event starts exactly one effect
- exact duration and expiry for every timer
- direct `4 -> 2`, `2 -> 4`, `4 -> 1`, and `1 -> 4` changes
- a second tier change retargets an active transition
- destination art is selected immediately
- pause freezes commands and hashes
- a terminal runner step emits once even though the shell enters result, while
  subsequent result frames cannot replay it
- restart clears all active effects
- full, reduced, and off modes produce the expected command sets
- the same state produces the same render-list hash
- VFX changes never alter `p3_runner_state_hash()`
- synthetic simultaneous effects honor priority and expansion caps
- a long runner/practice simulation never overflows the 512-command list
- selected sprite animation and i-frame blink phases are represented in render
  hashes and remain frozen while paused

The PS1 expansion code should have a host-visible cost table or shared constants
so tests can prove the worst-case effect request cannot exceed 192 primitives.

### Build and artifact checks

- Host test suite passes with warnings as errors.
- Clean PS1 build succeeds.
- VRAM layout validation proves bounds and non-overlap.
- Map/artifact validation keeps RAM and executable growth visible.
- Release validation rejects a build that restores gameplay-time bezel uploads
  or exceeds the declared effect budgets.

### Manual DuckStation review

Use the normal live practice launcher rather than treating headless screenshots
as visual sign-off.

1. Hold each fidelity long enough to judge its persistent profile.
2. Exercise normal one-level hit/heal changes.
3. Use a deterministic development script or control to trigger direct jumps
   and rapid retargets.
4. Confirm display effects do not leak over cabinet art or HUD text.
5. Confirm hazards, roof edges, and Munchii remain readable at level 1.
6. Confirm pause freezes animation and effects.
7. Confirm no red overflow marker or high-water budget breach appears.

### Real-hardware gate

Before calling the layer complete on PS1:

- verify the one-time boot preload and its bounded waits
- repeat rapid tier switching long enough to expose GPU queue/DMA races
- confirm no frame pacing change at the level 1 maximum effect load
- verify full, reduced, and off modes
- inspect explicit GPU/overflow counters, including the zero case
- verify several cold boots and a worn-drive boot path

Emulator success is not evidence that GPU DMA and queue ordering are safe on a
console.

## Technical research references

Reviewed 2026-07-11:

- [PSn00bSDK drawing queue](https://github.com/Lameguy64/PSn00bSDK/blob/master/doc/drawing_queue.md)
  for queued GPU commands, synchronization, and DMA submission behavior.
- [PSn00bSDK graphics example](https://github.com/Lameguy64/PSn00bSDK/blob/master/examples/graphics/balls/main.c)
  for ordering-table, primitive-buffer, boot texture upload, and frame-submit
  patterns.
- [PSn00bSDK project capabilities](https://github.com/Lameguy64/PSn00bSDK)
  for the SDK's GPU primitive and DMA model.
- [psx-spx GPU reference](https://psx-spx.consoledev.net/graphicsprocessingunitgpu/)
  for hardware VRAM and GPU-command constraints.

## Expected files

Likely implementation surface:

- `src/core/p3_visual_fx.h`
- `src/core/p3_visual_fx.c`
- `src/core/p3_render.h`
- `src/core/p3_render.c`
- `src/core/p3_runner_shell.h`
- `src/core/p3_runner_shell.c`
- `src/core/p3_runner_render.c`
- `src/ps1/p3_ps1_vram_layout.h`
- `src/ps1/p3_ps1_renderer.h`
- `src/ps1/p3_ps1_renderer.c`
- `tests/runner/test_runner_main.c` or a dedicated VFX test target
- `CMakeLists.txt`
- `scripts/validate-artifacts.sh`
- `docs/HARDWARE_HARDENING.md`
- `docs/DESIGN.md`

## Definition of done

The visual-effects layer is complete only when:

- graphics switch to any requested fidelity on the same simulation tick
- no fidelity switch causes gameplay-time GPU upload or disc access
- rapid direct and reversing tier changes remain bounded and coherent
- event and era effects are deterministic, pause-safe, and host-tested
- effects do not alter gameplay state or collision
- the worst combined frame stays below the 48 KiB acceptance ceiling
- all three accessibility modes work
- each era has been reviewed live in practice mode
- the switching foundation and maximum-load frame pass a real-console gate
