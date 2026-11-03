################################################################################
# Convert LPJmL's burntarea to the burned area fraction of GFED for ILAMB
#
# Usage:
#   Rscript convert_burntarea.R <burntarea.bin.json> <outdir>
#
# burntarea is the burnt area in ha per cell and time step. Writes
# <outdir>/burntArea.nc in % of the cell area per month, as GFED4.1s:
# burntarea / cell area * 100, divided by 12 for annual outputs, which ILAMB
# compares with annual means of the monthly GFED data. The cell area is the
# full grid cell area (lpjmlkit's calc_cellarea()), as in GFED, not LPJmL's
# cell area without ocean (terr_area). Called by convert_outputs.sh.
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

# x$data: array [cell, time, band]; add_grid() reads the cell coordinates
x <- read_io(meta_file, silent = TRUE)
x$add_grid()

# Full grid cell areas in ha (including ocean, as GFED), one per cell
area <- calc_cellarea(x$grid, cellsize_lon = x$meta$cellsize_lon,
                      cellsize_lat = x$meta$cellsize_lat, return_unit = "ha")

# % of the cell area (R repeats area along the first dimension, cell)
fraction <- x$data / area * 100

# Annual outputs: mean monthly burnt area
if (x$meta$nstep == 1) {
  fraction <- fraction / 12
}

write_ilamb(x, file.path(out_dir, "burntArea.nc"), "burntArea", "%",
            "burned area fraction", fraction)
