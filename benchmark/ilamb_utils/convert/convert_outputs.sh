#!/bin/bash
################################################################################
# Convert LPJmL outputs to NetCDF for ILAMB, shared among srun tasks
#
# Usage:
#   srun --ntasks=<n> ./convert_outputs.sh <task_file>
#
# <task_file> is written by ilamb_report.sh: one line per output with four
# tab-separated fields
#   <variable>  <grid.bin.json>  <output.bin.json>  <output.nc>
# <variable> is the variable name of the output (its "name" field).
# Each output is converted in one of two ways:
# - if there is a converter convert_<variable>.R in this directory, it is run
#   instead of bin2cdf and writes its NetCDF file(s) to the directory of
#   <output.nc>
# - otherwise bin2cdf (executable BIN2CDF) writes <output.nc> with the NetCDF
#   variable <variable>
# The srun tasks share the outputs: task SLURM_PROCID (0, 1, ...) of
# SLURM_NTASKS converts the lines SLURM_PROCID + 1, SLURM_PROCID + 1 +
# SLURM_NTASKS, and so on. Without srun, one task converts all lines.
# Called by ilamb_report.sh.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

set -euo pipefail

script_dir="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"

i=0
# the task file is read on file descriptor 3, so that the converters cannot
# consume it through standard input
while IFS=$'\t' read -r -u 3 var grid meta nc; do
  if [[ $((i % ${SLURM_NTASKS:-1})) -eq ${SLURM_PROCID:-0} ]]; then
    echo "$meta --> $nc"
    if [[ -f "$script_dir/convert_$var.R" ]]; then
      # --vanilla: ignore ~/.Rprofile & co, which can break the batch calls
      Rscript --vanilla "$script_dir/convert_$var.R" "$meta" "$(dirname "$nc")"
    else
      # -days gives the days based time axis with time bounds that ILAMB needs
      "$BIN2CDF" -days -metafile "$var" "$grid" "$meta" "$nc"
    fi
  fi
  i=$((i + 1))
done 3< "$1"
