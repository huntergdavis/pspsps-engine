# Music credits and rights notes

Zoomies uses four independently licensed songs as synchronized PlayStation XA
channels. The original downloads and broader audition research are preserved in
[`research/audio/decade_soundtrack`](../research/audio/decade_soundtrack/README.md).

All four shipping masters preserve the complete source song at least once in
each 256-second cycle. No track is pitch-shifted, time-stretched, compressed, or
limited. The build applies static loudness gain, removes subsonic DC content,
resamples to 37,800 Hz stereo, arranges an authored loop extension where needed,
and encodes the result as 8-bit PlayStation XA ADPCM. These are modifications
under CC BY 4.0.

## Graphics level 1: Malt Shop Bop

- Track and artist: **Malt Shop Bop**, Kevin MacLeod.
- Official source: [Incompetech track page](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100496), ISRC `USUAN1100496`.
- License: [Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).
- Required attribution: `"Malt Shop Bop" Kevin MacLeod (incompetech.com)`.
- Original SHA-256: `532a02e4d534ca26dc8444d7535da6ce602357efd461660984c9e1b1086ee0b9`.
- Zoomies adaptation: complete 166.087-second song followed by a bar-aligned
  loop bed; static gain, 20 Hz high-pass, resampling, dithering, and XA encoding.

## Graphics level 2: Cyber Runner

- Track and artist: **Cyber Runner**, ansimuz.
- Official source: [OpenGameArt source page](https://opengameart.org/content/cyber-runner-music); the lossless WAV comes from its original attached ZIP.
- License: [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).
- The uploader lists `By Ansimuz` as optional attribution; Zoomies keeps that
  courtesy credit.
- Original WAV SHA-256: `edd41877a1b3a4fd4f4afbc1b6d9ad483b210178ec52d2c533b6d0969efe9d3a`.
- Zoomies adaptation: complete 98-second song followed by a bar-aligned loop
  bed; static gain, 20 Hz high-pass, resampling, dithering, and XA encoding.

## Graphics level 3: Shiny Tech

- Track and artist: **Shiny Tech**, Kevin MacLeod.
- Official source: [Incompetech track page](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100078), ISRC `USUAN1100078`.
- License: [Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).
- Required attribution: `"Shiny Tech" Kevin MacLeod (incompetech.com)`.
- Original SHA-256: `1889779e953b392ae07c57219066e2a14407e796eaa5a167da5cea6fc622d357`.
- Zoomies adaptation: complete 222.668-second song followed by a bar-aligned
  loop bed; static gain, 20 Hz high-pass, resampling, dithering, and XA encoding.

## Graphics level 4: Jump, Slide, Race!

- Track and artist: **Jump, Slide, Race!**, Umplix.
- Official source: [OpenGameArt source page](https://opengameart.org/content/jump-slide-race).
- License: [Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).
- The uploader states that crediting the username `Umplix` is suitable.
- Original SHA-256: `fe9e3bccd65a33f220d53a19016bffb831922facf66ad6e0004dd8b4ab23a581`.
- Zoomies adaptation: four complete repetitions of the uploader's native
  64-second loop; static gain, 20 Hz high-pass, resampling, dithering, and XA
  encoding.

## Build verification

`config/ps1/zoomies_soundtrack_sources.sha256` authenticates the four original
inputs. `config/ps1/zoomies_xa_sources.sha256` authenticates the derived PCM
masters. The build manifest records post-master and encoded hashes, and the XA
validator deinterleaves and decodes all four shipping channels to verify their
duration, cadence, loudness, peak level, channel mapping, and loop boundary.

These notes document provenance and attribution; they are not legal advice.
