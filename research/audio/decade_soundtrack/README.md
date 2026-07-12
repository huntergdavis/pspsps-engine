# Zoomies soundtrack research archive

This archive preserves the unmodified files auditioned for Zoomies' four visual
eras. The binary sources are stored with Git LFS; `SOURCES.tsv` records their
identity, provenance, license, duration, and SHA-256 digest.

## Approved soundtrack

| Level | Visual era | Track | Artist | License |
| --- | --- | --- | --- | --- |
| 1 | 1950s monochrome television | Malt Shop Bop | Kevin MacLeod | CC BY 4.0 |
| 2 | 1980s color CRT | Cyber Runner | ansimuz | CC0 1.0 |
| 3 | Early-2000s LCD | Shiny Tech | Kevin MacLeod | CC BY 4.0 |
| 4 | Modern real world | Jump, Slide, Race! | Umplix | CC BY 4.0 |

The approved source files remain immutable here. Runtime masters are generated
by `scripts/prepare-zoomies-masters.sh`; level matching, loop arrangement,
resampling, and PlayStation XA encoding never overwrite the downloads.

## Layout

- `sources/`: exact downloaded candidates plus the original Cyber Runner ZIP
  and its lossless WAV member.
- `playlists/`: the original audition ordering.
- `SOURCES.tsv`: machine-readable provenance and hashes.
- `ATTRIBUTION.md`: human-readable artist, license, and source links.

These files are research inputs, not blanket rights clearance. Before a public
commercial release, retain creator confirmation that each shipped master is
creator-owned, contains no uncleared samples, and is not registered in a way
that will create third-party Content ID claims.
