#!/usr/bin/env python3
"""Build the actual littersom routine with isolated diffusion, in two variants."""
import argparse
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, default=root / "src/soil/littersom.c")
args = parser.parse_args()
sources = [root / "tests/methane_freeze_gates.c", args.source]
sources += [root / "src/soil" / (name + ".c") for name in (
    "getrootdist", "temp_response", "soilstocks", "litterstocks", "soilmethane", "soilwater"
)]
with tempfile.TemporaryDirectory(prefix="lpj-methane-freeze-") as directory:
    for name, flags in (
        ("plain", []),
        ("checked", ["-DSAFE", "-DCHECK_BALANCE", "-DDEBUG_N", "-DMICRO_HEATING"]),
    ):
        binary = Path(directory) / name
        subprocess.run([
            "gcc", "-std=gnu99", "-Wall", "-Wextra", "-Werror",
            "-Wno-unused-parameter", "-g", "-I", str(root / "include"),
            *flags, *map(str, sources), "-lm", "-o", str(binary),
        ], check=True)
        print(name + ":", flush=True)
        subprocess.run([str(binary)], check=True)
