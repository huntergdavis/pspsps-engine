#!/usr/bin/env python3
"""pspsps offline asset compiler scaffold."""

from __future__ import annotations

import argparse
import sys


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="assetc")
    parser.add_argument("--version", action="store_true", help="print tool version")
    subparsers = parser.add_subparsers(dest="command")
    subparsers.add_parser("help", help="show this help")
    return parser


def main(argv: list[str]) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.version:
        print("assetc 0.1.0")
        return 0

    if args.command in (None, "help"):
        parser.print_help()
        return 0

    parser.error(f"unknown command: {args.command}")
    return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

