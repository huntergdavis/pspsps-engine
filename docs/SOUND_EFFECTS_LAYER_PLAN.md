# Zoomies Sound Effects Layer Plan

Status: implementation-ready design. This document does not change runtime
behavior.

## Goal

Build a deterministic, low-latency sound-effects layer that makes every player
action readable, reinforces the four graphical eras, and remains correct when
fidelity changes by more than one level in a single tick.

The layer must:

- start a resident SPU sound in the same game tick as its source event;
- keep music, sound effects, and visual effects on the same fidelity transition;
- support direct changes such as graphics level 4 -> 2 or 1 -> 3 without
  visiting or audibly queuing the intermediate level;
- protect critical hit, transition, and outcome cues from voice stealing;
- keep final source files, rights evidence, processing notes, and artist credits
  in the repository and release artifacts;
- stay within explicit PS1 SPU RAM, voice, main RAM, and build budgets; and
- remain cosmetic: playback success or failure must never feed back into the
  deterministic simulation.

## Current Audit

### The active route is disconnected

The PS1 entry point initializes the resident bank but does not submit any sound
events. `src/ps1/main.c` calls `p3_ps1_audio_init()` and
`p3_ps1_audio_upload()`, but the active `P3RunnerShell` owns no `P3AudioList`
and the main loop never calls `p3_ps1_audio_play_list()`.

This is a Zoomies-port regression. The older generic `P3Shell` path built an
audio list after each simulation step and submitted it before rendering. In the
current PS1 map, `p3_ps1_audio_play_list` is dead-stripped, confirming that the
runtime cannot play a resident effect even though the bank is uploaded.

Artifact validation currently requires audio initialization, upload, and bank
symbols, but it does not require the list playback symbol. That omission allowed
the disconnected route to pass the release gate.

### The resident bank contains placeholders

`assets/raw/audio/resident_sfx.json` contains eight phase-1 synthetic samples:

- `ui_move`
- `ui_confirm`
- `ui_back`
- `jump`
- `pickup`
- `stomp`
- `respawn`
- `goal`

Each sample is exactly three repeated ADPCM content blocks plus one end block,
for 64 bytes total. Depending on its declared sample rate, that is only a few
milliseconds of useful audio. Several IDs contain identical bytes. These assets
prove upload and key-on plumbing; they are not authored game sounds.

### The generator cannot ingest final audio

The current `assetc resident-sfx-bank` path:

- requires the exact eight placeholder IDs;
- requires exactly three hand-described blocks per sound;
- emits one common 64-byte sample size;
- supports no WAV input, encoded-file input, source provenance, cue metadata, or
  variable length; and
- generates a backend contract that rejects a sample whose byte count differs
  from the common size.

The final pipeline must use a real SPU-ADPCM encoder and variable-length samples.
The repository already pins `psxavenc`, which supports raw mono SPU-ADPCM with
`-t spu`; a second unreviewed encoder is not needed.

### Existing simulation signals are useful but incomplete

The runner exposes one-tick signals for hit, heal, ground jump, double jump, and
landing, plus outcomes for fall, downed, and course clear. In the current
working implementation, hit and heal assert only when fidelity actually changes.
That is the correct meaning for transition effects, but it is not a complete
presentation contract:

- taking a treat at full fidelity can still deserve a pickup cue even though
  there is no heal event;
- contact and fidelity transition are different presentation concepts;
- shell navigation, pause, resume, restart, and result transitions have no
  active Zoomies audio route; and
- neither visual effects nor audio receives explicit `from_fidelity` and
  `to_fidelity` values.

Deriving the old tier independently in the renderer and audio backend would
reintroduce the same class of off-by-one defect that affected music switching.

### The backend has no mixing policy

The backend uses eight voices in strict round-robin order. It does not track a
voice's priority, group, expected end frame, or current cue. A landing or menu
tick can therefore cut off a fidelity transition or failure cue. Every existing
event is submitted at maximum logical volume, and all cues share one fixed ADSR.

SPU common-volume ownership is also split: resident-audio initialization sets
master volume and clears CD volume, while music initialization later enables and
sets CD input. Ducking must not add a third independent writer to those
registers.

## Presentation Event Contract

Sound and visual effects should consume one bounded, deterministic last-step
event list. They must not infer gameplay transitions independently.

The runner must produce a step-result payload at collision time rather than ask
the shell to reconstruct contacts later. At minimum it carries jump/land flags,
pickup and applied-hit world anchors, fidelity before/after, and outcome
before/after. The shell converts those world anchors to screen positions using
the same post-step camera used for rendering. This makes a full-health pickup
observable even though no heal flag is set and preserves the exact source point.

Recommended types:

```c
typedef enum P3PresentationEventType {
    P3_PRESENT_UI_MOVE = 0,
    P3_PRESENT_UI_CONFIRM,
    P3_PRESENT_UI_BACK,
    P3_PRESENT_PAUSE_OPEN,
    P3_PRESENT_PAUSE_CLOSE,
    P3_PRESENT_JUMP,
    P3_PRESENT_DOUBLE_JUMP,
    P3_PRESENT_LAND,
    P3_PRESENT_PICKUP,
    P3_PRESENT_HIT,
    P3_PRESENT_FIDELITY_CHANGE,
    P3_PRESENT_FELL,
    P3_PRESENT_DOWNED,
    P3_PRESENT_COURSE_CLEAR
} P3PresentationEventType;

typedef struct P3PresentationEvent {
    P3PresentationEventType type;
    uint8_t from_fidelity;
    uint8_t to_fidelity;
    uint8_t intensity;
    int16_t screen_x;
    int16_t screen_y;
} P3PresentationEvent;
```

The exact field packing can change during implementation, but the semantics may
not. Requirements:

- The list is fixed-capacity, allocation-free, has an overflow bit, and is
  cleared once at the beginning of each shell step.
- The batch includes `runner_stepped`. It is true only when the pre-step shell
  state was `P3RS_PLAYING` and `p3_runner_step()` actually ran.
- Repeated reads after a step return identical data. A later step clears the old
  events.
- Events are output only. They are not serialized and cannot affect gameplay
  branches, score, physics, RNG, or replay input.
- Fidelity fields are always present. Non-transition events use the active tier
  in both fields.
- A fidelity change emits exactly one event containing both the pre-step and
  post-step values. A direct 4 -> 2 change is not represented as 4 -> 3 plus
  3 -> 2.
- `to_fidelity == 0` is valid for a downed outcome. Presentation asset lookup
  clamps its era treatment to level 1 while still preserving zero in the event.
- Pickup and hit events describe the visible action. A separate fidelity-change
  event describes the health/audio/graphics transition when one occurred.
- Event positions use screen coordinates captured in the same tick. Audio can
  derive restrained pan from them; VFX can use the exact same location.

The shell should capture its pre-step state, clear the batch, step the runner
with an output result, then build presentation events before processing the
post-step `PLAYING -> RESULT` transition. A terminal runner event is therefore
available for that frame, while later result frames have `runner_stepped == 0`
and cannot replay stale flags. UI events originate from the shell's existing
pressed-edge state transitions. This keeps button holds silent and prevents
duplicate result sounds.

Recommended gameplay ordering within one tick is:

1. jump or double jump;
2. landing;
3. pickup or hit;
4. fidelity change; and
5. terminal outcome.

Playback priority, not list order, decides which cue may steal a voice.

## Audio Cue Mapping

`P3PresentationEvent` is the stable game-facing contract. A small shared mapper
turns it into a platform-neutral `P3AudioList`; the PS1 backend resolves each
semantic cue and era to a resident sample slot.

Do not expose generated sample slot numbers to runner code. Slot order is an
asset-build detail and may change as variants are added.

Initial cue inventory:

| Family | Variants | Intent |
| --- | ---: | --- |
| UI move, confirm, back | 3 common | Front-end readability |
| Jump, double jump, land | 4 eras each | Core movement feel |
| Pickup, hit | 4 eras each | World interaction |
| Fidelity down | 3 destination eras | 4 -> 3, 3 -> 2, 2 -> 1 |
| Fidelity up | 3 destination eras | 1 -> 2, 2 -> 3, 3 -> 4 |
| Fell, downed, clear | Common first; era variants if justified | Run outcomes |

A transition cue is selected by direction and final destination. If the delta is
greater than one, play one destination cue with stronger intensity, gain, or an
optional authored `large_delta` variant. Never queue boundary cues sequentially.

If another fidelity event arrives while a transition cue is active, the newest
event replaces that cue immediately and its destination wins. This is necessary
for deliberately rapid down-two/up-two mechanics.

The audio mapper reduces each complete same-tick batch before allocating voices.
If `P3_PRESENT_DOWNED` is present, one authored downed composite suppresses the
hit and fidelity-transition SFX for that batch; VFX still receives all events and
music still selects the level-1 channel. The composite must carry the impact and
failure weight itself. `COURSE_CLEAR` similarly suppresses routine movement/UI
cues from the same tick. This rule prevents idle voice capacity from turning one
fatal contact into three competing full-length sounds.

## Era Treatments

Era treatment is authored offline. Runtime filtering would spend CPU, complicate
mixing, and make asset identity depend on backend state.

| Graphics level | Identity | Sound direction |
| --- | --- | --- |
| 1, 1950s | Monochrome broadcast cartoon | Mono stage Foley, woodblock or xylophone UI, springy jump, compact thump, narrow broadcast bandwidth, restrained saturation |
| 2, 1980s | CRT arcade/cartoon | FM and analog arcade tones, gated impacts, bright pickup sequence, short electronic pitch sweeps |
| 3, early 2000s | Shiny tech | Glassy clicks, glossy swooshes, digital sparkles, crisp compressed transients without chiptune overlap |
| 4, modern real world | Natural and contemporary | Real foot/body impacts, clean layered movement, controlled low end, modern minimal UI transients |

Guidelines:

- Keep sources mono. The SPU voice supplies runtime pan.
- Avoid baking continuous hiss, vinyl noise, or room tone into every cue. Several
  overlapping samples would stack that noise and expose loop/end clicks.
- Preserve a common semantic contour across eras. A player should recognize a
  pickup or hit before consciously identifying its treatment.
- Use transition stingers to make the XA filter change feel intentional. A down
  stinger should begin with the departing era's transient and resolve toward the
  destination era; an up stinger should do the reverse.
- Do not time transition stingers to a fixed musical beat. XA tracks share time
  but have different compositions, and a change must remain responsive at any
  phase.
- Keep routine cues short. Suggested authored lengths are 60-180 ms for UI and
  land cues, 100-240 ms for jumps/pickups/hits, and 150-300 ms for transitions.

## Source Rights And Attribution

A small cohesive original or commissioned pack is preferable to dozens of
unrelated downloads. It gives the game a consistent vocabulary and reduces
credit and relicensing risk.

External-source policy:

- Prefer CC0 1.0.
- Accept CC BY 4.0 only when the creator, title, canonical source page, license,
  and modifications can be credited exactly.
- Reject NC, ND, unclear "royalty-free" terms, unverifiable uploads, and assets
  with unclear AI/model/training provenance.
- Review ShareAlike material separately before use; do not assume an adaptation
  can be mixed into the game without additional distribution obligations.
- Courtesy-credit CC0 creators in both documentation and the in-game roll.

Tracked research layout:

```text
research/audio/sfx/
  README.md
  SOURCES.tsv
  ATTRIBUTION.md
  sources/
  auditions/
```

Each source row must record:

- status (`selected`, `alternate`, or `rejected`);
- cue and intended era;
- source filename and SHA-256;
- title and creator;
- canonical source-page and direct-file URLs;
- license identifier and license URL;
- download date;
- original format, channels, sample rate, and duration; and
- rejection reason or planned modifications.

Final authored masters should live under `assets/raw/audio/sfx/`. Add an approved
source-hash manifest under `config/ps1/` so a release cannot silently substitute
a different recording. Preserve license texts or stable license-page snapshots
where redistribution permits it.

Create `docs/SOUND_EFFECTS_CREDITS.md` when sounds are selected. It must record
the exact processing performed, final cue names, processed hashes, and full
clickable links. The in-game credits should include the section heading, creator
names, track/pack titles where space permits, and license identifiers. Full URLs
belong in the tracked document and release notes; the PS1 roll can show the
source domain without attempting to fit long URLs.

## Authoring And Build Pipeline

### Canonical inputs

Keep lossless mono WAV masters as the canonical final inputs. Source downloads
remain unchanged in research storage; edits produce separate mastered files.
Do not make a lossy audition file the only retained source.

For every master:

- trim unintended leading silence while preserving deliberate anticipation;
- remove DC offset;
- add short edge fades where needed to prevent key-on/end clicks;
- render mono at the selected rate;
- prevent sample clipping; and
- record the artistic gain, filtering, saturation, and layering decisions.

Integrated LUFS is not a reliable target for a 100 ms transient. Validation
should report sample peak, short-window RMS, duration, DC offset, and leading
silence. Final gain is decided by calibrated audition against the `-19 LUFS`
music masters, not by forcing every cue to the same number.

### Encoding

Add a deterministic preparation script, tentatively
`scripts/prepare-zoomies-sfx.sh`, that:

1. verifies every selected master against the approved source hash manifest;
2. validates format and measured audio properties;
3. converts to the declared mono sample rate if the approved master is not
   already at that rate;
4. invokes the repository-pinned `psxavenc -t spu -f RATE -a 64 -n`, explicitly
   ignoring accidental loop metadata in one-shot source WAVs;
5. verifies the exact block sequence: leading zero predictor-reset block,
   program blocks, terminal silent block with flags `0x05`, then zero-only
   padding to a 64-byte DMA transfer size;
6. records encoder/tool versions and hashes; and
7. emits a manifest containing source, master, encoded hashes, bytes, sample
   rate, decoded duration, cue metadata, and budget totals.

Do not implement a second ADPCM encoder inside `assetc`. `assetc` should validate
and pack the encoded outputs into generated C data or a bank binary.

### Variable-length bank contract

The generated sample descriptor needs, at minimum:

```c
typedef struct P3Ps1AudioResidentSample {
    const uint32_t *words;
    const char *id;
    uint32_t byte_count;
    uint32_t program_samples;
    uint32_t playback_samples_to_end;
    uint16_t sample_rate;
    uint16_t duration_ticks;
    uint8_t priority;
    uint8_t group;
    uint8_t cooldown_frames;
    uint8_t logical_gain;
    uint8_t duck_profile;
} P3Ps1AudioResidentSample;
```

The exact generated layout may pack fields more tightly, but it may not assume a
common sample byte count. `program_samples` is the approved audible program
length. `playback_samples_to_end` counts the leading 28-sample predictor-reset
block, the program rounded up to whole 28-sample ADPCM blocks, and the terminal
28-sample silent loop-trap block. For the pinned `psxavenc -n` contract:

```text
playback_samples_to_end = (1 + ceil(program_samples / 28) + 1) * 28
duration_ticks = ceil(playback_samples_to_end * 60 / sample_rate)
```

Only `duration_ticks` is the deterministic allocator lifetime. Zero bytes added
after the terminal trap to reach a 64-byte transfer size are not playback blocks.
Generator and validator must compare the sum of padded sample lengths to the bank
total.

For the first authored bank, generated C arrays are acceptable because they keep
boot behavior simple and avoid seeking while XA music is active. Measure the
resulting main-RAM/EXE cost. If the bank approaches the 96 KiB ceiling or harms
the main-RAM guard, move it to a CD asset loaded and uploaded before XA starts,
then release the main-RAM staging buffer. Do not add mid-run CD bank swapping.

## PS1 Budgets

Hardware limits and first-pass policy:

- SPU RAM: 512 KiB total.
- Resident SFX data begins no earlier than `0x1010`; the actual start and every
  sample address are aligned to the SPU's 8-byte address unit.
- Common/player SFX target: 64-80 KiB.
- Resident SFX hard ceiling: 96 KiB.
- Sample slots: target no more than 40, hard ceiling 48 for this pass.
- SFX playback voices: 8 of 24 hardware voices.
- Remaining voices: 16 reserved for future ambience, character, and system use.
- Reverb: disabled until its SPU RAM work area and voice routing are explicitly
  budgeted.

Mono SPU-ADPCM uses 16 bytes for 28 decoded samples. Approximate storage:

| Sample rate | Bytes per second | Seconds in 96 KiB |
| ---: | ---: | ---: |
| 18,900 Hz | 10.5 KiB | 9.1 s |
| 22,050 Hz | 12.3 KiB | 7.8 s |
| 32,000 Hz | 17.9 KiB | 5.4 s |

Use 18.9 or 22.05 kHz for most cues. A 32 kHz modern signature cue is allowed
only when a blind audition demonstrates an audible benefit worth the memory.

The manifest and artifact validator must reject:

- a bank above 96 KiB;
- an encoded sample length or total bank length that is not padded to a 64-byte
  DMA transfer size;
- a sample start address that is not 8-byte aligned;
- an address range outside the declared SPU region;
- missing or duplicate semantic/style mappings;
- invalid end flags;
- a sample rate outside the approved set; and
- generated bank/header/manifest drift.

## Voice Allocation And Mixing

Replace strict round-robin playback with a deterministic priority allocator.
Each active voice tracks sample ID, group, priority, start tick, expected end
tick derived from `duration_ticks`, and a monotonically increasing generation.

Allocation policy:

1. Reuse a finished voice.
2. Reuse the same retrigger group when that group's policy is `replace`.
3. Use an idle voice.
4. Otherwise steal the oldest voice at the lowest priority only if the incoming
   cue has equal or higher priority.
5. Drop the event and increment a diagnostic counter if no legal victim exists.

Tie breaks use voice index, making host policy tests deterministic.

Suggested classes:

| Class | Examples | Policy |
| --- | --- | --- |
| Critical | fidelity transition, downed, clear | Protected; newest transition replaces the prior transition |
| High | hit, pickup, pause/result confirm | May steal routine cues |
| Routine | jump, double jump, UI confirm | Normal allocation |
| Low | land, UI move | Cooldown/group limited; first to be stolen |

Do not add random pitch in the first pass. If variations are later needed, select
them deterministically from event type and simulation frame, and include that
selection in audio-list hash tests.

All resident sources are mono. Pan is applied by SPU left/right voice volume.
Keep player-centric cues near center; use restrained positional pan for world
events so television or mono playback remains readable.

### Register ownership and ducking

Create one PS1 mixer owner for common SPU master and CD-input volume. The music
module owns XA file/filter/stream control; it should not independently fight the
mixer for CD gain. SPU initialization happens once before music starts and is
never repeated during play.

The music state machine must publish an explicit stream safety gate to that
mixer. The gate is closed before startup and controller-error recovery and opens
only after a checked `ReadS` succeeds. A normal authored sentinel restart may
retain the open gate unless its read fails. Final CD gain is the combination of
this safety gate, the user music setting, and the current duck envelope; no other
module writes the CD-input volume registers.

Initial duck profiles:

| Trigger | Duck | Attack | Hold | Release |
| --- | ---: | ---: | ---: | ---: |
| Fidelity transition | about -4.5 dB | 1 frame | 4-6 frames | 12-18 frames |
| Downed or clear | about -6 dB | 1 frame | 8-12 frames | 18-24 frames |
| UI confirm over music | about -1.5 dB | 1 frame | 2 frames | 8-12 frames |
| Jump, land, routine pickup | none initially | n/a | n/a | n/a |

These are audition starting points, not release constants. A new critical event
extends the hold and takes the deeper duck target; it must not compound gain
reductions. During rapid fidelity changes, the transition voice is replaced but
the duck envelope remains continuous.

Per-frame order on PS1:

1. read input;
2. step runner shell and produce presentation/audio events;
3. resolve the final fidelity and issue at most one XA filter change;
4. submit resident SFX and update the mixer/duck envelope; and
5. build and render the frame.

The XA target and transition SFX therefore describe the same destination in the
same tick. No seek, stream restart, intermediate channel, or delayed cue is
introduced for a multi-level change.

## Mute And Options Policy

The active Zoomies shell currently lacks the older shell's persisted sound-mute
route. Before final SFX release, add independent `MUSIC` and `SFX` options if
save-format work is acceptable; otherwise add one master audio toggle and record
the limitation.

Mute behavior must be explicit:

- SFX mute suppresses resident-event submission but does not suppress
  presentation/VFX events.
- Music mute controls CD input gain without stopping/restarting the XA timeline,
  so unmute resumes in sync.
- Toggling mute cannot alter runner state or replay hashes.
- Unmuting can play one confirm cue; muting must not play after the setting has
  taken effect.

## Implementation Phases

### Phase 1: Shared events and restored route

- Add the bounded, step-scoped presentation batch shared by VFX and SFX before
  either consumer is implemented.
- Add a runner step-result payload for pickup/applied-hit anchors and transitions.
- Emit existing UI edges and runner events using the placeholder slots.
- Build and submit the list from `src/ps1/main.c` every frame.
- Require `p3_ps1_audio_play_list` and one actual key-on call path in the PS1 map
  validator.
- Add host tests for clear-after-step, repeated reads, event order, and no held
  UI repetition, terminal-step delivery, and stale-event suppression.

Exit gate: a live DuckStation run audibly produces placeholder cues and the PS1
map proves the route cannot be dead-stripped.

### Phase 2: Semantic mapping and batch reduction

- Convert presentation events to semantic audio cues.
- Add explicit fatal/clear same-tick reduction before voice allocation.
- Add direct multi-tier transition tests before adding transition art or audio.

Exit gate: a scripted host sequence yields one stable event hash for 4 -> 2 and
1 -> 3 changes, with no intermediate fidelity events.

### Phase 3: Real asset and provenance pipeline

- Research or author candidate cue families and retain audition files.
- Approve sources and licenses before integrating them.
- Add lossless mastered WAVs, source hashes, provenance, and attribution.
- Add the pinned WAV-to-SPU preparation script.
- Upgrade `assetc`, generated data, manifest, backend upload, tests, and artifact
  validation for variable lengths and expanded slots.

Exit gate: all cues decode, bank totals stay within budget, source/master/encoded
hashes are recorded, and no placeholder block specification remains active.

### Phase 4: Era families and transitions

- Integrate the four treatments for movement and interaction cues.
- Integrate six boundary transition stingers.
- Add direct large-delta behavior without chained playback.
- Update in-game and tracked credits.

Exit gate: the user can identify all four eras from SFX alone in a blind practice
run, and rapid down-two/up-two inputs remain immediate and uncluttered.

### Phase 5: Mixer and voice hardening

- Add priority allocation, cooldowns, protected transition replacement, and
  diagnostics.
- Consolidate common/CD volume ownership.
- Tune ducking against the final XA masters.
- Add mute behavior and persistence as scoped.

Exit gate: worst-case bursts do not cut off transition/outcome cues, music gain
returns smoothly, and repeated rapid switches do not click or pump.

### Phase 6: Release verification

- Run host tests, asset tests, PS1 build, image build, and artifact validation.
- Perform a live DuckStation audition of every cue and transition sequence.
- Capture a short lossless emulator output for waveform/onset inspection without
  enabling verbose emulator logs.
- Confirm credits and release-note links against selected-source hashes.

Exit gate: release artifacts contain the exact approved bank, provenance, and
credits, and the branch-to-main release workflow includes all SFX changes.

## Test Matrix

### Core and shell

- Idle frames emit no events.
- Held menu input does not repeat edge-triggered UI cues.
- Ground jump and double jump emit distinct events.
- Landing emits once, not every grounded frame.
- A full-health treat emits pickup without fidelity change.
- A damaged-player treat emits pickup plus exactly one up transition.
- A valid hazard hit emits hit plus exactly one down transition.
- Suppressed contact emits according to the chosen contact policy but never a
  false fidelity transition.
- Fatal damage emits hit, 1 -> 0, and downed once; its audio mapping does not
  produce three competing full-length cues.
- The downed batch reduction selects one composite while VFX still receives hit,
  transition, and outcome events.
- Fall and course clear emit once across the playing-to-result state transition.
- Pause, resume, restart, quit, and result confirm emit the documented UI cue.
- A direct 4 -> 2 or 1 -> 3 transition emits one fidelity-change event.
- Repeated list reads are identical; the next shell step clears old events.
- List overflow is deterministic, visible in diagnostics, and cannot mutate the
  simulation.
- Presentation/audio list changes do not alter gameplay or render hashes unless
  a VFX consumer intentionally adds cosmetic render commands.

### Asset pipeline

- Exact selected cue/style set with no missing or duplicate mappings.
- Source, master, and encoded SHA-256 values match approved manifests.
- Encoder/tool hashes match the pinned toolchain.
- Source loop metadata cannot turn a one-shot into a loop because encoding uses
  the explicit `-n` policy.
- Every encoded sample is mono SPU-ADPCM, has a leading reset block and terminal
  silent loop trap, and is padded to 64 bytes.
- Decoded audible program length matches `program_samples` within one ADPCM
  block, and the exact encoded block sequence yields the declared
  `playback_samples_to_end`.
- Leading silence, DC offset, peak, and short-window RMS stay within declared
  validation limits.
- Decoded first/last windows are inspected for key-on/end clicks.
- Total slots and bytes stay below hard limits.
- Generated source, header, runtime manifest, and golden manifest agree.

### PS1 backend

- Variable sample addresses are monotonic, 8-byte aligned, and inside the
  reserved SPU range; encoded lengths are padded to 64-byte DMA sizes.
- Pitch values match declared sample rates.
- Generated `duration_ticks` equals the ceiling conversion from
  `playback_samples_to_end`, including reset, rounded program, and terminal trap
  blocks, and drives deterministic expected-end ticks.
- Priority allocator chooses a deterministic voice and victim.
- Low-priority land/UI cues cannot steal a critical transition or outcome.
- Newest transition replaces the prior transition during rapid changes.
- The mixer safety gate keeps CD input closed through startup/error recovery and
  reopens only after a checked stream read succeeds.
- Cooldowns stop landing/UI spam without dropping distinct critical events.
- Unknown cues and unloaded samples fail closed and increment diagnostics.
- Playback symbols and final authored sample symbols remain present in the link
  map.

### Live audition

- Every cue is audible over each final song at normal console volume.
- Every cue remains intelligible on stereo television, summed mono, and small
  speakers.
- All four treatments are distinguishable without becoming parody noise.
- Transition onset feels immediate and corresponds to the visible tier.
- Rapid 4 -> 2 -> 4 and 1 -> 3 -> 1 sequences select only final targets.
- No clicks occur on key-on, voice replacement, XA switch, pause, mute, or loop.
- Ducking does not pump on normal jumps/landings and returns to the exact music
  base gain.

## Red-Team Checklist

Before calling the layer complete, challenge these failure modes directly:

- The bank uploads but the active shell still never submits it.
- A map validator passes while playback code is dead-stripped.
- Audio and VFX independently compute different old/new tiers.
- A two-level change queues two effects and feels delayed.
- A full-health pickup disappears silently because heal did not occur.
- A fatal hit produces overlapping hit, transition, and downed sounds with no
  priority policy.
- Round-robin reuse cuts a critical cue with a landing sound.
- Era noise baked into each sample stacks into audible hiss.
- Peak-normalized micro-cues are perceptually mismatched against music.
- Runtime music duck and music initialization write conflicting CD volumes.
- A larger generated C bank consumes unacceptable main RAM as well as SPU RAM.
- Reverb is enabled later and overwrites the unreserved top of SPU RAM.
- A source URL, license, creator, edit notice, or hash is missing at release.
- The in-game credits roll overflows or omits an attributed creator.
- Sound mute accidentally suppresses VFX events or changes replay hashes.

## Technical Research References

Reviewed 2026-07-11:

- [Pinned psxavenc source](https://github.com/WonderfulToolchain/psxavenc/tree/82f3871c5fe5e82e71016a6636aba25ddddf2ca8)
  and its [format documentation](https://github.com/WonderfulToolchain/psxavenc)
  for raw mono SPU-ADPCM, sample-rate conversion, alignment, loop flags, and
  one-shot encoding behavior.
- [psx-spx SPU reference](https://psx-spx.consoledev.net/soundprocessingunitspu/)
  for 512 KiB sound RAM, 24 voices, 8-byte sample addresses, 16-byte/28-sample
  ADPCM blocks, terminal loop traps, CD-input gain, and reverb memory ownership.
- [PSn00bSDK project capabilities](https://github.com/Lameguy64/PSn00bSDK)
  for the active SDK's SPU DMA and XA playback model.

## Likely Files

Runtime and shared contracts:

- `src/core/p3_runner.h`
- `src/core/p3_runner.c`
- `src/core/p3_runner_shell.h`
- `src/core/p3_runner_shell.c`
- `src/core/p3_audio.h`
- `src/core/p3_audio.c`
- `src/ps1/main.c`
- `src/ps1/p3_ps1_audio.h`
- `src/ps1/p3_ps1_audio.c`
- `src/ps1/p3_ps1_music.h`
- `src/ps1/p3_ps1_music.c`
- optional `src/ps1/p3_ps1_mixer.h` and `.c`

Assets, tools, and release gates:

- `assets/raw/audio/resident_sfx.json` or its versioned replacement
- `assets/raw/audio/sfx/`
- `research/audio/sfx/`
- `config/ps1/zoomies_sfx_sources.sha256`
- `tools/assetc/assetc.py`
- `scripts/prepare-zoomies-sfx.sh`
- `scripts/build-assets.sh`
- `scripts/validate-artifacts.sh`
- `scripts/release.sh`
- `src/ps1/generated/p3_ps1_audio_bank.c`
- `src/ps1/generated/p3_ps1_audio_bank.h`

Tests and documentation:

- `tests/runner/test_runner_main.c`
- `tests/unit/test_main.c`
- `tests/tools/test_assetc.py`
- `tests/goldens/ps1_resident_sfx_manifest.json`
- `docs/SOUND_EFFECTS_CREDITS.md`
- `docs/MILESTONES.md`
- release notes under `docs/releases/`
