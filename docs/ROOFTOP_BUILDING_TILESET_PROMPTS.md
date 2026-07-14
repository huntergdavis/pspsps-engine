# Rooftop Building Tileset Prompts

These prompts replace the simple foreground roof line and solid building body
with modular architecture for all four graphical fidelity levels.

The deliverables are tileset sprite sheets, not single building paintings. The
game combines the tiles into buildings of different widths and heights while
preserving gaps, jumps, and the existing collision geometry.

## Era Mapping

| Graphics level | Architectural and rendering direction |
|---|---|
| 1 | 1950s black-and-white broadcast city |
| 2 | Bright 1980s cartoon city |
| 3 | Early-2000s realistic cartoon city |
| 4 | Contemporary photorealistic city |

## Shared Sheet Contract

Generate four separate files:

```text
rooftops_1950s.png
rooftops_1980s.png
rooftops_2000s.png
rooftops_modern.png
```

Every file uses this exact structure:

- 2048 x 1024 RGBA PNG.
- 4 columns by 2 rows.
- Exactly 8 cells.
- Every cell is exactly 512 x 512 pixels.
- No gutters, padding, borders, labels, guide lines, or spacing between cells.
- Strict side-on orthographic game view with no perspective or vanishing point.
- Every cell is designed to become one 16 x 16 PlayStation tile.
- Large shapes and strong value grouping that survive reduction to 16 x 16.
- The top edge of every roof cell is the exact walkable roof height.
- Do not place antennas, signs, vents, or other objects above that top edge.
- Center tiles must join seamlessly on their left and right edges.
- Facade tiles must also repeat seamlessly from top to bottom so buildings can
  extend below the screen.
- The complete sheet must be filled with artwork. Do not render sky, scenery,
  a checkerboard transparency pattern, a presentation background, or shadows
  outside the tile cells.
- No text, letters, numbers, logos, watermarks, people, animals, or vehicles.

## Exact Cell Layout

```text
Column:       1                  2                  3                  4
Top row:      LEFT ROOF EDGE     ROOF CENTER A      ROOF CENTER B      RIGHT ROOF EDGE
Bottom row:   FACADE A           WINDOW BAY         SERVICE BAY        FACADE B
```

Cell behavior:

1. `LEFT ROOF EDGE`: visible outside wall edge on the left; seamless connection
   to roof-center tiles on the right.
2. `ROOF CENTER A`: primary repeatable walkable roof and upper-facade tile;
   seamless on both sides.
3. `ROOF CENTER B`: alternate repeatable roof tile with different architectural
   detail; seamless on both sides and interchangeable with center A.
4. `RIGHT ROOF EDGE`: seamless connection on the left; visible outside wall
   edge on the right.
5. `FACADE A`: primary repeatable wall material.
6. `WINDOW BAY`: one large, readable window grouping appropriate to the era.
7. `SERVICE BAY`: vents, pipes, fire-escape structure, utility panel, or other
   era-specific service detail contained entirely within the cell.
8. `FACADE B`: alternate wall material or architectural accent that connects
   cleanly to the other facade cells.

The four sheets must share the same cell boundaries and assembly behavior, but
they must not look like simple recolors. Architecture, materials, windows,
construction details, and wear should identify the era before the viewer sees
Munchii or the television frame.

## Level 1: 1950s Black-and-White Broadcast

```text
Create a modular side-view rooftop building tileset for a video game in an original 1950s black-and-white television-cartoon style.

Use the exact shared 2048 x 1024, 4-column by 2-row sheet contract. Every cell is exactly 512 x 512 pixels with no gutters or labels.

The architecture must immediately suggest a mid-century American city. Combine sturdy brick walk-up buildings, modest Art Deco commercial blocks, older industrial lofts, stone cornices, tar-and-gravel roofs, metal coping, inset sash windows, simple fire-escape geometry, drain pipes, and compact rooftop utility details. Avoid modern curtain-wall glass, solar panels, contemporary cladding, and futuristic shapes.

Render it like an original 1950s animated television background: hand-inked contour work, bold simplified masonry, slightly imperfect painted registration, restrained halftone texture, and theatrical pools of light and shadow. The result should feel charming, old, urban, and highly readable rather than dirty or grim.

Use only black, charcoal gray, warm television gray, and ivory white. Each 512 x 512 master cell must remain clear after reduction to 16 x 16 pixels.

Technical requirements:
- Exact cell order: left roof edge, roof center A, roof center B, right roof edge; facade A, window bay, service bay, facade B.
- Roof surface sits exactly on the top edge of every top-row cell.
- Center roof cells tile seamlessly left to right.
- Facade cells tile seamlessly left to right and top to bottom.
- 4 or fewer opaque colors.
- Hard opaque shapes only. No gradients, blur, glow, fog, soft alpha, sky, or background scene.
- No text, numbers, logos, watermark, people, animals, vehicles, or objects extending above the roof collision line.
- Original period-inspired artwork, not an imitation of a specific artist or studio.
```

## Level 2: Bright 1980s Cartoon City

```text
Create a modular side-view rooftop building tileset for a video game in an original bright 1980s Saturday-morning-cartoon and arcade-broadcast style.

Use the exact shared 2048 x 1024, 4-column by 2-row sheet contract. Every cell is exactly 512 x 512 pixels with no gutters or labels.

The architecture must immediately suggest the 1980s. Combine playful postmodern office blocks, colorful downtown retail buildings, geometric concrete panels, glass-block window sections, smoked blue windows, stepped parapets, bold horizontal trim bands, chunky ventilation grilles, exposed utility conduits, and decorative triangle or circle motifs built into the facade. Keep the design architectural rather than covering it in floating neon signs.

Render it like a high-energy 1980s animated TV background: thick deep-navy outlines, solid cel-shaded regions, bold readable shapes, hard offset shadows, and a slightly faded CRT broadcast palette. Use electric cyan, teal, warm yellow, coral red, dusty magenta, pale blue-gray, and deep navy. The city should feel colorful, optimistic, and unmistakably period-specific without becoming modern cyberpunk.

Technical requirements:
- Exact cell order: left roof edge, roof center A, roof center B, right roof edge; facade A, window bay, service bay, facade B.
- Roof surface sits exactly on the top edge of every top-row cell.
- Center roof cells tile seamlessly left to right.
- Facade cells tile seamlessly left to right and top to bottom.
- 12 or fewer opaque colors.
- Hard cel-shaded shapes. No smooth gradients, blur, bloom, fog, soft alpha, sky, or background scene.
- Details must remain readable after every cell is reduced to 16 x 16 pixels.
- No text, numbers, logos, watermark, people, animals, vehicles, or objects extending above the roof collision line.
- Original period-inspired artwork, not an imitation of a specific show, game, studio, or artist.
```

## Level 3: Early-2000s Realistic Cartoon City

```text
Create a modular side-view rooftop building tileset for a video game in an original early-2000s realistic-cartoon and console-game style.

Use the exact shared 2048 x 1024, 4-column by 2-row sheet contract. Every cell is exactly 512 x 512 pixels with no gutters or labels.

The architecture must immediately suggest the late 1990s through early 2000s. Combine converted brick lofts, practical mid-rise offices, blue-tinted curtain-wall window bays, cool concrete, brushed aluminum trim, dark waterproof roof membranes, boxy HVAC grilles, cable conduits, telecom utility panels, compact cell-network hardware, and slightly weathered service structures. Avoid 1950s stone ornament, loud 1980s postmodern color blocking, and today's sleek solar-and-green-roof language.

Render the city with believable materials translated into a polished early-2000s console-cartoon style. Use crisp dark-cobalt outlines, controlled solid shading bands, cool gray and desaturated brick surfaces, blue glass, muted teal accents, small warm window highlights, and sparse pixel-friendly wear. It should feel more grounded than level 2 but still clearly illustrated rather than photographic.

Technical requirements:
- Exact cell order: left roof edge, roof center A, roof center B, right roof edge; facade A, window bay, service bay, facade B.
- Roof surface sits exactly on the top edge of every top-row cell.
- Center roof cells tile seamlessly left to right.
- Facade cells tile seamlessly left to right and top to bottom.
- 15 or fewer opaque colors.
- Hard pixel-friendly edges and solid color regions. No smooth gradient, bloom, blur, fog, soft alpha, sky, or background scene.
- Details must remain readable after every cell is reduced to 16 x 16 pixels.
- No text, numbers, logos, watermark, people, animals, vehicles, or objects extending above the roof collision line.
- Original period-inspired artwork, not an imitation of a specific game, studio, or artist.
```

## Level 4: Contemporary Photorealistic City

```text
Create a modular side-view rooftop building tileset for a modern high-fidelity video game, rendered with controlled photorealistic materials.

Use the exact shared 2048 x 1024, 4-column by 2-row sheet contract. Every cell is exactly 512 x 512 pixels with no gutters or labels.

The architecture must immediately suggest a contemporary city. Combine modern glass-and-steel mid-rise construction, clean architectural concrete, dark composite cladding, high-performance window bays, precise metal coping, layered waterproof roof membranes, compact modern HVAC grilles, flush service panels, rain-screen seams, subtle green-roof edging, and restrained solar-era infrastructure contained below the roof line. Keep it plausible and current rather than futuristic or science-fictional.

Render convincing glass, concrete, metal, membrane, and weathering while preserving strong tile-scale structure. Use realistic surface variation, firm directional light, controlled reflections, small construction seams, and sparse wear. Avoid photographic noise that will collapse during reduction. Design the material groups to quantize cleanly to a small PlayStation palette with deliberate dithering only where it improves the surface.

Technical requirements:
- Exact cell order: left roof edge, roof center A, roof center B, right roof edge; facade A, window bay, service bay, facade B.
- Roof surface sits exactly on the top edge of every top-row cell.
- Center roof cells tile seamlessly left to right.
- Facade cells tile seamlessly left to right and top to bottom.
- Design for no more than 15 dominant opaque colors after quantization.
- Hard outer structure with controlled internal texture. No depth-of-field blur, bloom, fog, soft alpha, sky, or background scene.
- Details must remain readable after every cell is reduced to 16 x 16 pixels.
- No text, numbers, logos, watermark, people, animals, vehicles, or objects extending above the roof collision line.
- Original contemporary architecture with no brand or artist imitation.
```

## Acceptance Checks

Before integration, verify each sheet:

1. Is exactly 2048 x 1024 pixels.
2. Contains exactly eight 512 x 512 cells in the specified order.
3. Has no baked checkerboard, sky, labels, gutters, or watermark.
4. Keeps a perfectly aligned walkable edge along the top of all roof cells.
5. Tiles center roof pieces horizontally without a seam.
6. Tiles facade pieces horizontally and vertically without a seam.
7. Still communicates its architecture when previewed as eight 16 x 16 tiles.
8. Looks structurally different from the other eras, not merely recolored.
