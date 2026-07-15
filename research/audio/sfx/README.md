# Zoomies event SFX archive

This archive preserves the exact Kenney source clips used to build the first
era-aware Zoomies sound effects. Source audio is immutable and stored through
Git LFS. `SOURCES.tsv` records provenance, license, duration, and SHA-256.

The shipped sounds cover the two screen takeover events:

| Event | 1950s | 1980s | Early 2000s | Modern |
| --- | --- | --- | --- | --- |
| OOPS | struck studio bell | gated arcade fall | Y2K three-tone fall | tight punch/error layer |
| GOOD BOY | sax sting and confirmation | gated arcade rise | Y2K three-tone rise | clean confirmation |

All source packs are CC0 1.0. Attribution is not legally required, but Zoomies
retains a courtesy credit to Kenney Vleugels in source, documentation, the game,
and public release materials.

## Pipeline

- `sources/` contains the ten unmodified selected OGG files.
- `licenses/` contains the license text supplied in each source pack.
- `assets/raw/audio/sfx/mastered/` contains the reviewed mono PCM masters.
- `scripts/prepare-zoomies-sfx.sh --check` verifies sources and masters, encodes
  every master with the pinned `psxavenc`, and byte-compares the result.
- `assets/raw/audio/sfx/encoded/` contains the exact resident SPU-ADPCM payloads
  consumed by `assetc`.

The 1950s masters use a 5.5 kHz broadcast rolloff and light pitch instability.
The 1980s masters use coarse digital quantization and gated tails. The early
2000s pair is trimmed to a fast glossy sweep. The modern pair retains wider
bandwidth at 32 kHz. All masters are mono, headroom-limited, and intentionally
short so repeated events remain legible without masking the music.

The Three Stooges excerpt idea remains research-only. No film dialogue is in
the source tree or release; tonal CC0 cues are safer internationally and less
fatiguing when events repeat.
