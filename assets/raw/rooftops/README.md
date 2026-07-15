# Rooftop Tileset Sources

`masters/` contains the original generated sheets exactly as supplied. They are
visual references for era, materials, palette, and architectural motifs. They
do not share a common size and contain baked labels, dividers, perspective, and
presentation artifacts, so they are not sliced or resized into runtime tiles.

`reviewed/` contains the reconstructed files consumed by the PS1 asset
generator. Each era has eight exact 16x16 RGB tiles plus a shared review
manifest. These committed pixels are the source of truth for normal builds;
normal builds never crop, resize, inpaint, or quantize them again.

Cell order is fixed:

```text
left roof | center roof A | center roof B | right roof
facade A  | window bay    | service bay   | facade B
```

`tools/reconstruct_rooftop_tiles.py` authors the reviewed art directly at its
final 16x16 pixel resolution, using the masters as references. It does not
resize presentation panels or repair sampled crops. This keeps pixel shapes,
palette choices, walkable roof caps, and tile connectors deliberate and
repeatable while preserving the original artwork unchanged.

`tools/gen_rooftop_tiles.py` validates and packs the reviewed pixels. Validation
requires a shared roof collision row, exact side connectors for every roof join
the runtime can compose, and exact horizontal and vertical connectors across
all facade combinations.
