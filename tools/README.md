# Tools layout

Planned tools:

- `assetc/`: offline asset compiler for PS1-ready atlas, CLUT, sprite, tile,
  collision, and audio bundles.

Tool outputs belong in `generated/` unless a tiny packed fixture is explicitly
needed by a committed test.

## Pixel review

`pixel_review/` is a dependency-free local web UI for marking individual pixels
to remove from generated textures or sprites. It stores a small JSON mask beside
the reviewed asset; the relevant generator decides how marked pixels are encoded.

Launch a TV review preset with:

```sh
./scripts/run-pixel-review.sh
./scripts/run-pixel-review.sh CRT
```

For another asset, invoke `tools/pixel_review/server.py` with its image, logical
dimensions, mask path, and optional generator command:

```sh
python3 tools/pixel_review/server.py \
  --image scratch/example.png --mask assets/raw/sprites/example.mask.json \
  --width 64 --height 64
```
