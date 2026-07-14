# Power-Up Treat and Power-Down Hazard Art Prompts

These prompts create two consistent gameplay objects in all four graphical
fidelity levels:

- Power-up: a tasty bone-shaped dog biscuit.
- Power-down: a red spiky rubber dog toy with rounded, harmless-looking nubs.

The object identity and silhouette must remain consistent across all four
levels. Only the rendering language changes with the era.

## Delivery Contract

Generate eight separate files:

```text
treat_1950s.png
treat_1980s.png
treat_2000s.png
treat_modern.png
prickle_1950s.png
prickle_1980s.png
prickle_2000s.png
prickle_modern.png
```

Every file must follow these rules:

- 1024 x 1024 RGBA PNG.
- One centered object only.
- Truly transparent background: alpha must be zero outside the object.
- Do not draw or bake a checkerboard transparency pattern.
- If true transparency is impossible, use perfectly flat `#FF00FF` and never
  use that exact color inside the object.
- Hard, clean silhouette with no soft outer alpha, glow, fog, or motion blur.
- Keep the entire object inside a 12% safe border.
- Fill most of the usable canvas so downscaling does not waste resolution.
- Three-quarter front view with the object wider than it is tall.
- No text, letters, numbers, character, hands, packaging, scenery, frame,
  watermark, logo, or cast shadow outside the silhouette.
- The silhouette must remain unmistakable at approximately 20 x 16 pixels.
- The power-up and power-down silhouettes must never be confused with one
  another.

## Power-Up: Level 1, 1950s Broadcast

```text
Create one isolated bone-shaped dog biscuit power-up for a video game in an original 1950s black-and-white television-cartoon style.

Show a single tasty baked dog biscuit in a simple horizontal bone silhouette, viewed from a slight three-quarter angle. Make it plump, friendly, and immediately recognizable. Use hand-inked contour lines, a slightly imperfect mid-century animation shape, one bold interior highlight, a compact underside shadow contained inside the silhouette, and two or three tiny baked crumb marks. The biscuit should feel rewarding and delicious even without color.

Use only ivory white, warm television gray, charcoal gray, and black. Use hard opaque regions with slight hand-drawn registration wobble. Prioritize the outer silhouette over small detail so the biscuit reads clearly at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the biscuit.
- Do not render a checkerboard background.
- 4 or fewer opaque colors plus transparency.
- Hard edges only. No gradient, blur, glow, fog, or soft shadow.
- Keep the biscuit inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- Original period-inspired artwork, not an imitation of a specific studio or artist.
```

## Power-Up: Level 2, 1980s Broadcast

```text
Create one isolated bone-shaped dog biscuit power-up for a video game in an original 1980s Saturday-morning-cartoon and arcade-broadcast style.

Show a single tasty baked dog biscuit in the same simple horizontal bone silhouette and slight three-quarter view used across the full asset set. Make it chunky, upbeat, and highly readable. Use a deep navy cartoon outline, warm golden biscuit colors, coral-brown baked edges, a hard pale-yellow highlight, a short offset cel shadow contained inside the silhouette, and a few deliberate crumb dimples. Add a very small cyan registration accent along one edge to suggest an old CRT, but do not add floating effects around the object.

Use solid cel-shaded regions and a slightly softened broadcast palette. It should feel like a collectible from a colorful 1980s animated TV game, not modern neon cyberpunk. Prioritize the silhouette so it reads at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the biscuit.
- Do not render a checkerboard background.
- 12 or fewer opaque colors plus transparency.
- Hard cel-shaded edges. No smooth gradient, blur, glow, fog, or transparent shadow.
- Keep the biscuit inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- Original period-inspired artwork, not an imitation of a specific show, game, studio, or artist.
```

## Power-Up: Level 3, Early-2000s Digital

```text
Create one isolated bone-shaped dog biscuit power-up for a video game in an original early-2000s digital-cartoon and console-game style.

Show a single tasty baked dog biscuit in the same simple horizontal bone silhouette and slight three-quarter view used across the full asset set. Make it polished, chunky, and sticker-like. Use a dark cobalt outline, layered hard-edged golden and orange color bands, a crisp cream highlight, a compact navy drop edge contained inside the silhouette, and a few square pixel-friendly crumb marks. Add one restrained lime or cyan edge accent that feels like a Y2K game pickup, but keep every accent attached to the biscuit.

Simulate glossy dimensional shading only with distinct solid color bands. The result should feel like a desirable early-2000s console collectible. Prioritize a clean silhouette and strong color grouping at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the biscuit.
- Do not render a checkerboard background.
- 15 or fewer opaque colors plus transparency.
- Hard pixel-friendly edges. No smooth gradient, bloom, blur, glow, fog, or soft alpha.
- Keep the biscuit inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- Original period-inspired artwork, not an imitation of a specific game, studio, or artist.
```

## Power-Up: Level 4, Modern Real World

```text
Create one isolated hyper-realistic bone-shaped dog biscuit power-up for a modern high-fidelity video game.

Show a single real baked dog biscuit in the same simple horizontal bone silhouette and slight three-quarter view used across the full asset set. It should look physically edible and freshly baked, with a warm golden-brown surface, darker toasted edges, subtle pressed grain, two or three tiny crumb pits, and a strong clean highlight that reveals its thickness. Keep the outer contour compact and highly readable. Use controlled hard color regions and sparse dithering to preserve realistic material detail within a small game palette.

The biscuit must look like a real object, not a cartoon icon, while remaining unmistakable at 20 x 16 pixels. Do not add loose crumbs outside the silhouette because isolated specks become visual noise in game.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the biscuit.
- Do not render a checkerboard background.
- No more than 15 dominant opaque colors plus transparency.
- Hard outer silhouette. No soft outer alpha, depth-of-field blur, glow, fog, or external shadow.
- Keep the biscuit inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- Original contemporary artwork with no brand or artist imitation.
```

## Power-Down: Level 1, 1950s Broadcast

```text
Create one isolated spiky rubber dog-toy hazard for a video game in an original 1950s black-and-white television-cartoon style.

Show a single squat rubber ball with six to eight large rounded triangular nubs. The object is a playful tripping hazard, not a weapon: every point must look soft, molded, and safe. Use a wide low silhouette, a slight three-quarter view, hand-inked contour lines, an irregular mid-century animation shape, one bold interior highlight, and a compact underside shadow contained inside the silhouette. Make it mischievous and clearly undesirable to touch without making it frightening.

Use only ivory white, warm television gray, charcoal gray, and black. Use hard opaque regions with slight hand-drawn registration wobble. The spiky silhouette must remain distinct from the smooth bone biscuit at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the toy.
- Do not render a checkerboard background.
- 4 or fewer opaque colors plus transparency.
- Hard edges only. No gradient, blur, glow, fog, or soft shadow.
- Keep the toy inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- No sharp metal spike, blood, injury, weapon imagery, or frightening expression.
- Original period-inspired artwork, not an imitation of a specific studio or artist.
```

## Power-Down: Level 2, 1980s Broadcast

```text
Create one isolated spiky rubber dog-toy hazard for a video game in an original 1980s Saturday-morning-cartoon and arcade-broadcast style.

Show a single squat red rubber ball with six to eight large rounded triangular nubs in the same wide three-quarter silhouette used across the full asset set. The object is a playful tripping hazard, not a weapon. Use a deep navy outline, faded cherry-red and dusty magenta cel shading, a coral highlight, a hard purple underside shadow contained inside the silhouette, and one small cyan CRT registration accent along an edge. Make it energetic, mischievous, and clearly hazardous while remaining friendly and toy-like.

Use solid cel-shaded regions and a slightly faded broadcast palette. Keep the red spiky silhouette unmistakable and visually separate from the golden bone biscuit at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the toy.
- Do not render a checkerboard background.
- 12 or fewer opaque colors plus transparency.
- Hard cel-shaded edges. No smooth gradient, blur, glow, fog, or transparent shadow.
- Keep the toy inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- No sharp metal spike, blood, injury, weapon imagery, or frightening expression.
- Original period-inspired artwork, not an imitation of a specific show, game, studio, or artist.
```

## Power-Down: Level 3, Early-2000s Digital

```text
Create one isolated spiky rubber dog-toy hazard for a video game in an original early-2000s digital-cartoon and console-game style.

Show a single squat red rubber ball with six to eight large rounded triangular nubs in the same wide three-quarter silhouette used across the full asset set. The object is a playful tripping hazard, not a weapon. Use a dark cobalt outline, hard-edged cherry-red, coral, and magenta shading bands, a crisp white highlight, a compact navy underside edge contained inside the silhouette, and one restrained cyan data-edge accent attached to the toy. Make it glossy, chunky, and sticker-like without adding floating glitch debris.

Simulate dimensional gloss only with distinct solid color bands. The result should resemble a mischievous early-2000s console hazard. Its jagged toy silhouette must remain distinct from the smooth bone biscuit at 20 x 16 pixels.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the toy.
- Do not render a checkerboard background.
- 15 or fewer opaque colors plus transparency.
- Hard pixel-friendly edges. No smooth gradient, bloom, blur, glow, fog, or soft alpha.
- Keep the toy inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- No sharp metal spike, blood, injury, weapon imagery, or frightening expression.
- Original period-inspired artwork, not an imitation of a specific game, studio, or artist.
```

## Power-Down: Level 4, Modern Real World

```text
Create one isolated hyper-realistic red spiky rubber dog-toy hazard for a modern high-fidelity video game.

Show a single real molded rubber ball with six to eight large rounded triangular nubs in the same squat, wide three-quarter silhouette used across the full asset set. It is a playful object that Munchii can trip over, not a weapon. Use realistic cherry-red rubber, slightly darker seams, subtle molded texture, small scuffs, firm specular highlights, and natural thickness. Every nub must look soft and rounded. Use controlled hard color regions and sparse dithering to preserve realistic material detail within a small game palette.

The toy must look physically real while remaining friendly, readable, and clearly different from the golden bone biscuit at 20 x 16 pixels. Do not add loose particles or an external cast shadow.

Technical requirements:
- 1024 x 1024 RGBA PNG.
- Truly transparent background with alpha zero outside the toy.
- Do not render a checkerboard background.
- No more than 15 dominant opaque colors plus transparency.
- Hard outer silhouette. No soft outer alpha, depth-of-field blur, glow, fog, or external shadow.
- Keep the toy inside a 12% safe border and fill most of the remaining canvas.
- One object only. No text, face, character, packaging, scenery, frame, logo, or watermark.
- No sharp metal spike, blood, injury, weapon imagery, or frightening expression.
- Original contemporary artwork with no brand or artist imitation.
```
