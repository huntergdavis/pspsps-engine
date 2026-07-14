# Gameplay Item Sources

`masters/` contains the original high-resolution generated artwork. These files
remain unchanged so background removal can be repeated without generation loss.

`cleaned/` contains the reviewed, binary-alpha cutouts consumed by
`tools/gen_gameplay_items.py`. Normal builds never invoke an AI model or access
the network.

Era mapping:

| Graphics level | Filename suffix |
|---|---|
| 1 | `1950s` |
| 2 | `1980s` |
| 3 | `2000s` |
| 4 | `modern` |

Each era requires both `treat_SUFFIX.png` and `hazard_SUFFIX.png`.
