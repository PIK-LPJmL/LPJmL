################################################################################
# Convert LPJmL's terr_area to ILAMB's land fraction and cell area of a model
#
# Usage:
#   Rscript convert_terr_area.R <terr_area.bin.json> <outdir>
#
# terr_area is LPJmL's cell area without ocean (land and inland water) in m2,
# the area all gridded LPJmL outputs refer to. Writes <outdir>/sftlf.nc with
# - sftlf: terr_area in % of the full grid cell area
# - areacella: the full grid cell area in m2 (lpjmlkit's calc_cellarea())
# on the grid of the other converted outputs. ILAMB reads both by name from the
# model directory and integrates the model data over areacella * sftlf, i.e.
# over terr_area; without them it integrates over the full grid cell.
# Called by convert_outputs.sh.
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
out_dir <- args[2]   # directory for the NetCDF file

# x$data: array [cell, time, band]; terr_area is written once (first year)
x <- read_io(meta_file, silent = TRUE)
if (dim(x$data)[["time"]] != 1) {
  stop("terr_area must have a single time step")
}

# terr_area on the lon/lat grid [lon, lat], NA outside the run's cells
grid <- to_lon_lat(x, name = "terr_area")

# Full grid cell areas in m2 [lon, lat], for every cell of the lon/lat grid:
# the areas of all latitudes in each row, i.e. for each longitude
area <- matrix(calc_cellarea(grid$lat, cellsize_lon = x$meta$cellsize_lon,
                             cellsize_lat = x$meta$cellsize_lat,
                             return_unit = "m2"),
               nrow = length(grid$lon), ncol = length(grid$lat), byrow = TRUE)

# % of the cell area, 0 outside the run's cells. terr_area is at most the cell
# area; pmin() removes the rounding of the float output.
fraction <- pmin(grid$data / area * 100, 100)
fraction[is.na(fraction)] <- 0

write_static(file.path(out_dir, "sftlf.nc"),
             list(sftlf = list(data = fraction, unit = "%",
                               long_name = paste("LPJmL cell area (terr_area:",
                                                 "land and inland water) in %",
                                                 "of the grid cell area"),
                               standard_name = "land_area_fraction"),
                  areacella = list(data = area, unit = "m2",
                                   long_name = "grid cell area",
                                   standard_name = "cell_area")),
             grid$lon, grid$lat)
