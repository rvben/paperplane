#!/usr/bin/env python3
"""Generate neutral starter images and private build configuration."""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "companion"))
from demo_data import LOCATION, weather
from render import art, pack, weather_pages
from settings import forecast_url, load_config


def write_changed(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def prepare(output, *, hardware=False):
    output.mkdir(parents=True, exist_ok=True)
    frames = weather_pages(weather(), LOCATION, "Synthetic demo") + [art(7)]
    arrays = []
    for name, frame in zip(("today", "outlook", "art"), frames):
        values = ",".join(map(str, pack(frame)))
        arrays.append(
            f'extern const unsigned char {name}_asset[] asm("_binary_{name}_bin_start");\n'
            f"const unsigned char {name}_asset[] = {{{values}}};"
        )
    write_changed(output / "assets.cc", "\n".join(arrays) + "\n")
    settings = load_config(demo=not hardware)
    config = {
        "PAPERPLANE_LOCATION": settings["location"],
        "PAPERPLANE_NFC_URL": settings["nfc_url"],
        "PAPERPLANE_FORECAST_URL": forecast_url(settings, device=True),
    }
    header = "#pragma once\n// Generated locally; never publish deployment settings.\n"
    header += "".join(
        f"#define {key} {json.dumps(value)}\n" for key, value in config.items()
    )
    write_changed(output / "site_config.h", header)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--hardware", action="store_true")
    args = parser.parse_args()
    prepare(args.output, hardware=args.hardware)
