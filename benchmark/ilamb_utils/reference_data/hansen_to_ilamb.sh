#!/bin/bash
################################################################################
# Create the tree cover reference data for ILAMB from Hansen et al. (2013)
#
# Usage:
#   ./hansen_to_ilamb.sh <workdir> [outdir]
#
# Downloads the tree cover in 2000 of Hansen et al. (2013), Global Forest
# Change 2023 v1.11 (30 m), from the URL lists in HANSEN_DIR into <workdir>
# (67 GB, resumed if interrupted), and averages it to 0.5 degree with gdalwarp,
# together with its datamask twice: over all pixels and without the ocean,
# which together give the land and inland water share (see below).
# hansen_to_ilamb.R then writes <outdir>/Hansen2013/treeFrac.nc in % of the
# land and inland water area of the cell, the area that LPJmL's stand fractions
# refer to. Default outdir: /p/projects/lpjml/reference_data/iLAMB/landCoverFrac
# Run it on a login node: the download needs internet, the averaging runs on a
# compute node with srun. Existing averages in <workdir> are kept, so a rerun
# only does what is missing. Delete <workdir> afterwards.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

set -euo pipefail

script_dir="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"

HANSEN_DIR=/p/projects/lpjml/reference_data/forest_evaluation_data/Hansen_et_al
SRUN_OPTS="${SRUN_OPTS:---qos=priority --nodes=1}"
NCPUS=48

die() {
  echo "Error: $*" >&2
  exit 1
}

[[ $# -ge 1 ]] || die "Usage: $0 <workdir> [outdir]"
mkdir -p "$1"
workdir="$(cd "$1" && pwd)"
outdir="${2:-/p/projects/lpjml/reference_data/iLAMB/landCoverFrac}"
mkdir -p "$workdir/hansen" "$workdir/hansen_05"
command -v gdalwarp > /dev/null || die "gdalwarp not found, load a gdal module"
command -v Rscript > /dev/null || die "Rscript not found, load R, e.g. module load piam"

# =============================================================================
# Download the Hansen tiles
# =============================================================================

for layer in treecover2000 datamask; do
  echo "Downloading Hansen $layer tiles to $workdir/hansen"
  xargs -P 8 -n 1 wget -q -c -P "$workdir/hansen" < "$HANSEN_DIR/$layer.txt"
done
n="$(find "$workdir/hansen" -name '*.tif' | wc -l)"
[[ $n -eq 1008 ]] || die "$n of 1008 Hansen tiles downloaded"

# =============================================================================
# Average to 0.5 degree on a compute node, one gdalwarp per tile and average
# =============================================================================

# GDAL's block cache is 5% of the node's memory by default, too much for many
# parallel gdalwarp runs
warp="gdalwarp -q -overwrite -r average -ot Float32 -tr 0.5 0.5 --config GDAL_CACHEMAX 512 -wm 256"
jobs="$workdir/gdalwarp_jobs.txt"
: > "$jobs"
for tile in "$workdir"/hansen/*.tif; do
  # e.g. Hansen_GFC-2023-v1.11_treecover2000_00N_000E.tif
  [[ "$(basename "$tile")" =~ _(treecover2000|datamask)_([0-9]{2}[NS]_[0-9]{3}[EW])\.tif$ ]] ||
    die "unexpected file $tile"
  out="$workdir/hansen_05/${BASH_REMATCH[1]}_${BASH_REMATCH[2]}"
  # The tiles have no no-data value: treecover2000 is 0 on water and ocean,
  # datamask is 0 outside the data (ocean), 1 on land and 2 on inland water.
  # The land and inland water share of a cell is the share of its pixels with
  # datamask 1 or 2. gdalwarp can only average, and one average of datamask
  # does not give this share, because inland water counts 2. Two averages do,
  # without recoding the 30 m tiles; with n0, n1, n2 pixels of value 0, 1, 2:
  # - datamask_all: over all pixels, (n1 + 2 n2) / (n0 + n1 + n2)
  # - datamask_valid: without value 0 (-srcnodata 0), (n1 + 2 n2) / (n1 + n2)
  # Their ratio is (n1 + n2) / (n0 + n1 + n2), see hansen_to_ilamb.R.
  if [[ "${BASH_REMATCH[1]}" == treecover2000 ]]; then
    [[ -s "$out.tif" ]] ||
      echo "$warp -tap $(printf '%q ' "$tile" "$out.tif")" >> "$jobs"
  else
    [[ -s "${out/datamask/datamask_all}.tif" ]] ||
      echo "$warp -tap $(printf '%q ' "$tile" "${out/datamask/datamask_all}.tif")" >> "$jobs"
    [[ -s "${out/datamask/datamask_valid}.tif" ]] ||
      echo "$warp -tap -srcnodata 0 $(printf '%q ' "$tile" "${out/datamask/datamask_valid}.tif")" >> "$jobs"
  fi
done
echo "Averaging $(wc -l < "$jobs") files to 0.5 degree with $NCPUS CPUs"
if [[ -s "$jobs" ]]; then
  srun $SRUN_OPTS --ntasks=1 --cpus-per-task=$NCPUS --mem=96G \
    xargs -P $NCPUS -d '\n' -I{} bash -c '{}' < "$jobs" || die "gdalwarp failed"
fi

# global 0.5 degree NetCDF files of the Hansen tiles
for layer in treecover2000 datamask_all datamask_valid; do
  gdalbuildvrt -q -overwrite "$workdir/hansen_05/$layer.vrt" "$workdir/hansen_05/${layer}"_*.tif
  gdalwarp -q -overwrite -te -180 -90 180 90 -tr 0.5 0.5 -dstnodata -9999 -of netCDF \
    "$workdir/hansen_05/$layer.vrt" "$workdir/hansen_05/$layer.nc"
done

# =============================================================================
# Write the ILAMB reference data
# =============================================================================

# --vanilla: ignore ~/.Rprofile & co, which can break the batch call
Rscript --vanilla "$script_dir/hansen_to_ilamb.R" "$workdir" "$outdir"
echo "Tree cover reference data written to $outdir. Delete $workdir when done."
