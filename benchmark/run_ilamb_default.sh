#!/bin/bash
################################################################################
# Create ILAMB reports for LPJmL benchmark runs
#
# Usage:
#   ./run_ilamb_default.sh sim_paths=<path1>,<path2>[,...] [runs_subset=<sims>|all] \
#     [output_dir=<dir>] [single_report=true]
#
# Examples:
#   ./run_ilamb_default.sh sim_paths="/path/to/6.1.9/output,/path/to/6.1.12/output"
#   ./run_ilamb_default.sh sim_paths="/path/to/6.1.9/output,/path/to/6.1.12/output" \
#     runs_subset="transient_methane_lu,transient_no_methane_lu" output_dir="/path/to/reports"
#
# Arguments:
#   sim_paths     : Comma-separated output directories of the runs to compare,
#                   containing the transient_* simulations (required)
#   runs_subset   : Comma-separated simulations to evaluate, or "all" for all
#                   transient_* simulations found in all sim_paths
#                   (default: transient_methane_lu, PNV runs are not meant to
#                   match the reference data)
#   output_dir    : Directory for the reports (default: current directory)
#   single_report : true to evaluate all simulations of all runs in one report
#                   (default: false, one report per simulation pair)
#
# ILAMB scores every run against the reference data, there is no baseline.
# Each simulation pair gets its own report <output_dir>/ilamb_<sim>_<name1>_<name2>...
# created by ilamb_utils/ilamb_report.sh. With single_report=true there is one report
# <output_dir>/ilamb_<sim1>_<sim2>..._<name1>_<name2>... with the models
# <name>_<sim without transient_>, e.g. 6.1.12_methane_lu. The reports are
# created in parallel, their output lines start with [<sim>] or [all].
# The runs are named by the LPJmL version in their path (e.g. 6.1.12),
# otherwise by the last part of the path. Repeated names get their position in
# sim_paths appended, e.g. 6.1.12_1 and 6.1.12_2.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

set -euo pipefail

script_dir="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"

die() {
  echo "Error: $*" >&2
  exit 1
}

# LPJmL version in the path like 6.1.12 or v6.1.12, otherwise the last path part
version_of() {
  local version
  version="$(tr / '\n' <<< "$1" | grep -E '^v?[0-9]+\.[0-9]+\.[0-9]+$' | tail -1)" || true
  echo "${version:-$(basename "$1")}"
}

sim_paths=""
runs_subset="transient_methane_lu"
output_dir="$PWD"
single_report=false
for arg in "$@"; do
  case "$arg" in
    sim_paths=*) sim_paths="${arg#*=}" ;;
    runs_subset=*) runs_subset="${arg#*=}" ;;
    output_dir=*) output_dir="${arg#*=}" ;;
    single_report=*) single_report="${arg#*=}" ;;
    *) die "unknown argument '$arg'" ;;
  esac
done
IFS=, read -r -a paths <<< "$sim_paths"
[[ ${#paths[@]} -gt 0 ]] ||
  die "Usage: $0 sim_paths=<path1>,<path2>[,...] [runs_subset=<sims>|all] [output_dir=<dir>] [single_report=true]"
if [[ "$runs_subset" == "all" ]]; then
  # get all transient_* simulations of the first path that exist in all other paths
  sims=() # all simulation types (e.g. transient_methane_lu) that exist in all paths
  for dir in "${paths[0]%/}"/transient*/; do
    sim="$(basename "$dir")"
    for path in "${paths[@]}"; do
      [[ -d "$path/$sim" ]] || continue 2
    done
    sims+=("$sim")
  done
  [[ ${#sims[@]} -gt 0 ]] || die "no transient_* simulations found in all of ${paths[*]}"
else
  IFS=, read -r -a sims <<< "${runs_subset// /}"
fi

# name the runs, repeated names get their position in sim_paths appended
names=() # array of names for the simulation setups/LPJmL versions
for path in "${paths[@]}"; do
  names+=("$(version_of "${path%/}")")
done
repeated="$(printf '%s\n' "${names[@]}" | sort | uniq -d)"
for i in "${!names[@]}"; do
  if grep -qxF -- "${names[i]}" <<< "$repeated"; then
    names[i]+="_$((i + 1))"
  fi
done

# start ilamb_report.sh <report_dir> <models...> in the background, its output
# lines start with [<label>]
pids=()
labels=()
report_dirs=()
report() {
  local label="$1"
  shift
  report_dirs+=("$1")
  # subshell, so that wait returns the status of ilamb_report.sh (pipefail)
  ("$script_dir/ilamb_utils/ilamb_report.sh" "$@" 2>&1 | sed -u "s/^/[$label] /") &
  pids+=($!)
  labels+=("$label")
}

echo "ILAMB reports of ${sims[*]} for ${names[*]}"
run_names="$(IFS=_; echo "${names[*]}")"
if [[ "${single_report,,}" == "true" ]]; then
  models=()
  for sim in "${sims[@]}"; do
    for i in "${!paths[@]}"; do
      models+=("${names[i]}_${sim#transient_}=${paths[i]%/}/$sim")
    done
  done
  report all "$output_dir/ilamb_$(IFS=_; echo "${sims[*]}")_$run_names" "${models[@]}"
else
  for sim in "${sims[@]}"; do
    models=()
    for i in "${!paths[@]}"; do
      models+=("${names[i]}=${paths[i]%/}/$sim")
    done
    report "$sim" "$output_dir/ilamb_${sim}_$run_names" "${models[@]}"
  done
fi
failed=()
for i in "${!pids[@]}"; do
  wait "${pids[i]}" || failed+=("${labels[i]}")
done
[[ ${#failed[@]} -eq 0 ]] || die "ILAMB reports failed for ${failed[*]}"
echo "ILAMB reports saved to $output_dir. Print how to download and open them with"
for dir in "${report_dirs[@]}"; do
  echo "  $script_dir/ilamb_utils/download_ilamb.sh $dir"
done
