# Zoomies XA Streaming Prototype

Status: active prototype. This replaces the CDDA audition path for adaptive
music because CDDA track seeks are too slow for seamless fidelity changes.

## Design

`scripts/prepare-zoomies-xa.sh` turns the four cleaned/remapped WAVs into one
interleaved CD-XA file:

```text
build-assets/music/xa/ZOOMIES.XA
```

All four tracks are encoded as equal-duration stereo XA-ADPCM streams and
interleaved in repeating channel order. The runtime keeps the drive reading the
same file and changes only the XA filter channel when graphics fidelity changes.

| XA file | XA channel | Graphics level | Song |
| --- | --- | --- | --- |
| 1 | 0 | 4 / full cartoon color | Solace |
| 1 | 1 | 3 / blocky pixels | Porcupine Rag |
| 1 | 2 | 2 / color text | Black and White Rag |
| 1 | 3 | 1 / black-and-white text | Kitten on the Keys |

Current excerpt length is 168 seconds per channel. The generated interleaved
asset is about 29 MB, which is small enough for the current PS1 image.

## Build

Build the executable and disc image without launching the emulator:

```bash
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh
./scripts/validate-artifacts.sh
```

`scripts/make-cd-image.sh` regenerates `ZOOMIES.XA`, then packs it as a mixed
file in the data track through `config/ps1/cd_layout.xml`.

## Runtime Path

- `p3_ps1_music_init()` locates `\ZOOMIES.XA;1`, enables CD audio through the
  SPU, sets CD mode to double-speed/realtime/sector-filtered, selects channel
  0, and starts `CdlReadS`.
- `p3_ps1_music_update_for_fidelity()` maps runner fidelity to XA channel and
  calls `CdlSetfilter` only when the desired channel changes.
- The CD ready callback watches for the interleaver's trailing non-audio
  sectors and restarts `CdlReadS` from the same file location to loop.

## Audition Checklist

When interactive testing is approved, run:

```bash
./scripts/run-duckstation.sh
```

Listen for:

- Music starts on the clean Solace channel at boot/menu.
- Taking damage changes the music without the old CDDA seek gap.
- Recovery changes back upward without restarting from the top of a song.
- The loop restart near the 168-second boundary does not click or hang.
- The lowest graphics state uses the hissy Kitten on the Keys track.

Do not treat the current fixed 168-second cut as final loop editing. The next
music pass should choose phrase-accurate loop points and then regenerate the XA
file.
