# Zoomies music plan

Status: superseded soundtrack research. The active four-era selection and
rights record are in `docs/ZOOMIES_DECADE_SOUNDTRACK_PLAN.md` and
`docs/MUSIC_CREDITS.md`. CD-XA remains the active playback architecture.

Date researched: 2026-07-08.

## Goal

Give Zoomies four music states that degrade with the same emotional clarity as
the four visual fidelity states:

1. Full cartoon/color.
2. Blocky pixels.
3. Color text.
4. Black-and-white text.

The music should support short 5-10 minute endless-runner sessions, tolerate
repeat listening, and establish a source palette that later SFX can share.

## Recommendation

Use early ragtime, novelty piano, and 78rpm-era instrumental recordings as the
main identity.

This works for Zoomies because it is fast, playful, public-domain-friendly in
the United States when the recording is old enough, and naturally compatible
with PS1 degradation. The same source family can move from bright novelty piano
to brassy block shapes to scratchy text-mode rhythm to a lonely slow piano
ending without feeling like four unrelated playlists.

Prefer instrumentals. Light vocals would likely fatigue faster in an endless
runner, and vocals also make looping and rights clearance harder.

## Legal baseline

Working assumption: United States distribution. Duke Law's Public Domain Day
2026 page says that on January 1, 2026, sound recordings from 1925 entered the
US public domain, alongside works from 1930. Internet Archive's 2026 public
domain post says the same. Duke also explicitly notes that its discussion is
US-only and other countries differ.

Practical rule for this project:

- Prefer recordings with a source page listing 1925 or earlier.
- If a source is a public-domain composition but the recording is modern, track
  the recording license separately.
- For each final asset, save the source URL, source date, license/PD rationale,
  downloaded source filename, transform commands, and final PS1 asset checksum.
- Before shipping outside the US, do a separate clearance pass.

Research anchors:

- Duke Law, Public Domain Day 2026: https://web.law.duke.edu/cspd/publicdomainday/2026/
- Internet Archive, Public Domain Day 2026: https://blog.archive.org/public-domain-day-2026/
- Internet Archive Great 78 Project: https://great78.archive.org/

## Current engine constraint

Zoomies/pspsps currently has a resident short-SFX path, not a long-music path.

Local references:

- `docs/DESIGN.md`: phase 1 audio is small resident SFX; long music/XA later.
- `docs/MILESTONES.md`: current resident audio budget is 8 voices, 64-byte
  samples, 512-byte resident bank.
- `config/ps1/cd_layout.xml`: the active prototype image stores `ZOOMIES.XA`
  as a mixed CD-XA file in the data track. The earlier CDDA prototype remains
  documented in `docs/ZOOMIES_CDDA_PROTOTYPE.md`.
- `/home/hunter/workspace/jc_reborn/docs/docs/audio/index.html`: PS1 SPU has
  24 voices, 512 KB SPU RAM, 4-bit ADPCM, and can stream via XA-ADPCM sectors
  with double buffering.

Implication: these picks are music targets and source candidates. The approved
prototype path now uses XA so fidelity changes can switch audio channels without
seeking the drive.

Recommended eventual path:

- Prototype with CDDA if we only need whole-song playback and simple track
  changes.
- Prefer XA streaming if fidelity-tier transitions need bar-aligned swaps,
  stingers, shorter loop chunks, or better disc-space control.
- Do not try to fit full-length music in resident SPU RAM. Keep resident audio
  for SFX and short transition stingers.

## Primary four-song arc

| Visual state | Music target | Source candidate | Why it fits | Loop/transition idea |
| --- | --- | --- | --- | --- |
| Full cartoon/color / graphics level 4 | "Solace: A Mexican Serenade" by Scott Joplin | Clean exact audio candidate on Wikimedia Commons: https://commons.wikimedia.org/wiki/File:Solace_-_Scott_Joplin.ogg. Composition/source references: https://imslp.org/wiki/Solace_(Joplin,_Scott) and https://archive.org/details/joplin_ragtime_jop_20_scott_jop | Cleanest approved track. It gives graphics level 4 the least hiss/noise and makes the later degradation legible by contrast. | Use a shorter looped excerpt or start it clean on run start. Keep this tier free of shellac/snow effects. |
| Blocky pixels / graphics level 3 | "Porcupine Rag" by Charles L. Johnson, performed by Prince's Band | Internet Archive 1909 original 78rpm disk: https://archive.org/details/PrincesBand-PorcupineRag | Brassy, chunky, jagged accents. The cleaned transfer has enough old-timey texture for a degraded-but-still-playful tier. | Cut a 60-90 second loop around the clearest marching sections. Add a light controlled snow/surface-noise layer only if it helps sell the transition. |
| Color text / graphics level 2 | "Black and White Rag" by George Botsford | Internet Archive 1913 Edison brass-orchestra recording: https://archive.org/details/78_black-and-white-rag_george-botsford_gbia0087543b | Noisier than "Porcupine Rag" after cleanup, which now supports the inverse-fidelity mapping. | Use a short loop from the cleanest passage. Pair with a stronger intentional snow/shellac layer so the defects read as part of the degradation language. |
| Black-and-white text / graphics level 1 | "Kitten on the Keys" by Zez Confrey | Internet Archive 1921 Edison piano solo: https://archive.org/details/78_kitten-on-the-keys_zez-confrey-zez-confrey_gbia0566187a | The tested transfer is too hissy for the clean tier, but that makes it a strong fit for the lowest graphics-fidelity state. The performance is playful while the surface noise signals collapse. | Use the hiss as part of the tier identity. Optionally add the strongest snow layer here, but do not over-clean this version if the degraded-state read depends on it. |

This set is deliberately not four versions of the same song. It is one musical
world degrading in recording density, brightness, and emotional confidence.

Audition checkpoint, 2026-07-08:

- Current mapping is inverse-fidelity: graphics level 4 has no hiss, and hiss /
  shellac character increases as graphics degrade toward graphics level 1.
- "Solace" is approved as the clean graphics-level-4 track.
- "Porcupine Rag" is acceptable for graphics level 3.
- "Black and White Rag" is rougher than "Porcupine Rag" and is acceptable for
  graphics level 2 if presented as intentionally old-timey/degraded.
- "Kitten on the Keys" is rejected for clean full-color gameplay, but approved
  as a strong graphics-level-1 candidate because the hiss supports the lowest
  fidelity state.
- Add a controlled effects layer for lower tiers: light "snow" or shellac noise
  in blocky pixels, stronger in color text, strongest in black-and-white text if
  the music direction keeps the archival-recording language.

## Track notes

### Kitten on the Keys

Internet Archive metadata lists publication date 1921, performer/writer Zez
Confrey, Edison catalog 50898-L, piano solo, and an MP3 length of about 3:41.

Use the FLAC/source transfer if available, not the derived MP3, for any final
conversion work. The 1921 date makes this a strong US public-domain recording
candidate as of 2026.

Audition result: reject this Internet Archive transfer for the clean/full-color
tier, but keep it for graphics level 1. Even after aggressive FFmpeg
`adeclick`/`afftdn` cleanup and a low-pass pass, it still reads as damaged/noisy
rather than polished. Under the inverse-fidelity mapping, that is useful: it
becomes the most degraded music state.

### Porcupine Rag

Internet Archive metadata lists publication date/year 1909, creator Prince's
Band, and describes the source as an original 78rpm disk. Derived files include
WAV, FLAC, OGG, and MP3; the MP3 is about 2:50.

This is a good middle degradation tier because the brass-band attack can become
blocky without feeling broken.

Audition result: acceptable for a lower-fidelity tier. Preserve enough old
recording texture to support the degradation concept, but add any snow/noise as
a controlled mix layer rather than relying only on the transfer's defects.

### Black and White Rag

Internet Archive metadata lists publication date 1913, creator George Botsford,
Edison catalog 91109, brass orchestra, and runtime about 3:47. The page notes
crackling, popping, and swishing.

Do not over-clean this recording. The noise floor helps sell the lower-fidelity
state, but the loop should avoid the most distracting defects.

Audition result: noisier than "Porcupine Rag" and not suitable for a clean or
high-fidelity tier. It may still work for color-text or black-and-white-text
presentation if the visual/audio language explicitly becomes more old-timey.

### Solace

IMSLP lists "Solace" as first published in 1909 for piano. The Wikimedia Commons
audio file is computer-generated from the public-domain composition/source
material and is listed with MIT licensing for the soundfont/file path. That is
not the same as a historical public-domain sound recording, but it is a cleaner
candidate for a shippable audio source if we keep the required license notice.

The Internet Archive piano-roll collection also includes "Solace" and frames
the set as original piano rolls from 1896-1917. Treat that as a reference until
we record a source audit for the exact file.

## Why not vocals

For Zoomies, vocals are not the first choice:

- A 5-10 minute endless-runner loop will repeat hooks quickly.
- Lyrics draw attention away from jump timing and damage-state changes.
- Vocal recordings add more rights and restoration risk.
- Instrumentals are easier to cut into loopable strain-sized chunks.

If vocals are added later, use them as rare title/menu flavor, not as gameplay
loop material.

## Looping approach

Do not loop whole transfers blindly. Most archival recordings have lead-in,
speed drift, shellac defects, and endings that will click or drag if repeated
raw.

Plan for each tier:

- Pick a 45-90 second excerpt with clear downbeat and cadence points.
- Edit at musical phrase boundaries, not arbitrary timestamps.
- Keep tempo stable enough that repeated play does not feel seasick.
- Make damage transitions bar-aligned when possible.
- Add very short resident stingers later to hide tier changes: piano fall,
  brass hit, record stop, typewriter ding, or dry click.
- Normalize levels across tiers, but let lower tiers lose bandwidth and warmth.

The endless run can exceed the excerpt length; the goal is a loop that feels
like a game texture, not a complete concert recording.

## PS1 storage and format implications

CDDA:

- Simplest mental model: one disc audio track per music tier.
- Good for full-song playback.
- Uses substantial disc space, but four 3-5 minute tracks are still plausible
  on a PS1 CD if game data stays small.
- Harder to do seamless adaptive switching and layered transitions.

XA streaming:

- Better fit for adaptive music and disc-space control.
- More implementation work: sector layout, buffering, stream control, and
  validation on emulator/hardware.
- Lets us store shorter loops and transition chunks as data-like assets.

Resident VAG/SPU:

- Correct for SFX and stingers.
- Wrong for full music tracks because SPU RAM is 512 KB total and current
  pspsps resident audio is intentionally tiny.

Near-term implementation: `scripts/prepare-zoomies-xa.sh` stages equal-duration
excerpts from all four approved/remapped WAVs, encodes each as XA-ADPCM, and
interleaves them into `build-assets/music/xa/ZOOMIES.XA`. Runtime fidelity
changes use `CdlSetfilter` to switch XA channels while the CD drive continues
reading sequentially.

## SFX palette direction

The later SFX set should come from the same era and degrade with the visuals:

- Full cartoon/color: clean piano plinks, glissandos, soft cymbal taps, light
  woodblock, bright bell hits.
- Blocky pixels: banjo mutes, brass stabs, honky-tonk piano attacks, clipped
  percussion, and a light optional shellac/snow bed.
- Color text: typewriter keys, page flips, tick-tock clockwork, narrow-band
  melodic blips, and a stronger controlled snow layer.
- Black-and-white text: dry clicks, muted piano single notes, low record noise,
  tiny paper/terminal ticks.

Avoid modern synth UI sounds unless the whole music direction changes.

## Alternates worth keeping

| Use | Candidate | Source | Note |
| --- | --- | --- | --- |
| Full-color replacement lead | "Scott Joplin's New Rag" by Scott Joplin | Musopen page: https://musopen.org/music/43174-scott-joplins-new-rag/ | Strong candidate for the clean top tier. Musopen lists PDF/MP3 downloads as free and without copyrights; still audit the exact recording/license icon before shipping. Cleaner than a 78rpm transfer and less over-familiar than "Maple Leaf Rag." |
| Full-color replacement alternate | "Peacherine Rag" by Scott Joplin | Musopen page: https://musopen.org/music/43166-peacherine-rag/ | Bright, light ragtime, roughly four minutes, good full-color energy if the specific recording feels crisp enough. |
| Full-color familiar fallback | "Maple Leaf Rag" by Scott Joplin | Musopen page: https://musopen.org/music/43164-maple-leaf-rag/ | Clean and public-domain-friendly, but very recognizable. Use only if the familiarity feels like a feature rather than borrowed nostalgia. |
| Full-color same-composition fallback | "Kitten on the Keys" by Zez Confrey, newly generated/performed from score | IMSLP score page: https://imslp.org/wiki/Kitten_on_the_Keys_(Confrey,_Zez); Levy score page: https://levysheetmusic.mse.jhu.edu/collection/171/053 | Best way to preserve the original "zoomies" idea without shellac noise. Requires creating or commissioning a clean performance/arrangement and preserving that new recording's license/provenance. |
| Color-text alternate | "Dill Pickles Rag" by Charles L. Johnson | 1906 Smithsonian sheet music on Internet Archive: https://archive.org/details/Dillpickles00John | Musically ideal for a quirky text tier. Prefer generating our own arrangement from the public-domain score unless a pre-1926 recording with clean metadata is selected. |
| Literal monochrome alternate | "Black and White Rag" by George Botsford | https://archive.org/details/78_black-and-white-rag_george-botsford_gbia0087543b | If we decide the final tier should stay funny instead of sad, move this to black-and-white text and choose a different color-text rag. |
| Familiar ragtime fallback | "The Entertainer" by Scott Joplin | Public-domain composition; many archive/piano-roll sources exist | Highly recognizable, but that may work against Zoomies because it can feel like borrowed nostalgia instead of its own identity. |
| Full-color alternate | "Nola" by Felix Arndt | Internet Archive has a 1926 Edison recording at https://archive.org/details/78_nola_ernie-anderson-jacob-louis-merkur-felix-arndt_gbia0527153b | Musically strong, but the 1926 recording is not in the US public domain until 2027 under the current date baseline. Do not use that recording for a 2026 build. |

## Current remap recommendation

Keep the original four selected pieces, but remap what they mean:

1. Graphics level 4 / full cartoon-color: "Solace" with no added hiss.
2. Graphics level 3 / blocky pixels: "Porcupine Rag" with light old-record
   texture.
3. Graphics level 2 / color text: "Black and White Rag" with stronger
   old-timey texture.
4. Graphics level 1 / black-and-white text: "Kitten on the Keys" as the most
   hissy/degraded track.

This supersedes the earlier full-color replacement recommendation. Clean
Musopen ragtime candidates remain useful alternates, but are no longer the
primary next step unless the inverse-fidelity mapping fails in play.

## Open questions after the XA prototype

- Does immediate XA channel switching feel good enough, or should changes wait
  for phrase/bar boundaries?
- Is the intended final tier sad, eerie, funny, or lonely? This plan chooses
  lonely/bittersweet.
- Do we want archival transfer noise as a feature, or do we want clean new
  arrangements that merely reference the 78rpm era?
- Should the four XA variants eventually be edited to exact musical loop points
  instead of the current fixed-length excerpt loop?
- Will the game ship only in the United States, or do we need international
  public-domain clearance from the start?
