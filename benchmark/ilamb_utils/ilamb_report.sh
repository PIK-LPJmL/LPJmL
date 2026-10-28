#!/bin/bash
################################################################################
# Create an ILAMB report that compares LPJmL runs with reference data
#
# Usage:
#   ./ilamb_report.sh <report_dir> <name>=<sim_dir> [<name>=<sim_dir> ...]
#
# Example:
#   ./ilamb_report.sh /path/to/report \
#     6.1.9=/path/to/6.1.9/output/transient_no_methane_lu \
#     6.1.12=/path/to/6.1.12/output/transient_no_methane_lu
#
# The outputs in ILAMB_VARS of each run are found by the "name" field in the
# *.bin.json metadata files (not by file name), converted in parallel to NetCDF
# variables of exactly this name by convert/convert_outputs.sh, or by the R
# script convert/convert_<name>.R if an output needs more than a conversion, and evaluated by
# ILAMB with lpjml.cfg. Outputs missing in a run and daily outputs are skipped
# with a warning; ILAMB leaves the run out of the affected comparisons. Every
# run also needs the output terr_area, which convert/convert_terr_area.R turns
# into ILAMB's land fraction (MODELS/<name>/sftlf.nc). ILAMB
# scores every run against the reference data; <name> is the name of the run in
# the report. The report is written to
# <report_dir>/_build. It is viewed by downloading it; at the end, the script
# runs download_ilamb.sh, which prepares the report for that and prints how.
# Run it on a login node; the conversion, ILAMB, and the yield site series are
# submitted as jobs by this script.
#
# Settings can be overridden by environment variables:
#   BIN2CDF    : bin2cdf executable (default: bin/bin2cdf of this LPJmL,
#                build it with "make utils")
#   ILAMB_RUN  : ilamb-run executable (default: shared install of the LPJmL group)
#   ILAMB_DATA : ILAMB reference data directory 
#                (default: /p/projects/lpjml/reference_data/iLAMB)
#   SRUN_OPTS  : srun options for the conversion and ILAMB 
#                (default: --qos=priority --nodes=1)
#   ILAMB_VARS : names of the LPJmL outputs to evaluate (the "name" field in
#                *.bin.json). All need to be in lpjml.cfg
#                (default: gpp rh npp vegc evap transp interc runoff prec temp
#                bnf ch4_emissions_wet albedo maxthaw_depth burntarea
#                pft_harvestc fpc; soilc_1m is left out while the soil carbon
#                comparison in lpjml.cfg is disabled, ra because ecosystem
#                respiration is gpp - npp + rh)
# The modules for bin2cdf and the R scripts (R with lpjmlkit and ncdf4 from
# piam) are loaded by this script, as in run_simulate_default.sh.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

set -euo pipefail

script_dir="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
lpjroot="$(cd "$script_dir/../.." && pwd)"

BIN2CDF="${BIN2CDF:-$lpjroot/bin/bin2cdf}"
ILAMB_RUN="${ILAMB_RUN:-/p/projects/lpjml/scripts/ilamb/current/bin/ilamb-run}"
ILAMB_DATA="${ILAMB_DATA:-/p/projects/lpjml/reference_data/iLAMB}"
SRUN_OPTS="${SRUN_OPTS:---qos=priority --nodes=1}"
ILAMB_VARS="${ILAMB_VARS:-gpp rh npp vegc evap transp interc runoff prec temp \
bnf ch4_emissions_wet albedo maxthaw_depth burntarea pft_harvestc fpc}"

die() {
  echo "Error: $*" >&2
  exit 1
}

# metadata file in directory $1 whose "name" field is $2; nothing if missing,
# an error if $3 is "required"
find_meta() {
  local -a files
  mapfile -t files < <(grep -lE "\"name\"[[:space:]]*:[[:space:]]*\"$2\"" "$1"/*.bin.json)
  if [[ ${#files[@]} -eq 0 ]]; then
    [[ "${3:-}" != required ]] || die "no output with \"name\" : \"$2\" in $1, which is required"
    echo "Warning: no output with \"name\" : \"$2\" in $1, skipped" >&2
    return
  fi
  [[ ${#files[@]} -eq 1 ]] ||
    die "${#files[@]} files with \"name\" : \"$2\" found in $1 (expected 1) ${files[*]}"
  echo "${files[0]}"
}

[[ $# -ge 2 ]] || die "Usage: $0 <report_dir> <name>=<sim_dir> [<name>=<sim_dir> ...]"
[[ -x "$BIN2CDF" ]] ||
  die "bin2cdf not found at $BIN2CDF. Build it with \"make utils\" in $lpjroot or set BIN2CDF."

mkdir -p "$1"
report_dir="$(cd "$1" && pwd)"
shift
rm -rf "$report_dir/MODELS"
rm -rf "$report_dir/_build"

# =============================================================================
# Convert the outputs to NetCDF, one srun task per output
# =============================================================================

task_file="$report_dir/bin2cdf_tasks.tsv"
: > "$task_file"
for pair in "$@"; do
  name="${pair%%=*}"
  dir="${pair#*=}"
  [[ -d "$dir" ]] || die "$dir not found"
  mkdir -p "$report_dir/MODELS/$name"
  for var in $ILAMB_VARS; do
    meta="$(find_meta "$dir" "$var")"
    [[ -n "$meta" ]] || continue
    # ILAMB compares monthly and annual data; daily outputs are skipped, they
    # are huge as NetCDF (e.g. 35 GB for temp of the 6.0.0 benchmark run)
    nstep="$(grep -oE '"nstep"[[:space:]]*:[[:space:]]*[0-9]+' "$meta" | grep -oE '[0-9]+$')" || true
    if [[ "${nstep:-1}" -gt 12 ]]; then
      echo "Warning: $meta has $nstep time steps per year, only monthly and annual outputs are used, skipped" >&2
      continue
    fi
    printf '%s\t%s\t%s\t%s\n' "$var" "$dir/grid.bin.json" "$meta" \
      "$report_dir/MODELS/$name/$var.nc" >> "$task_file"
  done
  # terr_area, the cell area without ocean that all outputs refer to, becomes
  # ILAMB's land fraction (sftlf.nc, convert/convert_terr_area.R). Without it,
  # ILAMB integrates over the full grid cells, so it is required: all runs of
  # a report are then integrated over the same area.
  meta="$(find_meta "$dir" terr_area required)"
  printf '%s\t%s\t%s\t%s\n' terr_area "$dir/grid.bin.json" "$meta" \
    "$report_dir/MODELS/$name/terr_area.nc" >> "$task_file"
done
grep -qv $'^terr_area\t' "$task_file" || die "none of the outputs in ILAMB_VARS found"

# modules as in run_simulate_default.sh: R with lpjmlkit and ncdf4 (piam) and
# the libraries LPJmL and bin2cdf are built with (see INSTALL.md)
set +u # module functions may use unset variables
module purge
if [[ ":$MODULEPATH:" != *":/p/system/lenovo/ctt/modulefiles/defaults:"* ]]; then
  export MODULEPATH="$MODULEPATH:/p/system/lenovo/ctt/modulefiles/defaults"
fi
module load piam/1.27
module unload json-c
module load json-c/0.17
module load intel/oneAPI/2024.0.0
set -u
export BIN2CDF
n="$(wc -l < "$task_file")"
# at most 32 tasks, each converts every 32nd output: the priority QOS allows 64
# CPUs per user, which leaves room for a second report at the same time
ntasks=$((n < 32 ? n : 32))
echo "Converting $n outputs with $ntasks tasks"
srun $SRUN_OPTS --ntasks="$ntasks" --mem-per-cpu=4G \
  "$script_dir/convert/convert_outputs.sh" "$task_file" || die "converting the outputs failed"
rm "$task_file"

# =============================================================================
# Run ILAMB
# =============================================================================

cp "$script_dir/lpjml.cfg" "$report_dir/lpjml.cfg"
cd "$report_dir"
# source paths in lpjml.cfg are relative to ILAMB_ROOT
export ILAMB_ROOT="$ILAMB_DATA"

# ILAMB distributes the model-confrontation pairs over the tasks, so more tasks
# than pairs are idle. 8G per task gets 2 CPUs (MaxMemPerCPU is 5468M), so at
# most 32 tasks fit in the 64 CPUs per user of the priority QOS. Smaller jobs
# let several reports run at the same time.
n_confrontations="$(grep -cE '^\[[^:]+\]' lpjml.cfg)"
ntasks=$(($# * n_confrontations < 32 ? $# * n_confrontations : 32))

echo "Running ILAMB in $report_dir with $ntasks tasks"
srun $SRUN_OPTS --ntasks="$ntasks" --mem-per-cpu=8G --mpi=pmi2 "$ILAMB_RUN" \
  --config lpjml.cfg --model_root "$PWD/MODELS/" --regions global --clean

[[ -f _build/index.html ]] || die "ILAMB did not create $report_dir/_build/index.html"
# the analysis results of ILAMB are only needed for the download links in the
# report tables, delete them to save space
find _build -name '*.nc' -delete

# The CY-Bench site time series plots and their link are added to the report
# after ilamb-run has written it, so that a rerun of ilamb-run does not delete
# them. They are made from the converted yields in MODELS and the CY-Bench
# reference data, so the deleted analysis files do not matter; runs without the
# pft_harvestc output simply get a warning.
# Drop the json-c loaded for bin2cdf; its libjson-c.so.5 lacks the printbuf
# functions that GDAL, and with it sf, needs. This comes after the jobs that
# need json-c/0.17, so only the site series below sees it unloaded.
set +u
module unload json-c
module load piam/1.27
set -u
if ls MODELS/*/yield_*.nc >/dev/null 2>&1; then
  # Run as a job too, to keep the login node free of the panel drawing. Its
  # environment cannot be the one set up above: the compiled packages of the
  # piam R library that this step needs (sf with its dependencies Rcpp and
  # s2) are built against a newer compiler runtime than piam/1.27 provides.
  # Use that library directly, ignore personal libraries under $HOME, which R
  # searches first and which may contain packages built against anything, and
  # preload the newer libstdc++ in the task - it is backward compatible, so
  # the job's other binaries are unaffected. Preloading is needed because
  # libstdc++ is shared once loaded: R pulls a gcc-13 copy in at startup from
  # paths baked into its dependencies, and Rcpp would then get that copy no
  # matter what LD_LIBRARY_PATH says.
  ILAMB_DATA="$ILAMB_DATA" \
  R_LIBS=/p/projects/rd3mod/R/libraries/piam_1.27/4.3.2 \
  R_LIBS_USER=/nonexistent \
  srun $SRUN_OPTS --ntasks=1 --mem-per-cpu=4G \
    bash -c 'export LD_LIBRARY_PATH="/p/system/packages/compiler/gcc/15.2.0/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
             export LD_PRELOAD="/p/system/packages/compiler/gcc/15.2.0/lib64/libstdc++.so.6${LD_PRELOAD:+ $LD_PRELOAD}"
             exec Rscript --vanilla "$@"' \
    site_series "$script_dir/site_series.R" "$report_dir/_build" \
    "$report_dir"/MODELS/* ||
    echo "Warning: no site time series plots were added to the report" >&2
fi

echo "ILAMB report created in $report_dir/_build"
"$script_dir/download_ilamb.sh" "$report_dir"
