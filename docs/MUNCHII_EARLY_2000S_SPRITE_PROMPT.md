# Munchii Early 2000s Sprite Prompt

Attach the current `assets/raw/sprites/munchii_beagle_sheet.png` as the layout
reference, then use this prompt:

```text
Create a replacement sprite sheet for Munchii, a small beagle runner, in an original early-2000s digital television-cartoon and console-game style.

Technical requirements:
- Preserve the reference sheet's exact 2816 x 1536 canvas, frame positions, row arrangement, spacing, and transparent/magenta background treatment.
- Keep the exact animation structure: 12 walking/running frames in the existing walk rows, then 6 jump frames in the final row.
- Every frame must retain the same approximate visual footprint as its reference-frame counterpart so it can be dropped into the existing game without resizing, repositioning, or changing collision alignment.
- Output a clean RGBA PNG sprite sheet only. No labels, guides, borders, UI, texture atlas marks, drop shadows, or background artwork.
- Use 15 or fewer opaque sprite colors plus transparency. Use solid pixel-friendly color regions, not gradients, airbrush shading, or soft antialiasing.
- Keep the beagle silhouette highly readable at approximately 26 pixels tall after downscaling.

Art direction:
- Make Munchii distinctly early-2000s: polished 2D game-character energy, smoother and more confident shapes than the 1950s or 1980s versions, energetic forward motion, expressive large eyes, clean swept-back ears, and a bold dark navy outline.
- This must be a new interpretation of the beagle, not a redraw of the supplied art and not an imitation of any specific studio, game, or artist.
- Use a crisp digital palette: honey-gold and warm tan fur, cream muzzle and paws, chestnut markings, cool cobalt-blue shadow accents, a bright cyan collar/tag accent, pale peach highlights, and deep navy-charcoal outlines.
- Keep the colour punchier and cleaner than the faded 1980s CRT version, but avoid neon overload. Use 2-3 deliberate cel-shading tones per material and avoid texture noise.
- The walk cycle should feel fast, upbeat, and game-ready. The jump sequence should read clearly: crouch/launch, rise, peak, fall, landing.
- Maintain consistent proportions, line weight, palette, and lighting across all 18 frames.
- Preserve transparent negative space around the character exactly as in the reference sheet.
```

The current engine derives every fidelity tier from one source sheet. This
prompt is for a future Level 3-specific source sheet; integrating it should not
replace the approved Level 1 and Level 2 character sheets.
