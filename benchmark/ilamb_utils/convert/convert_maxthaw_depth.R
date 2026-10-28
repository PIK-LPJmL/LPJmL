################################################################################
# Convert LPJmL's maxthaw_depth to the active layer thickness alt for ILAMB
#
# Usage:
#   Rscript convert_maxthaw_depth.R <maxthaw_depth.bin.json> <outdir>
#
# maxthaw_depth is the deepest thaw so far in the year: reset every year
# (init_annual.c) and increased with deeper thaw (update_soil_thermal_state.c),
# so its December value is the annual maximum. Writes <outdir>/alt.nc, the
# active layer thickness as in CALM: the December values of monthly outputs,
# annual outputs unchanged. ILAMB converts the unit (mm); alt is also used for
# the permafrost extent. Called by convert_outputs.sh.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

# Load ilamb_ncdf.R (and lpjmlkit) from the directory of this script, whose
# path Rscript passes as --file=<path>
all_args <- commandArgs(trailingOnly = FALSE)
file_arg <- grep("--file=", all_args, value = TRUE)
script_dir <- dirname(sub("--file=", "", file_arg))
source(file.path(script_dir, "ilamb_ncdf.R"))

args <- commandArgs(trailingOnly = TRUE)
meta_file <- args[1] # metadata file of the output (.bin.json)
out_dir <- args[2]   # directory for the NetCDF file(s)

# x$data: array [cell, time, band], x$meta: metadata; x$...() changes x itself
x <- read_io(meta_file, silent = TRUE)

# Monthly outputs: keep December only
if (x$meta$nstep == 12) {
  x$transform(to = "year_month_day")
  x$subset(month = 12)
  x$transform(to = "time")
}

write_ilamb(x, file.path(out_dir, "alt.nc"), "alt", x$meta$unit,
            "active layer thickness")
