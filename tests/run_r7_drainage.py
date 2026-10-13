#!/usr/bin/env python3
"""Compile regression tests using the actual helper and drainage source block."""
import argparse
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, default=root / "src/soil/infil_perc.c")
parser.add_argument("--sanitize", action="store_true")
args = parser.parse_args()
source = args.source.read_text()
helper = source.split("static int findcontainingwtlayer", 1)[1].split(
    "/* Layer-local equilibrium", 1
)[0]
block = source.split("//deepening water table", 1)[1].split(
    "\n      }\n    }\n  }\n  if(isrice)", 1
)[0]
# Keep the production loop and its aquifer continuation verbatim.
block = block[block.index("\n") :]
header = "static int findcontainingwtlayer" + helper
header += """
static void drain(Soil *soil,Real demand,Real *nrsub_top,Real *negative)
{
  int l,lc,lwt=0;
  Real layerbound2,S,rsub_top_layer=0,rsub_top_tot=-demand,runoff_neg=0;
  foreachsoillayer(l)
    if(soil->wtable>=layerbound[l]) lwt=l;
    else break;
  (void)lc;
  (void)lwt;
""" + block + "\n  *negative=runoff_neg;\n}\n"
with tempfile.TemporaryDirectory(prefix="lpj-r7-") as directory:
    work = Path(directory)
    (work / "r7_source.h").write_text(header)
    binary = work / "r7_drainage"
    subprocess.run([
        "gcc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-g",
        *(["-fsanitize=undefined,bounds"] if args.sanitize else []), "-I", str(work),
        str(root / "tests/r7_drainage.c"), "-lm", "-o", str(binary),
    ], check=True)
    subprocess.run([str(binary)], check=True)
