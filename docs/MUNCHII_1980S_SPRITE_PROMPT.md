# Munchii 1980s Sprite Prompt

Attach the current `assets/raw/sprites/munchii_beagle_sheet.png` as the layout
reference, then use this prompt:

```text
Create a replacement sprite sheet for Munchii, a small beagle runner, in an original 1980s Saturday-morning television-cartoon style.

Technical requirements:
- Preserve the reference sheet's exact 2816 x 1536 canvas, frame positions, row arrangement, spacing, and transparent/magenta background treatment.
- Keep the exact animation structure: 12 walking/running frames in the existing walk rows, then 6 jump frames in the final row.
- Every frame must retain the same approximate visual footprint as its reference-frame counterpart so it can be dropped into the existing game without resizing, repositioning, or changing collision alignment.
- Output a clean RGBA PNG sprite sheet only. No labels, guides, borders, UI, texture atlas marks, drop shadows, or background artwork.
- Use 15 or fewer opaque sprite colors plus transparency. Use solid pixel-friendly color regions, not gradients, airbrush shading, or soft antialiasing.
- Keep the beagle silhouette highly readable at approximately 26 pixels tall after downscaling.

Art direction:
- Make Munchii distinctly 1980s: confident Saturday-morning-cartoon energy, bold readable shapes, a lively forward-running pose, expressive eyebrows and eyes, compact angular ears, and clean dark ink-like outlines.
- This must be a new interpretation of the beagle, not a redraw of the supplied art and not an imitation of any specific studio or artist.
- Use a faded CRT-friendly palette: cool slate-blue and blue-gray fur shadows, warm tan and cream fur, dusty violet accent shadows, a restrained coral-red collar accent, pale peach highlights, and deep navy-charcoal outlines.
- Keep the palette bright enough to read on a dark blue CRT scene, but slightly desaturated rather than neon. Prefer 2-3 intentional cel-shading tones per material.
- The walk cycle should feel quick, optimistic, and rhythmic. The jump sequence should read clearly: crouch/launch, rise, peak, fall, landing.
- Maintain consistent proportions, line weight, palette, and lighting across all 18 frames.
- Preserve transparent negative space around the character exactly as in the reference sheet.
```

The sprite generator derives all four fidelity tiers from this sheet. The
18-frame layout and 15-colour ceiling are therefore required for a clean import.
