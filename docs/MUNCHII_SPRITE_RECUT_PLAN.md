# Munchii sprite recut audit

Status: **recommended, not started**. The current sheets remain the approved
runtime art until replacement frames pass visual review in all four eras.

## Verdict

Munchii should be recut, especially in the 1950s, 1980s, and early-2000s
styles. This is a source-conversion problem rather than a PS1 renderer problem:
the renderer draws the generated run data at exact integer pixels.

The current pipeline starts with 2816x1536 sheets (2760x1504 for the modern
sheet), isolates poses that are roughly hundreds of pixels tall, and scales
them to a 26-pixel walk height with Lanczos. It then builds a new 15-color
median-cut palette from every resized frame. At that scale, antialiased source
edges and shaded gradients become fragmented one-pixel color changes instead
of intentional pixel clusters. Whole-display emulator smoothing can add a
second layer of blur, but it is not the primary source of the noisy pixels.

The extraction audit also found source-risk cases: several jump poses touch the
sheet canvas, and some source frames contain edge or ghost artifacts. A better
downsampler cannot reconstruct pixels that were already clipped or contaminated
in the high-resolution sheet.

## Replacement pipeline

1. Approve one fixed RGB555 palette per era, with index 0 reserved for binary
   transparency. Do not derive a different palette from whatever colors happen
   to survive a resize.
2. Extract complete connected poses with a review margin. Treat any selected
   frame touching a source edge as an error, not a warning.
3. Remove the key background before reduction, then downsample coverage with an
   area/majority rule. Map covered pixels to the fixed era palette without
   interpolation-created colors.
4. Hand-clean the final 1x frames. The reviewed 1x PNGs become authoritative;
   runtime RLE is encoded from them verbatim and never resizes them again.
5. Keep anchors and collision bounds independent from visible frame dimensions
   so cleanup cannot change gameplay geometry.
6. Generate a nearest-neighbor contact sheet and animated flipbook for every
   walk and jump cycle. Review silhouette, rear-leg motion, nose/head clearance,
   foot contact, and outline behavior.

## Acceptance gates

- Six distinct walk and six distinct jump frames in every era.
- No opaque pixel touches a frame edge without an explicit signed-off waiver.
- No source-background color survives in an opaque pixel.
- Every opaque output color belongs to that era's fixed RGB555 palette.
- Binary alpha only; no semitransparent fringe.
- Stable ground and horizontal anchors across the gait.
- Rear legs show a readable contact, passing, and reach phase.
- White and rainbow outlines remain a one-pixel exterior ring with no holes.
- Contact sheets and flipbooks are retained as build artifacts.
- Host tests, PS1 build, and a manual browser/DuckStation review all pass.

## Pipeline repairs to include

- `scripts/build-all.sh` currently writes the Munchii preview before
  `scripts/build-assets.sh` clears `build-assets/`, so the preview is deleted.
- `scripts/run_practice.sh` rebuilds packed assets but does not regenerate the
  Munchii header, so a changed sheet can appear stale in a practice build.
- Add a generator `--check` mode that compares reviewed 1x inputs, generated
  header data, anchors, and preview hashes without modifying the tree.

## Scope warning

Do not combine this recut with new poses, altered collision, or different
physics by era. Clipped limbs and source ghosts require manual repair or a new
source frame; they should not be hidden with looser cropping or blur.
