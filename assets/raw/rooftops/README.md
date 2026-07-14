# Rooftop Tileset Sources

`masters/` contains the original generated sheets exactly as supplied. They do
not share a common size and contain baked labels, dividers, and presentation
artifacts.

`reviewed/` contains the reconstructed files consumed by the PS1 asset
generator. Each era has eight exact 16x16 RGB tiles plus a shared review
manifest. These committed pixels are the source of truth for normal builds;
normal builds never crop, resize, inpaint, or quantize them again.

Cell order is fixed:

```text
left roof | center roof A | center roof B | right roof
facade A  | window bay    | service bay   | facade B
```

The source-to-review crops and walkable-top-row normalization rules live in
`tools/reconstruct_rooftop_tiles.py` so cleanup is repeatable and the original
artwork is never overwritten. `tools/gen_rooftop_tiles.py` only validates and
packs the reviewed pixels.
