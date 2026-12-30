#!/usr/bin/env python3
"""Helper CLI wrapping `gdrive` for SPACEWAR: Meridian Drift binary & snapshot storage."""

import argparse
import subprocess
import sys
from pathlib import Path

ROOT_FOLDER_ID = "1Mu_vk0iyF2paivIYmAa9qy3vQ3lc28GH"

FOLDER_MAP = {
    "root": ROOT_FOLDER_ID,
    "branding": "12repl45_mBsa_AIc9z8wCgcNJtY0cXps",
    "docs": "1ayG5Kq_avVPMeb6GeNYWX1RReRpXGXvl",
    "snapshots": "17EpK7i2caLJqXMTZnwIVZpLMoZmFATcC",
    "builds": "1GOYPE0YMN9p5N-RbLNizQeTwxi3blKYr",
    "audio_shaders": "1-5TPT9YV3stnCgybOZ1yvt7RKWpvv7Kf",
    "reports": "1OuV9cmLgwbsnNekvyshGSi5ZqrUxequb",
}


def run_gdrive(args: list[str]) -> int:
    proc = subprocess.run(["gdrive", *args], check=False)
    return proc.returncode


def main() -> int:
    parser = argparse.ArgumentParser(description="SPACEWAR Google Drive storage helper")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("tree", help="Display the SPACEWAR Drive folder tree")

    up = sub.add_parser("upload", help="Upload a file into a named SPACEWAR Drive bucket")
    up.add_argument("bucket", choices=sorted(FOLDER_MAP.keys()), help="Target subfolder key")
    up.add_argument("file", type=Path, help="Local file path to upload")

    ls = sub.add_parser("ls", help="List files inside a named SPACEWAR Drive bucket")
    ls.add_argument("bucket", choices=sorted(FOLDER_MAP.keys()), help="Target subfolder key")

    args = parser.parse_args()
    if args.cmd == "tree":
        return run_gdrive(["readonly", "tree", ROOT_FOLDER_ID])
    if args.cmd == "ls":
        return run_gdrive(["readonly", "ls", FOLDER_MAP[args.bucket], "--max", "50"])
    if args.cmd == "upload":
        if not args.file.is_file():
            print(f"Error: file not found: {args.file}", file=sys.stderr)
            return 1
        return run_gdrive(["mutate", "upload", str(args.file), "--parent", FOLDER_MAP[args.bucket]])
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
