################################################################################
# Convert the gridded crop yields of Cao et al. (2025) to ILAMB reference data
#
# Usage:
#   Rscript cao25_to_ilamb.R [outdir]
#
# Reads the original annual GeoTIFFs of 5-arcmin yields in kg ha-1 in
# /p/projects/macmit/data/reference_crop_yield/original_dataset/Cao25_5min_19822015/<Crop>/<Crop><year>.tif
# (1982-2015) and writes <outdir>/yield_<crop>.nc in ILAMB format (default
# outdir: /p/projects/lpjml/reference_data/iLAMB/yield/Cao2025). The GeoTIFFs
# cover the domain in which the crop is mapped, with NaN outside, and their
# grid is not aligned with the 5-arcmin grid anchored at -180 degree. The
# 0.5 degree cells of the ILAMB grid therefore take the mean of the 5-arcmin
# cells whose centres fall into them, cell by cell. These are gridded
# comparisons, unlike the CY-Bench and FAOSTAT sites (../documentation.md).
#
# needs: terra, ncdf4
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

script <- sub("--file=", "", grep("--file=", commandArgs(FALSE), value = TRUE))
source(file.path(dirname(script), "..", "convert", "ilamb_ncdf.R"))
suppressMessages(library(terra))

args <- commandArgs(trailingOnly = TRUE)
indir <- "/p/projects/macmit/data/reference_crop_yield/original_dataset/Cao25_5min_19822015"
outdir <- if (length(args) > 0) args[1] else
  "/p/projects/lpjml/reference_data/iLAMB/yield/Cao2025"
crops <- c("wheat", "rice", "maize", "soybean")
years <- 1982:2015

# cell centres of the 0.5 degree target grid, latitude ascending
lon <- seq(-179.75, 179.75, by = 0.5)
lat <- seq(-89.75, 89.75, by = 0.5)
cell_area <- calc_cellarea(lat, return_unit = "ha")

attrs <- list(
  source = paste0("https://data.mendeley.com/datasets/hg8wzgx4yp/3, ",
                  "5-arcmin GeoTIFFs aggregated to 0.5 degree in ", indir),
  references = paste0(
    "Cao, J. et al. (2025): Mapping global yields of four major crops at ",
    "5-minute resolution from 1982 to 2015 using multi-source data and ",
    "machine learning. Scientific Data, 12, 357, doi:10.1038/s41597-025-04650-4"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "cao25_to_ilamb.R"))
)

for (crop in crops) {
  # directory and file names of the dataset start with a capital
  name <- paste0(toupper(substring(crop, 1, 1)), substring(crop, 2))
  yield <- array(NA_real_, dim = c(length(lon), length(lat), length(years)))
  for (i in seq_along(years)) {
    file <- file.path(indir, name, paste0(name, years[i], ".tif"))
    if (!file.exists(file)) {
      stop("missing input file: ", file)
    }
    tif <- rast(file)
    # values(tif) [row = latitude from north to south, col = longitude] in
    # kg ha-1; centres of the 5-arcmin cells, nearest 0.5 degree centre
    values <- as.vector(t(values(tif) / 1000))
    i_lon <- round((xmin(tif) + (seq_len(ncol(tif)) - 0.5) * xres(tif) -
                      lon[1]) / 0.5) + 1L
    i_lat <- round((ymax(tif) - (seq_len(nrow(tif)) - 0.5) * yres(tif) -
                      lat[1]) / 0.5) + 1L
    group <- as.vector(t(outer(i_lat, i_lon, \(la, lo) (la - 1L) * 720L + lo)))
    stopifnot(all(group >= 1L), all(group <= 720L * 360L))
    valid <- !is.na(values)
    sums <- rowsum(values[valid], group[valid])
    counts <- rowsum(rep(1, sum(valid)), group[valid])
    at <- as.integer(row.names(sums))
    stopifnot(identical(at, as.integer(row.names(counts))))
    # [lon, lat], NA where the file has no 5-arcmin cells in the cell
    cell <- matrix(NA_real_, length(lon), length(lat))
    cell[at] <- sums[, 1] / counts[, 1]
    # a yield of zero is not an observation, it would drag comparisons down
    cell[cell == 0] <- NA
    yield[, , i] <- cell
  }

  file <- file.path(outdir, paste0("yield_", crop, ".nc"))
  write_grid(file, paste0("yield_", crop), yield, lon, lat,
             year_bounds(years), "t ha-1",
             paste(crop, "yield (per harvested area)"),
             c(title = paste("Cao et al. (2025)", crop, "yield 1982-2015"),
               attrs))
  # area-weighted mean over the cells with yields, and their centre, as
  # checks of the grid orientation: the maize belt is in the north
  valid <- !is.na(yield)
  w <- rep(rep(cell_area, each = length(lon)), times = length(years))
  lat_wgs <- rep(rep(lat, each = length(lon)), times = length(years))
  cat(file, ": yield", round(sum(yield[valid] * w[valid]) / sum(w[valid]), 2),
      "t/ha, centre", round(sum(lat_wgs[valid] * w[valid]) / sum(w[valid]), 1),
      "deg\n")
}
