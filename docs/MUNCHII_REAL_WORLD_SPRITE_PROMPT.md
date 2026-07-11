# Munchii Real-World Sprite Prompt

Attach the current `assets/raw/sprites/munchii_beagle_sheet.png` as the layout
reference, then use this prompt:

```text
Create a replacement sprite sheet for Munchii, a small beagle runner, as a naturalistic real-world beagle rendered for a high-fidelity 2D game sprite.

Technical requirements:
- Preserve the reference sheet's exact 2816 x 1536 canvas, frame positions, row arrangement, spacing, and transparent/magenta background treatment.
- Keep the exact animation structure: 12 walking/running frames in the existing walk rows, then 6 jump frames in the final row.
- Every frame must retain the same approximate visual footprint as its reference-frame counterpart so it can be dropped into the existing game without resizing, repositioning, or changing collision alignment.
- Output a clean RGBA PNG sprite sheet only. No labels, guides, borders, UI, texture atlas marks, drop shadows, or background artwork.
- Use 15 or fewer opaque sprite colors plus transparency. Use deliberate pixel clusters and controlled, sparse dithering where it helps fur and form; do not use smooth gradients, soft antialiasing, or photographic background effects.
- Keep the beagle silhouette highly readable at approximately 26 pixels tall after downscaling.

Art direction:
- Munchii should look like a believable, healthy real beagle: accurate compact beagle proportions, a broad but gentle muzzle, natural floppy ears, alert dark brown eyes, a white-tipped tail, white chest and paws, and classic warm tan/chestnut/white coat markings.
- Aim for naturalistic anatomy, weight, and motion rather than cartoon exaggeration. The result should feel like the highest-fidelity "real world" version of the same character.
- Use a realistic but game-readable palette: warm tawny coat, rich chestnut saddle and ear markings, cream-white muzzle/chest/paws, muted pink-brown nose and inner-ear details, soft cool-gray shadow accents, tiny warm eye highlights, and a deep brown-black outline reserved for key separations.
- Convey short fur through clustered highlight and shadow shapes, not noisy texture. Keep 2-3 carefully chosen tones per material so the form survives the 15-colour limit.
- The walk cycle should show believable canine gait and weight transfer. The jump sequence should read clearly: crouch/launch, rise, peak, fall, landing.
- Maintain consistent proportions, lighting direction, coat markings, and palette across all 18 frames.
- Preserve transparent negative space around the character exactly as in the reference sheet.
```

The current engine derives every fidelity tier from one source sheet. This
prompt is for a future Level 4-specific source sheet; integrating it should not
replace the approved Level 1, Level 2, or Level 3 character sheets.
