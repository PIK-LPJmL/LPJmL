################################################################################
# Convert the ESA CCI Land Cover PFT maps at 0.5 degree to ILAMB reference data
#
# Usage:
#   Rscript esacci_to_ilamb.R [outdir]
#
# Reads the ESA CCI Land Cover PFT maps v2.0.8 (Harper et al. 2023), averaged
# from 300 m to 0.5 degree for the LPJmL calibration, in
# /p/projects/lpjml/reference_data/vegetation_distribution: per year a matrix
# harper_data [cell, cover type] in % of the full grid cell, with the cells of
# the LPJmL grid (grid_file) in the same order. Writes <outdir>/ESACCI/<var>.nc
# (default outdir: /p/projects/lpjml/reference_data/iLAMB/landCoverFrac),
# yearly:
# - treeFracBE, treeFracBD, treeFracNE, treeFracND: broadleaved/needleleaved
#   evergreen/deciduous trees plus the shrubs of the same type, because LPJmL
#   has no shrub PFTs; as in Harper_processed/pft_distribution.R there
# - treeFrac: sum of the four
# Bare ground is not written: LPJmL's unvegetated natural land includes the
# ice sheets, which ESA CCI keeps apart from BARE as SNOWICE
# (../documentation.md).
# All in % of the land and inland water area of the cell (100 - WATER_OCEAN),
# the area that LPJmL's stand fractions refer to (terr_area), for cells with at
# least min_land of it. pft_distribution.R divides by 100 - BUILT instead,
# which keeps the ocean in the area. The 2010 file has an older layout without
# WATER_OCEAN, which is WATER - INLAND-WATER there.
# ../convert/convert_fpc.R computes the same variables from LPJmL's fpc output.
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
indir <- "/p/projects/lpjml/reference_data/vegetation_distribution"
grid_file <- "/p/projects/lpjml/inputs/public_standard/grid.clm.json"
outdir <- if (length(args) > 0) args[1] else
  "/p/projects/lpjml/reference_data/iLAMB/landCoverFrac"
years <- 1992:2019 # the benchmark runs end in 2019
min_land <- 1 # minimum land and inland water area of the cell in %

# ILAMB variable: ESA CCI cover types
esacci <- list(treeFrac = c("TREES-BE", "SHRUBS-BE", "TREES-BD", "SHRUBS-BD",
                            "TREES-NE", "SHRUBS-NE", "TREES-ND", "SHRUBS-ND"),
               treeFracBE = c("TREES-BE", "SHRUBS-BE"),
               treeFracBD = c("TREES-BD", "SHRUBS-BD"),
               treeFracNE = c("TREES-NE", "SHRUBS-NE"),
               treeFracND = c("TREES-ND", "SHRUBS-ND"))
long_names <- c(treeFrac = "tree and shrub cover",
                treeFracBE = "broadleaved evergreen tree and shrub cover",
                treeFracBD = "broadleaved deciduous tree and shrub cover",
                treeFracNE = "needleleaved evergreen tree and shrub cover",
                treeFracND = "needleleaved deciduous tree and shrub cover")
attrs <- list(
  title = "ESA CCI Land Cover PFT maps v2.0.8 at 0.5 degree",
  source = paste0(indir, ", averaged from 300 m for the LPJmL calibration; ",
                  "shrubs added to the trees of the same type"),
  references = paste0(
    "Harper, K. L. et al. (2023): A 29-year time series of annual 300 m ",
    "resolution plant-functional-type maps for climate models. Earth System ",
    "Science Data, 15, 1465-1499, doi:10.5194/essd-15-1465-2023"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "esacci_to_ilamb.R"))
)

# position [lon, lat] of each cell in the 0.5 degree grid, latitude ascending
lon <- seq(-179.75, 179.75, by = 0.5)
lat <- seq(-89.75, 89.75, by = 0.5)
coords <- read_io(grid_file, silent = TRUE)$data[, 1, ] # bands: lon, lat
pos <- cbind(round((coords[, 1] - lon[1]) / 0.5) + 1,
             round((coords[, 2] - lat[1]) / 0.5) + 1)

data <- lapply(esacci, function(x) {
  array(NA_real_, c(length(lon), length(lat), length(years)))
})
for (i in seq_along(years)) {
  file <- file.path(indir, paste0("harper_pfts_0.5degree_", years[i], ".RDATA"))
  env <- new.env()
  load(file, envir = env)
  cover <- env$harper_data
  stopifnot(nrow(cover) == nrow(pos))
  if ("WATER_OCEAN" %in% colnames(cover)) {
    ocean <- cover[, "WATER_OCEAN"]
  } else {
    # older layout (2010): WATER is inland water and ocean
    ocean <- cover[, "WATER"] - cover[, "INLAND-WATER"]
  }
  land <- 100 - ocean
  for (name in names(esacci)) {
    total <- rowSums(cover[, esacci[[name]], drop = FALSE])
    data[[name]][cbind(pos, i)] <- ifelse(land >= min_land,
                                          total / land * 100, NA)
  }
}
for (name in names(esacci)) {
  write_grid(file.path(outdir, "ESACCI", paste0(name, ".nc")), name,
             data[[name]], lon, lat, year_bounds(years), "%",
             paste(long_names[[name]],
                   "in % of the land and inland water area"),
             attrs)
}
