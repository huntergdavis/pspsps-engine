# Zoomies Audio Repair Plan

Status: approved audit record; implementation is reserved for the independent
`~/workspace/pspsps-engine-2nd-checkout` workspace.

## Goal

Make all four fidelity songs play at the correct speed and a coherent perceived
volume, switch in roughly one frame, remain mapped to the visible health tier,
and complete whole-song repetitions when the player stays in one tier.

The original `~/workspace/pspsps-engine` checkout is being used by a separate
graphics agent. Audio implementation must not modify that checkout after the
second checkout has been created.

## Confirmed Failures

### 1. XA cadence is authored for 1x but read at 2x

The current asset is 37,800 Hz, stereo, 4-bit XA-ADPCM with one sector for each
channel in a four-sector stride. Each XA sector contains 2,016 stereo sample
frames, so one stream requires:

```text
37,800 / 2,016 = 18.75 sectors/second
```

Stride 4 supplies 75 / 4 = 18.75 sectors/second at 1x. Runtime enables
`CdlModeSpeed`, so it supplies 150 / 4 = 37.5 sectors/second at 2x. The stream is
fed at twice its encoded cadence. The current interleaved file contains 168
seconds of samples per channel but is physically traversed in about 84.53
seconds at 2x.

Relevant code:

- `scripts/prepare-zoomies-xa.sh`
- `src/ps1/p3_ps1_music.c`
- `scratch/tool-src/psxavenc/libpsxav/adpcm.c`

### 2. The four masters are not level-matched

Measurements from the exact source files selected by the XA script:

| Tier | Song | Integrated loudness | True peak |
| --- | --- | ---: | ---: |
| GFX4 | Solace | -16.7 LUFS | 0.0 dBTP |
| GFX3 | Porcupine Rag | -19.8 LUFS | -5.5 dBTP |
| GFX2 | Black and White Rag | -27.5 LUFS | -10.3 dBTP |
| GFX1 | Kitten on the Keys | -35.3 LUFS | -12.1 dBTP |

The 18.6 LU range is baked into the inputs. The build script performs no
normalization and runtime uses one fixed CD gain for every channel.

### 3. Every song is truncated

The authoring script forces every input to 168 seconds. Source durations are:

| Song | Source duration | Omitted by current build |
| --- | ---: | ---: |
| Solace | 321.956 s | 153.956 s |
| Porcupine Rag | 170.287 s | 2.287 s |
| Black and White Rag | 227.856 s | 59.856 s |
| Kitten on the Keys | 221.344 s | 53.344 s |

### 4. Practice mode has redundant boundary events

Four live tiers have three downward transitions and three upward transitions:

```text
4 -> 3 -> 2 -> 1
1 -> 2 -> 3 -> 4
```

Practice currently creates four hazards and four treats. The fourth hazard at
tier 1 emits a hit without changing fidelity, and the fourth treat at tier 4
emits a heal without changing fidelity.

### 5. Result visuals and music disagree

The result screen renders the runner at its final fidelity, but `src/ps1/main.c`
forces all non-playing states to GFX4 music. A damaged or downed result screen
therefore requests the clean full-health song.

### 6. Stream restart and state reporting are fragile

- The CD-ready interrupt can request a restart for every trailing non-audio
  sector instead of latching one restart for the main loop.
- The generated asset has 80 trailing null sectors.
- Initialization marks the player initialized before filter and stream startup
  have both succeeded.
- Requested and audibly applied channels are represented by the same state.
- Transition logging is unconditional at the exact point where latency matters.
- Full-sector metadata is requested by the loop detector without an explicit
  full-sector delivery mode; this must be made explicit or replaced with a
  simpler authored sentinel contract.

### 7. The static song mapping is correct

Runtime constants, authoring order, and built XA sector headers agree:

```text
fidelity 4 -> XA channel 0 -> Solace
fidelity 3 -> XA channel 1 -> Porcupine Rag
fidelity 2 -> XA channel 2 -> Black and White Rag
fidelity 1 -> XA channel 3 -> Kitten on the Keys
```

The perceived mapping error comes from cadence, loudness, transition, and shell
state behavior rather than a reversed channel table.

## Implementation Direction

### Asset format

Use 37,800 Hz, stereo, 8-bit XA-ADPCM, stride 4, and retain 2x CD speed.

For 8-bit stereo, each sector contains 1,008 sample frames. One channel needs
37.5 sectors/second, and stride 4 at 2x supplies exactly 150 / 4 = 37.5. This
keeps the selected-channel period under about 27 ms and avoids the current
4-bit quantization penalty. The build must derive or assert this relationship;
sample format, disc speed, and stride must never be independent unchecked
constants again.

### Loudness mastering

Apply offline static gain toward approximately -25 LUFS while keeping true peak
at or below -1 dBTP. Do not add dynamics compression merely to meet the target.
The measured inputs permit a common target near -25 LUFS with static gains of
approximately:

```text
GFX4  -8.3 dB
GFX3  -5.2 dB
GFX2  +2.5 dB
GFX1 +10.3 dB
```

Re-measure the exact post-resample inputs and record measured LUFS, true peak,
applied gain, sample format, source hash, and encoded hash in the manifest.

### Whole-song common timeline

Instant XA filter switching means all four streams share one physical timeline.
Independent seek-to-start behavior is incompatible with instant switching on a
single PS1 CD/XA decoder. Author a common whole-song cycle instead.

Recommended cycle: approximately 664 seconds, using complete repetitions:

```text
Solace                 2 repetitions
Porcupine Rag          4 repetitions
Black and White Rag    3 repetitions
Kitten on the Keys     3 repetitions
```

Pitch-preserving tempo correction to a common boundary is at most about 3%:

```text
Solace                -3.03% tempo
Porcupine Rag         +2.58% tempo
Black and White Rag   +2.94% tempo
Kitten on the Keys     0.00% tempo
```

At 8-bit stereo and 2x this common asset is expected to be about 222 MiB, which
fits comfortably on the disc. Each stream must end on the common sector
boundary after a whole number of complete song repetitions. Natural
end-to-start seams must be auditioned; use short authored seam fades only where
needed rather than cutting arbitrary timestamps.

The current GFX4 source is Vorbis-derived while the other sources originated as
lossless files. Preserve the selected song for this repair, but record that
lossy source provenance in the manifest. Replacing the performance requires a
separate content decision.

### Runtime transition behavior

Implement an explicit music state machine with separate requested and applied
channels:

1. Detect an actual fidelity change.
2. Ramp CD input down over no more than one frame.
3. Issue one filter change.
4. Ramp CD input back to the mastered level over one frame.
5. Keep stable frames command-free.

A true overlapping crossfade is not available through the single hardware XA
decoder. The short dip is intended to mask discontinuity while keeping the
switch perceptually immediate.

The CD-ready interrupt must only drain/latch a single restart request. The main
loop performs and verifies the restart, updates applied state only after command
success, and retries recoverable failures. Debug transition printing must be
compile-time gated.

### Fidelity boundary behavior

- Practice uses exactly three effective hazards and three effective heals, or
  explicitly suppresses no-op hit/heal events at tier boundaries.
- RESULT keeps the final runner fidelity for music while it renders that runner.
- Title, menu, options, scores, and credits deliberately use the GFX4 song.
- Fidelity 0, where observable during a fatal result, maps to the GFX1 song.

## Verification Gates

### Unit and state tests

- Table-test fidelity `4, 3, 2, 1, 0` against channels `0, 1, 2, 3, 3`.
- Test same-frame damage and heal mapping before render submission.
- Test exactly three practice damage transitions and three heal transitions.
- Test no boundary event when fidelity cannot change.
- Test RESULT music fidelity matches the runner being rendered.
- Mock CD commands and assert one filter command per real transition and none on
  stable frames.
- Test startup and restart failure recovery.

### Asset validation

- Assert `75 * speed_multiplier / stride` equals the encoded sectors-per-second
  requirement for every channel format.
- Parse every XA subheader and verify file number, channel, submode, coding info,
  channel order, and sector counts.
- Deinterleave each channel and compare its hash with the per-channel manifest.
- Verify every authored repetition contains the complete source program.
- Verify equal channel sector counts and a common loop boundary.
- Verify integrated loudness and true peak against tolerances.
- Decode the final XA channels and inspect transition and loop boundaries for
  discontinuities.

### Emulator and listening validation

- Capture DuckStation audio while scripted practice traverses all damage and
  heal boundaries.
- Fingerprint each captured section to prove the audible channel matches the
  visible tier.
- Measure switch latency; target less than 50 ms with no sustained silence.
- Confirm normal tempo and duration rather than relying only on header metadata.
- Soak through the full common loop and one restart.
- Perform a final human audition for level balance, codec artifacts, clicks, and
  whether each tier has the intended distinct character.

## Expected Files

The repair should remain narrowly scoped to:

- `scripts/prepare-zoomies-xa.sh`
- `scripts/validate-artifacts.sh`
- `src/ps1/p3_ps1_music.c`
- `src/ps1/p3_ps1_music.h`
- `src/ps1/main.c`
- `src/core/p3_runner.c`
- focused runner/music tests
- XA/music documentation and generated manifests

Do not modify the graphics agent's renderer, bezel generator, or generated bezel
header as part of the audio repair.
