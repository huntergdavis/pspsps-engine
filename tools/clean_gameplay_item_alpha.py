#!/usr/bin/env python3
"""Convert a background-removed item image to one reviewed binary cutout."""

from collections import deque
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def largest_component(mask: np.ndarray) -> np.ndarray:
    height, width = mask.shape
    seen = np.zeros_like(mask, dtype=bool)
    largest: list[tuple[int, int]] = []

    for y in range(height):
        for x in range(width):
            if not mask[y, x] or seen[y, x]:
                continue
            pending = deque(((y, x),))
            seen[y, x] = True
            component: list[tuple[int, int]] = []
            while pending:
                yy, xx = pending.popleft()
                component.append((yy, xx))
                for dy, dx in (
                    (-1, -1), (-1, 0), (-1, 1),
                    (0, -1),             (0, 1),
                    (1, -1),  (1, 0),    (1, 1),
                ):
                    ny = yy + dy
                    nx = xx + dx
                    if (0 <= ny < height and 0 <= nx < width and
                            mask[ny, nx] and not seen[ny, nx]):
                        seen[ny, nx] = True
                        pending.append((ny, nx))
            if len(component) > len(largest):
                largest = component

    output = np.zeros_like(mask, dtype=bool)
    if largest:
        ys, xs = zip(*largest)
        output[np.asarray(ys), np.asarray(xs)] = True
    return output


def trim_reviewed_edge_matte(rgba: np.ndarray, foreground: np.ndarray,
                             name: str) -> tuple[np.ndarray, int]:
    """Remove a reviewed neutral rim connected to the outside silhouette."""
    if name != "hazard_2000s.png":
        return foreground, 0

    rgb = rgba[..., :3].astype(np.int16)
    chroma = rgb.max(axis=2) - rgb.min(axis=2)
    lightness = rgb.mean(axis=2)
    candidate = foreground & (chroma <= 48) & (lightness >= 170)

    adjacent_to_air = np.zeros_like(foreground)
    for dy, dx in (
        (-1, -1), (-1, 0), (-1, 1),
        (0, -1),             (0, 1),
        (1, -1),  (1, 0),    (1, 1),
    ):
        shifted = np.zeros_like(foreground)
        y_src = slice(max(0, -dy), foreground.shape[0] - max(0, dy))
        x_src = slice(max(0, -dx), foreground.shape[1] - max(0, dx))
        y_dst = slice(max(0, dy), foreground.shape[0] - max(0, -dy))
        x_dst = slice(max(0, dx), foreground.shape[1] - max(0, -dx))
        shifted[y_dst, x_dst] = foreground[y_src, x_src]
        adjacent_to_air |= ~shifted

    pending = deque(map(tuple, np.argwhere(candidate & adjacent_to_air)))
    remove = np.zeros_like(foreground)
    while pending:
        y, x = pending.popleft()
        if remove[y, x] or not candidate[y, x]:
            continue
        remove[y, x] = True
        for dy, dx in (
            (-1, -1), (-1, 0), (-1, 1),
            (0, -1),             (0, 1),
            (1, -1),  (1, 0),    (1, 1),
        ):
            ny = y + dy
            nx = x + dx
            if (0 <= ny < foreground.shape[0] and
                    0 <= nx < foreground.shape[1] and
                    candidate[ny, nx] and not remove[ny, nx]):
                pending.append((ny, nx))

    trimmed = foreground & ~remove
    return trimmed, int(remove.sum())


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} INPUT OUTPUT")

    source_path = Path(sys.argv[1])
    output_path = Path(sys.argv[2])
    image = Image.open(source_path).convert("RGBA")
    rgba = np.asarray(image, dtype=np.uint8).copy()
    candidate = rgba[..., 3] >= 128
    foreground = largest_component(candidate)
    foreground, matte_pixels = trim_reviewed_edge_matte(
        rgba, foreground, output_path.name
    )
    if not foreground.any():
        raise SystemExit(f"{source_path}: background removal produced no foreground")

    rgba[..., 3] = np.where(foreground, 255, 0).astype(np.uint8)
    rgba[~foreground, :3] = 0
    output_path.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(rgba, "RGBA").save(output_path)

    ys, xs = np.nonzero(foreground)
    print(
        f"{output_path.name}: {foreground.sum()} foreground pixels, "
        f"bounds ({xs.min()},{ys.min()})-({xs.max() + 1},{ys.max() + 1}), "
        f"{matte_pixels} reviewed matte pixels removed"
    )


if __name__ == "__main__":
    main()
