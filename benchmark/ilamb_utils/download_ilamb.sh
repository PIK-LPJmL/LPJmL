#!/bin/bash
################################################################################
# Prepare an ILAMB report for viewing on your computer and print how to
# download and open it
#
# Usage:
#   ./download_ilamb.sh <report_dir>
#
# <report_dir> is a directory created by ilamb_report.sh, which runs this
# script at its end. The report <report_dir>/_build is viewed by downloading it
# and opening its index.html in the browser; no web server is needed. For
# that, the script
# - deletes ILAMB's .nc analysis files and .pkl files from _build, so that the
#   download is smaller. The .nc files are only used for the download links in
#   the report tables; ilamb_report.sh deletes them already, older reports may
#   still have them. The .pkl files are ILAMB's cache of the runs for a later
#   ilamb-run in the same _build, which never happens since ilamb_report.sh
#   deletes _build first.
# - writes the scores of the overview table to _build/scalars.js and makes
#   _build/index.html use them. ILAMB's index.html loads the scores from
#   scalars.json with JavaScript, which browsers do not allow for a page
#   opened from a file, so the table would stay blank.
# - packs _build into <report_dir>/<name>.tar.gz, with <name> the name of
#   <report_dir>. One file downloads much faster than the about thousand small
#   files of _build, each of which costs scp several round trips over the
#   network. tar -xf unpacks it on Windows 10 and 11, macOS and Linux.
#   The images in the archive are reduced to 256 colours, which makes it about
#   three times smaller and takes a few seconds; _build keeps the original
#   images. This changes the colours of some images slightly, e.g. the grey
#   land and ocean of maps with sites can get a tint.
# It only writes what is missing or outdated, so it can be run again at any
# time to print the instructions, also for prepared reports of other users.
#
# Settings can be overridden by environment variables:
#   ILAMB_PYTHON : Python with Pillow for reducing the images (default: the
#                  Python of the shared ILAMB install of the LPJmL group)
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

set -euo pipefail

ILAMB_PYTHON="${ILAMB_PYTHON:-/p/projects/lpjml/scripts/ilamb/current/env/bin/python}"

if [[ $# -ne 1 ]]; then
  echo "Usage: $0 <report_dir>" >&2
  exit 1
fi
if [[ ! -f "$1/_build/index.html" ]]; then
  echo "Error: no ILAMB report found in $1/_build" >&2
  exit 1
fi
report_dir="$(realpath "$1")"
build_dir="$report_dir/_build"

if [[ -n "$(find "$build_dir" \( -name '*.nc' -o -name '*.pkl' \) -print -quit)" ]]; then
  find "$build_dir" \( -name '*.nc' -o -name '*.pkl' \) -delete
fi

# the overview table gets its scores from scalars.js instead of scalars.json:
# scalars.js is loaded with a script tag, which also works for a page opened
# from a file, and $.getJSON("scalars.json") of the page returns its scores
if [[ -f "$build_dir/scalars.json" && "$build_dir/scalars.json" -nt "$build_dir/scalars.js" ]]; then
  { printf 'var ilambScalars = '; cat "$build_dir/scalars.json"; printf ';\n'; } \
    > "$build_dir/scalars.js"
fi
if ! grep -q '<script src="scalars.js">' "$build_dir/index.html"; then
  sed -i '0,/<\/head>/s||  <script src="scalars.js"></script>\
    <script>\
      (function(getJSON) {\
        $.getJSON = function(url, done) {\
          return url === "scalars.json" ? done(ilambScalars) : getJSON.apply(this, arguments);\
        };\
      })($.getJSON);\
    </script>\
  </head>|' "$build_dir/index.html"
fi

# The archive unpacks into the folder <name>. It is packed from a copy of
# _build whose images are reduced to 256 colours, and written under a
# temporary name first, so that nobody downloads a half-written archive.
name="$(basename "$report_dir")"
archive="$report_dir/$name.tar.gz"
if [[ ! -f "$archive" || -n "$(find "$build_dir" -newer "$archive" -print -quit)" ]]; then
  copy_dir="$(mktemp -d)"
  trap 'rm -rf "$copy_dir"' EXIT
  cp -r "$build_dir" "$copy_dir/$name"
  "$ILAMB_PYTHON" - "$copy_dir/$name" <<'EOF'
import io, multiprocessing, os, sys, time
from PIL import Image

# an image keeps its original if that is smaller, e.g. for small legends
def reduce(path):
    image = Image.open(path)
    mode = "RGBA" if "A" in image.getbands() else "RGB"
    reduced = image.convert(mode).quantize(
        256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    buffer = io.BytesIO()
    reduced.save(buffer, "PNG")
    size = os.path.getsize(path)
    if buffer.tell() < size:
        with open(path, "wb") as file:
            file.write(buffer.getvalue())
    return size, min(size, buffer.tell())

start = time.time()
pngs = [os.path.join(folder, file) for folder, _, files in os.walk(sys.argv[1])
        for file in files if file.endswith(".png")]
# fork, since the processes cannot import this script, which is read from stdin
with multiprocessing.get_context("fork").Pool(8) as pool:
    sizes = pool.map(reduce, pngs, chunksize=4)
print(f"Reduced the images of the download to 256 colours: "
      f"{sum(old for old, _ in sizes) / 1e6:.0f} MB -> "
      f"{sum(new for _, new in sizes) / 1e6:.0f} MB in {time.time() - start:.1f} s")
EOF
  tar -czf "$archive.tmp" -C "$copy_dir" "$name"
  mv "$archive.tmp" "$archive"
fi

# The report is on a file system shared by all login nodes, so any of them
# can be used for the download. The commands are chained with &&, which
# Windows PowerShell 5.1 does not know, hence cmd /c, which works in cmd and
# in PowerShell.
download="scp $USER@hpc.pik-potsdam.de:$archive . && tar -xf $name.tar.gz"
cat <<EOF
To view the report, download it to your computer and open it in your browser:

1. On your computer, not on the HPC, open a terminal: Terminal on macOS or
   Linux, cmd or PowerShell on Windows. In VS Code, use the command
   "Terminal: Create New Integrated Terminal (Local)". The report goes into
   the folder the terminal is in; to put it elsewhere, go there first, e.g.
   with: cd Downloads
2. Paste the command for your system into a respective terminal (e.g. cmd). 
   It downloads the report ($(du -sh --apparent-size "$archive" | cut -f1)),
   unpacks it into the folder $name and opens it in your browser:
   Windows:
     cmd /c "$download && start $name\\index.html"
   macOS:
     $download && open $name/index.html
   Linux:
     $download && xdg-open $name/index.html
   To open the report again later, double-click $name/index.html.
EOF
