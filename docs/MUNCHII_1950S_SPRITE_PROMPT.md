# Munchii 1950s Sprite Prompt

Attach the current `assets/raw/sprites/munchii_beagle_sheet.png` as the layout
reference, then use this prompt:

```text
Create a replacement sprite sheet for Munchii, a small beagle runner, in an original 1950s television-cartoon style.

Technical requirements:
- Preserve the reference sheet's exact 2816 x 1536 canvas, frame positions, row arrangement, spacing, and transparent/magenta background treatment.
- Keep the exact animation structure: 12 walking/running frames in the existing walk rows, then 6 jump frames in the final row.
- Every frame must retain the same approximate visual footprint as its reference-frame counterpart so it can be dropped into the existing game without resizing, repositioning, or changing collision alignment.
- Output a clean RGBA PNG sprite sheet only. No labels, guides, borders, UI, texture atlas marks, drop shadows, or background artwork.
- Use 15 or fewer opaque sprite colors plus transparency. Use solid pixel-friendly color regions, not gradients, airbrush shading, or soft antialiasing.
- Keep the beagle silhouette highly readable at approximately 26 pixels tall after downscaling.

Art direction:
- Make Munchii distinctly mid-century: playful 1950s limited-animation energy, expressive rounded eyes, a slightly oversized muzzle and ears, bouncy poses, strong ink-like outer silhouette, and simple hand-painted cel shading.
- This must be a new interpretation of the beagle, not a redraw of the supplied art and not an imitation of any specific studio or artist.
- Use a restrained vintage cel palette: warm cream/tan fur, caramel and chestnut markings, muted teal or dusty turquoise accent, soft tomato-red collar accent, deep charcoal outline, and pale ivory highlights.
- Keep the shading to 2-3 deliberate tones per material. Prioritize large readable shapes over small texture noise.
- The walk cycle should feel jaunty and springy. The jump sequence should read clearly: crouch/launch, rise, peak, fall, landing.
- Maintain consistent proportions, line weight, palette, and lighting across all 18 frames.
- Preserve transparent negative space around the character exactly as in the reference sheet.
```

The sprite generator derives all four fidelity tiers from this sheet. The
18-frame layout and 15-colour ceiling are therefore required for a clean import.
