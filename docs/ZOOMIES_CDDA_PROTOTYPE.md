# Zoomies CDDA Prototype

Status: proven fallback prototype. CDDA confirmed that the inverse-fidelity
music mapping works, but track seek latency is too high for adaptive gameplay.
The active prototype path has moved to interleaved CD-XA streaming.

## Track Map

Track 01 is the PlayStation data track.

| Disc track | Graphics level | Song |
| --- | --- | --- |
| 02 | 4 / full cartoon color | Solace |
| 03 | 3 / blocky pixels | Porcupine Rag |
| 04 | 2 / color text | Black and White Rag |
| 05 | 1 / black-and-white text | Kitten on the Keys |

The runtime follows `P3Runner.fidelity`: full-color/title/menu uses track 02,
damage steps down through tracks 03 and 04, and the lowest live tier uses track
05. Track switches restart the selected CDDA track from its beginning. That is
acceptable for this prototype, but it is not the final adaptive-music design.

## Source And Staging

The source WAVs are expected at:

```text
scratch/zoomies_music_work/remapped_inverse_fidelity_audition_16bit
```

Stage CDDA-ready files with:

```bash
./scripts/prepare-zoomies-cdda.sh
```

The script writes:

```text
build-assets/music/cdda/TRACK02_GFX4_full_color_no_hiss.wav
build-assets/music/cdda/TRACK03_GFX3_blocky_pixels_light_hiss.wav
build-assets/music/cdda/TRACK04_GFX2_color_text_more_hiss.wav
build-assets/music/cdda/TRACK05_GFX1_bw_text_most_hiss.wav
build-assets/music/cdda/MANIFEST.tsv
```

Each staged file is normalized to CDDA-compatible `pcm_s16le`, 44100 Hz, stereo.

## Build

Build the PS1 executable and mixed-mode bin/cue:

```bash
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh
./scripts/validate-artifacts.sh
```

`scripts/make-cd-image.sh` now builds the active XA prototype instead. To
recreate only these CDDA WAVs for comparison, run `scripts/prepare-zoomies-cdda.sh`.

## Launch Later

Do not launch DuckStation automatically during unattended work. When ready to
audition interactively:

```bash
./scripts/run-duckstation.sh
```

That script defaults to `./Zoomies.cue`.

## Known Prototype Limits

- No crossfade or bar-aligned transition yet.
- No excerpt loop editing yet; each CDDA track loops only by replaying after
  auto-pause at the end.
- CDDA is simple and good for this feel test, but XA is still the likely final
  path if we need tighter adaptive transitions or smaller disc usage.
