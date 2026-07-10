#!/usr/bin/env python3
"""Local browser UI for reviewing and masking individual texture pixels."""

from __future__ import annotations

import argparse
import io
import json
import subprocess
import tempfile
import threading
import webbrowser
from dataclasses import dataclass
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

from PIL import Image


STATIC_DIR = Path(__file__).resolve().parent
MAX_REQUEST_BYTES = 16 * 1024 * 1024


@dataclass(frozen=True)
class ReviewConfig:
    image: Path
    mask: Path
    width: int
    height: int
    title: str
    workdir: Path
    apply_command: tuple[str, ...]


def validate_mask(value: object, width: int, height: int) -> dict:
    if not isinstance(value, dict):
        raise ValueError("mask must be a JSON object")
    if value.get("version") != 1:
        raise ValueError("mask version must be 1")
    if value.get("width") != width or value.get("height") != height:
        raise ValueError("mask dimensions do not match the reviewed image")
    removed = value.get("removed")
    if not isinstance(removed, list):
        raise ValueError("removed must be a list")

    unique = set()
    for point in removed:
        if (not isinstance(point, list) or len(point) != 2 or
                not all(isinstance(v, int) and not isinstance(v, bool) for v in point)):
            raise ValueError(f"invalid pixel coordinate: {point!r}")
        x, y = point
        if not (0 <= x < width and 0 <= y < height):
            raise ValueError(f"pixel coordinate is outside the image: {point!r}")
        unique.add((x, y))

    return {
        "version": 1,
        "width": width,
        "height": height,
        "removed": [[x, y] for x, y in sorted(unique, key=lambda p: (p[1], p[0]))],
    }


def load_mask(config: ReviewConfig) -> dict:
    if not config.mask.exists():
        return {"version": 1, "width": config.width, "height": config.height, "removed": []}
    return validate_mask(json.loads(config.mask.read_text(encoding="utf-8")),
                         config.width, config.height)


def save_mask(config: ReviewConfig, value: object) -> dict:
    normalized = validate_mask(value, config.width, config.height)
    config.mask.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(
            mode="w", encoding="utf-8", dir=config.mask.parent,
            prefix=f".{config.mask.name}.", suffix=".tmp", delete=False) as handle:
        json.dump(normalized, handle, indent=2)
        handle.write("\n")
        temporary = Path(handle.name)
    temporary.replace(config.mask)
    return normalized


def render_image(config: ReviewConfig) -> bytes:
    with Image.open(config.image) as source:
        image = source.convert("RGBA")
        if image.size != (config.width, config.height):
            image = image.resize((config.width, config.height), Image.Resampling.NEAREST)
        output = io.BytesIO()
        image.save(output, format="PNG")
        return output.getvalue()


def make_handler(config: ReviewConfig):
    class ReviewHandler(BaseHTTPRequestHandler):
        server_version = "PixelReview/1"

        def log_message(self, fmt: str, *args) -> None:
            if self.path.startswith("/api/") and self.command != "GET":
                super().log_message(fmt, *args)

        def send_bytes(self, status: int, body: bytes, content_type: str) -> None:
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def send_json(self, status: int, value: object) -> None:
            body = json.dumps(value).encode("utf-8")
            self.send_bytes(status, body, "application/json; charset=utf-8")

        def read_json(self) -> object:
            try:
                length = int(self.headers.get("Content-Length", "0"))
            except ValueError as exc:
                raise ValueError("invalid Content-Length") from exc
            if length <= 0 or length > MAX_REQUEST_BYTES:
                raise ValueError("invalid request size")
            return json.loads(self.rfile.read(length).decode("utf-8"))

        def do_GET(self) -> None:
            path = urlparse(self.path).path
            try:
                if path == "/api/config":
                    self.send_json(HTTPStatus.OK, {
                        "title": config.title,
                        "width": config.width,
                        "height": config.height,
                        "image": config.image.name,
                        "mask": str(config.mask.relative_to(config.workdir)),
                        "canApply": bool(config.apply_command),
                    })
                    return
                if path == "/api/mask":
                    self.send_json(HTTPStatus.OK, load_mask(config))
                    return
                if path == "/api/image":
                    self.send_bytes(HTTPStatus.OK, render_image(config), "image/png")
                    return
                static_files = {
                    "/": ("index.html", "text/html; charset=utf-8"),
                    "/app.js": ("app.js", "text/javascript; charset=utf-8"),
                    "/styles.css": ("styles.css", "text/css; charset=utf-8"),
                }
                if path in static_files:
                    name, content_type = static_files[path]
                    self.send_bytes(HTTPStatus.OK, (STATIC_DIR / name).read_bytes(), content_type)
                    return
                self.send_json(HTTPStatus.NOT_FOUND, {"error": "not found"})
            except (OSError, ValueError, json.JSONDecodeError) as exc:
                self.send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"error": str(exc)})

        def do_POST(self) -> None:
            path = urlparse(self.path).path
            try:
                if path not in ("/api/mask", "/api/apply"):
                    self.send_json(HTTPStatus.NOT_FOUND, {"error": "not found"})
                    return
                mask = save_mask(config, self.read_json())
                if path == "/api/mask":
                    self.send_json(HTTPStatus.OK, {"saved": len(mask["removed"])})
                    return
                if not config.apply_command:
                    self.send_json(HTTPStatus.BAD_REQUEST, {"error": "no apply command configured"})
                    return
                result = subprocess.run(
                    config.apply_command, cwd=config.workdir, capture_output=True,
                    text=True, timeout=180, check=False,
                )
                output = (result.stdout + result.stderr)[-12000:]
                if result.returncode != 0:
                    self.send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {
                        "error": "apply command failed", "output": output,
                    })
                    return
                self.send_json(HTTPStatus.OK, {
                    "saved": len(mask["removed"]), "output": output,
                })
            except (OSError, ValueError, json.JSONDecodeError, subprocess.TimeoutExpired) as exc:
                self.send_json(HTTPStatus.BAD_REQUEST, {"error": str(exc)})

    return ReviewHandler


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", required=True)
    parser.add_argument("--mask", required=True)
    parser.add_argument("--width", required=True, type=int)
    parser.add_argument("--height", required=True, type=int)
    parser.add_argument("--title", default="Pixel review")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", default=8765, type=int)
    parser.add_argument("--no-open", action="store_true")
    parser.add_argument("--apply-command", nargs=argparse.REMAINDER, default=[])
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    workdir = Path.cwd().resolve()
    config = ReviewConfig(
        image=(workdir / args.image).resolve(),
        mask=(workdir / args.mask).resolve(),
        width=args.width,
        height=args.height,
        title=args.title,
        workdir=workdir,
        apply_command=tuple(args.apply_command),
    )
    if config.width <= 0 or config.height <= 0:
        raise SystemExit("width and height must be positive")
    if not config.image.is_file():
        raise SystemExit(f"image does not exist: {config.image}")

    server = None
    port = args.port
    for candidate in range(args.port, args.port + 20):
        try:
            server = ThreadingHTTPServer((args.host, candidate), make_handler(config))
            port = candidate
            break
        except OSError:
            continue
    if server is None:
        raise SystemExit(f"no available port in {args.port}-{args.port + 19}")

    url = f"http://{args.host}:{port}/"
    print(f"Pixel review running at {url}", flush=True)
    print(f"Mask: {config.mask}", flush=True)
    if not args.no_open:
        threading.Timer(0.35, lambda: webbrowser.open(url)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
