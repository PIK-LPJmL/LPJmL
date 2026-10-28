################################################################################
# Convert the crop yields of Monfreda et al. (2008) to ILAMB reference data
#
# Usage:
#   Rscript monfreda_to_ilamb.R [outdir]
#
# Reads the 0.5 degree production and harvested area in
# /p/projects/lpjml/reference_data/yield/monfreda_2008/Rdata/05deg/<crop>/
# (see the README there) and writes <outdir>/yield_<crop>.nc in ILAMB format
# (default outdir: /p/projects/lpjml/reference_data/iLAMB/yield/Monfreda2008).
# The yield is production / harvested area in t fresh matter per ha, as
# reported by FAO, for cells with a harvested area of at least min_frac of the
# cell area; tiny areas give unrealistic yields. ../convert/convert_pft_harvestc.R
# computes the matching LPJmL yields; keep min_frac and the crops in sync with
# it.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

script <- sub("--file=", "", grep("--file=", commandArgs(FALSE), value = TRUE))
source(file.path(dirname(script), "..", "convert", "ilamb_ncdf.R"))

args <- commandArgs(trailingOnly = TRUE)
indir <- "/p/projects/lpjml/reference_data/yield/monfreda_2008/Rdata/05deg"
outdir <- if (length(args) > 0) args[1] else
  "/p/projects/lpjml/reference_data/iLAMB/yield/Monfreda2008"
crops <- c("wheat", "rice", "maize", "soybean")
min_frac <- 0.001

# Monfreda et al. (2008) describe the data as circa 2000 (1997-2003 statistics)
bounds <- cbind(year_bounds(1997)[, 1], year_bounds(2003)[, 2])

# cell centres and areas of the 0.5 degree grid, latitude ascending
lon <- seq(-179.75, 179.75, by = 0.5)
lat <- seq(-89.75, 89.75, by = 0.5)
cell_area <- calc_cellarea(lat, return_unit = "ha")

attrs <- list(
  source = paste0(
    "http://www.earthstat.org/ HarvestedAreaYield175Crops_Geotiff, ",
    "aggregated to 0.5 degree in ", indir, "; yield = production / ",
    "harvested area for cells with harvested area >= ", min_frac,
    " of the cell area"
  ),
  references = paste0(
    "Monfreda, C., Ramankutty, N. and Foley, J. A. (2008): Farming the ",
    "planet: 2. Geographic distribution of crop areas, yields, physiological ",
    "types, and net primary production in the year 2000. Global ",
    "Biogeochemical Cycles, 22, GB1022, doi:10.1029/2007GB002947"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "monfreda_to_ilamb.R"))
)

for (crop in crops) {
  load(file.path(indir, crop, "production_harvestedarea_yield.Rdata"))
  # matrices are [lon, lat] with latitude from north to south
  prod <- prod05[, rev(seq_len(ncol(prod05)))]
  area <- area05[, rev(seq_len(ncol(area05)))]
  frac <- sweep(area, 2, cell_area, "/")
  yield <- ifelse(!is.na(frac) & frac >= min_frac, prod / area, NA)
  file <- file.path(outdir, paste0("yield_", crop, ".nc"))
  write_grid(file, paste0("yield_", crop), yield, lon, lat, bounds, "t ha-1",
             paste(crop, "yield (fresh matter per harvested area)"),
             c(title = paste("Monfreda et al. (2008)", crop,
                             "yield circa 2000"), attrs))
  cat(file, ": global yield",
      round(sum(prod[!is.na(yield)]) / sum(area[!is.na(yield)]), 2), "t/ha\n")
}
