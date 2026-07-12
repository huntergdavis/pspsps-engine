# Zoomies XA streaming

Status: active four-era soundtrack pipeline. CDDA was rejected because track
seeks are too slow for fidelity changes during play.

## Format contract

`scripts/prepare-zoomies-masters.sh` creates four level-matched 256-second PCM
masters. `scripts/prepare-zoomies-xa.sh` encodes and interleaves them as:

```text
build-assets/music/xa/ZOOMIES.XA
```

The asset and runtime share one cadence contract:

```text
sample rate       37,800 Hz
channels          stereo
XA sample depth   8-bit ADPCM
frames per sector 1,008
CD speed          2x
interleave stride 4
```

One channel consumes `37,800 / 1,008 = 37.5` sectors/second. A 2x drive with a
four-sector stride supplies `75 * 2 / 4 = 37.5` selected sectors/second. The old
4-bit asset consumed only 18.75 sectors/second and therefore played at double
speed under the same runtime mode.

| XA file | Channel | Graphics level | Song |
| --- | ---: | ---: | --- |
| 1 | 0 | 4 / modern | Jump, Slide, Race! |
| 1 | 1 | 3 / early 2000s | Shiny Tech |
| 1 | 2 | 2 / 1980s | Cyber Runner |
| 1 | 3 | 1 / 1950s | Malt Shop Bop |

The runtime keeps one sequential read active and changes only the XA
file/channel filter. The next selected sector arrives within approximately
26.7 ms without a drive seek. Every channel has the same physical duration, so
rapid direct changes such as level 4 to level 2 remain time-aligned.

## Mastering contract

- Every source song plays completely at native tempo and pitch at least once.
- Malt Shop Bop, Cyber Runner, and Shiny Tech then use bar-aligned loop beds.
- Jump, Slide, Race! repeats its uploader-authored 64-second native loop four
  times.
- Static gain targets -19 LUFS; no compressor or limiter is used.
- A 20 Hz high-pass removes subsonic/DC content before deterministic SoXR
  resampling and PCM16 dithering.
- The four source, master, per-channel XA, and interleaved hashes are recorded
  and checked independently.

## Loop contract

Each channel ends with 20 non-audio sentinel sectors carrying that channel's
file/channel subheader. The ready callback drains the first selected sentinel
and latches exactly one restart request. The main thread performs `CdlSetloc`
and `CdlReadS`; it does not issue repeated CD commands from interrupt context.

The terminal Form-2 EDC is recalculated after the encoder sets EOF. The
validator checks duplicated subheaders, coding byte `0x11`, channel order,
sector counts, sentinel headers, per-channel hashes, and terminal EDC.

## Verification

```bash
./scripts/build-all.sh
./scripts/validate-zoomies-xa.py
./scripts/validate-artifacts.sh
```

`validate-zoomies-xa.py` deinterleaves and decodes the actual 8-bit shipping XA
with a pinned vgmstream revision, then verifies 256-second duration, 37.8 kHz
stereo output, loudness, true peak, and loop-boundary discontinuity for all four
channels.

Live DuckStation and real-hardware listening remain required for transition
feel. Requested-versus-applied state, rapid multi-tier retargeting, result-screen
policy, late-sentinel recovery, and bounded command retries are covered by the
fake-CD state-machine tests. The next transition pass is limited to human
audition and tuning of musical timing and feel without changing this asset
cadence.
