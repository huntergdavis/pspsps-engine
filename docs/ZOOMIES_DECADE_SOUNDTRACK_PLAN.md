# Zoomies decade soundtrack plan

Status: candidate research and local auditions only. No runtime music mapping has
been changed by this document.

## Direction

The four health/fidelity levels should have four unmistakable musical eras:

| Level | Visual era | Music direction |
| --- | --- | --- |
| 1 | 1950s monochrome television | Up-tempo malt-shop rock and roll / rockabilly |
| 2 | 1980s color CRT | Synthwave, DX7-style synths, gated/electronic drums |
| 3 | Early-2000s LCD | Bright tracker/chiptune/electronica with a game-console feel |
| 4 | Modern real world | Full-band or cinematic modern chase music |

The current ragtime set remains a strong match for the monochrome presentation,
but it does not distinguish the later decades. Actual commercial recordings
from the 1950s, 1980s, or 2000s should not be treated as public domain.

## Rights rule

The composition and its recorded performance/master are separate works. The
[U.S. Copyright Office](https://www.copyright.gov/register/pa-sr.html) explicitly
distinguishes them. Clearing an old composition does not clear a newer
recording of it.

For this project, use one of these paths, in order of preference:

1. Original tracks commissioned under a written worldwide assignment covering
   both composition and master, with no uncleared samples or Content ID claims.
2. Creator-owned CC0 tracks, with the source page and file hash archived.
3. CC BY 4.0 tracks, with attribution and modification notices shipped in the
   game/release.
4. A confirmed public-domain composition with a newly owned or clearly licensed
   recording.

Avoid NC, ND, vague "no copyright" uploads, and preferably SA licenses. U.S.
pre-1923 recording rules do not establish worldwide public-domain status; the
[Copyright Office term guidance](https://www.copyright.gov/music-modernization/pre1972-soundrecordings/)
is a U.S. baseline only.

## Downloaded candidates

All files below were downloaded to `scratch/decade_music_candidates/` on
2026-07-11 and measured with `ffprobe`.

### Level 1 - 1950s

**Recommended audition: Malt Shop Bop - Kevin MacLeod**

- Source: [official Incompetech track page](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100496)
- License: CC BY 4.0; attribution is required.
- Duration: 166.087 seconds; 44.1 kHz stereo MP3.
- SHA-256: `532a02e4d534ca26dc8444d7535da6ce602357efd461660984c9e1b1086ee0b9`
- Local file: `level1_malt_shop_bop.mp3`
- Fit: the complete track fits inside 168 seconds with 1.913 seconds left for
  a deliberate tail/gap before the stream loops.

This is a licensed modern composition written in a 1950s style, not a
public-domain 1950s recording. That is legally cleaner than using an actual
commercial record from the decade.

### Level 2 - 1980s

**Recommended CC0 audition: Cyber Runner - Ansimuz**

- Source: [OpenGameArt source page](https://opengameart.org/content/cyber-runner-music)
- License: CC0; the page lists `By Ansimuz` as optional credit.
- Duration: 98.000 seconds; 48 kHz stereo Ogg Vorbis.
- SHA-256: `2cf1ceb63bdcd989b8a2242d518d00140ef6678b9098cbeb5d2db32bf2c33bc0`
- Local file: `level2_cyber_runner_cc0.ogg`
- Fit: complete song fits, but requires a designed loop extension to reach the
  common XA boundary without a partial second play.

**CC0 alternate: Puzzling - Ruskerdax**

- Source: [OpenGameArt source page](https://opengameart.org/content/puzzling)
- License: CC0. The author identifies the DX7 and TR-909 as the only two
  instruments, making the 1980s vocabulary explicit.
- Duration: 119.931 seconds; SHA-256:
  `30e0b3fb95445181250ae9a5c1a6932cb49cbfffaa6d8f06d7360fe88b601f98`.
- Local file: `level2_puzzling_cc0.mp3`.

**Stronger action alternate: Eighties Action - Kevin MacLeod**

- Source: [official Incompetech track page](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100243)
- License: CC BY 4.0; attribution is required.
- Duration: 170.971 seconds; SHA-256:
  `ae418a7f7e1b4ed77b0b3edb9ae416b34936777fd262e4c30cfe7483a8da45dd`.
- Local file: `level2_eighties_action.mp3`.
- Fit: it is 2.971 seconds longer than the current window. Preserve the whole
  song by raising the common duration to at least 171 seconds; do not compress
  or silently truncate it.

### Level 3 - early 2000s

**Recommended audition: Elevate - Fupi**

- Source: [OpenGameArt source page](https://opengameart.org/content/elevate-instrument-tracks)
- License: CC0.
- Duration: 161.379 seconds; 44.1 kHz stereo Ogg Vorbis.
- SHA-256: `43eb131310a1a3def7186d5519406312b46113235376e5cd9bdb31558f4843c0`.
- Local file: `level3_elevate_cc0.ogg`.
- Fit: complete song fits. The source page also supplies authored loops, stems,
  MIDI, and the LMMS project material needed to extend it cleanly to 168
  seconds.

**Alternate: Shiny Tech - Kevin MacLeod**

- Source: [official Incompetech track page](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100078)
- License: CC BY 4.0; attribution is required.
- Duration: 222.668 seconds; SHA-256:
  `1889779e953b392ae07c57219066e2a14407e796eaa5a167da5cea6fc622d357`.
- Local file: `level3_shiny_tech.mp3`.
- Fit: not compatible with 168 seconds without losing 54.668 seconds. Only use
  it if the common stream is extended past 223 seconds.

### Level 4 - modern real world

**Recommended CC0 audition: Rock Theme 3 - Umplix**

- Source: [OpenGameArt source page](https://opengameart.org/content/rock-theme-3)
- License: CC0; credit is not required, but courtesy credit should be kept.
- Duration: 69.120 seconds; 44.1 kHz stereo 24-bit WAV.
- SHA-256: `005ebd0dcd92fbc80f74b9f1bfbcd7117cd77e6a4701682cc06fa269980d8959`.
- Local file: `level4_rock_theme_3_cc0.wav`.
- Fit: the source includes a separate authored loop and MIDI. Use the full song
  once, then extend its authored loop to the common XA boundary.

**Cinematic alternate: Simulacra - Scott Buckley**

- Source: [official Scott Buckley page](https://www.scottbuckley.com.au/library/simulacra/)
- License: CC BY 4.0 with the creator's specified attribution.
- Duration: 234.308 seconds; SHA-256:
  `f65439c7685594e63a9e1d586dc9487b5ac231b3e210e0f5c39c7ee7ddd1a794`.
- Local file: `level4_simulacra.mp3`.
- Fit: its rooftop-chase brief is extremely close to Zoomies, but the common
  stream must be at least 235 seconds to preserve the whole song.

## Recommended first audition set

1. Level 1: `Malt Shop Bop`
2. Level 2: `Cyber Runner`
3. Level 3: `Elevate`
4. Level 4: `Rock Theme 3`

This set has one CC BY 4.0 track and three CC0 tracks. Every complete song fits
inside the current 168-second channel duration. It is the lowest-risk set for a
fast in-game audition, but it is not approved until all four have been heard
against gameplay.

## XA arrangement requirement

The current encoder uses `-stream_loop -1 -t 168`. For a song shorter than 168
seconds, that starts a second play and then cuts it at the common stream end.
That is not an acceptable final arrangement and can make the soundtrack feel
broken even when channel switching itself is correct.

For each approved song:

1. Preserve the complete song contiguously at least once.
2. Build an exact common-duration master using an authored loop section, tail,
   or intentional short gap. Never end on a partial replay.
3. Make sample 0 and the final sample a deliberate seamless boundary.
4. Loudness-match the four masters without using tempo as a loudness tool.
5. Encode all four with identical sample rate, sector count, and XA layout.
6. Keep switching instant by changing only the XA channel filter; do not seek,
   restart, or change playback rate on a fidelity transition.
7. Independently audit the health-to-fidelity mapping and the full-health edge
   case before calling the audio fix complete.

If none of these tracks survives gameplay audition, commission four original
168-second seamless arrangements. That is the cleanest way to guarantee four
distinct eras, full-song playback, exact loop boundaries, and worldwide rights.

## Approval sequence

1. Audition the local candidates outside the game.
2. Pick one track per level.
3. Archive the exact source page/license and contact each CC0 uploader to
   confirm ownership/no uncleared samples before shipping.
4. Produce exact-duration lossless masters and update source hashes.
5. Replace the XA mapping in one isolated audio commit.
6. Test live fidelity changes, staying in each tier through at least one full
   stream loop.
