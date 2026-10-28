################################################################################
# Write the tree cover reference data for ILAMB, called by hansen_to_ilamb.sh
#
# Usage:
#   Rscript hansen_to_ilamb.R <workdir> <outdir>
#
# Reads the 0.5 degree averages that hansen_to_ilamb.sh made with gdalwarp and
# writes <outdir>/Hansen2013/treeFrac.nc, the tree cover in 2000 of Hansen et
# al. (2013) in % of the land and inland water area of the cell, for cells with
# at least min_land of it.
# ../convert/convert_fpc.R computes the same variable from LPJmL's fpc output.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

script <- sub("--file=", "", grep("--file=", commandArgs(FALSE), value = TRUE))
source(file.path(dirname(script), "..", "convert", "ilamb_ncdf.R"))
args <- commandArgs(TRUE)
workdir <- args[1]
outdir <- args[2]
min_land <- 1 # minimum land and inland water area of the cell in %

hansen_attrs <- list(
  title = paste("Tree cover in 2000 of Global Forest Change 2023 v1.11,",
                "averaged to 0.5 degree"),
  source = paste0(
    "https://storage.googleapis.com/earthenginepartners-hansen/GFC-2023-v1.11/",
    ", 30 m, canopy closure of vegetation taller than 5 m"
  ),
  references = paste0(
    "Hansen, M. C. et al. (2013): High-resolution global maps of 21st-century ",
    "forest cover change. Science, 342, 850-853, doi:10.1126/science.1244693"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "hansen_to_ilamb.sh"))
)

# data [lon, lat] of a NetCDF file written by gdalwarp, latitude ascending: the
# variable is Band1 for GeoTIFF sources
read_band <- function(file) {
  nc <- ncdf4::nc_open(file)
  on.exit(ncdf4::nc_close(nc))
  name <- names(nc$var)[sapply(nc$var, function(v) {
    all(c("lon", "lat") %in% sapply(v$dim, `[[`, "name"))
  })]
  lat <- ncdf4::ncvar_get(nc, "lat")
  data <- matrix(ncdf4::ncvar_get(nc, name), nrow = length(nc$dim$lon$vals))
  list(lon = ncdf4::ncvar_get(nc, "lon"), lat = sort(lat),
       data = data[, order(lat)])
}

# Tree cover in % of the land and inland water area. With n0, n1 and n2 the
# numbers of 30 m pixels with datamask 0 (ocean), 1 (land) and 2 (inland
# water) in a 0.5 degree cell, hansen_to_ilamb.sh averaged:
# - treecover2000 over all pixels: sum of the tree cover / (n0 + n1 + n2),
#   since it is 0 on ocean and inland water
# - datamask over all pixels (datamask_all): (n1 + 2 n2) / (n0 + n1 + n2)
# - datamask without value 0 (datamask_valid): (n1 + 2 n2) / (n1 + n2)
# One average of datamask cannot give the share of land and inland water,
# because inland water counts 2. In the ratio of the two the numerator cancels:
# datamask_all / datamask_valid = (n1 + n2) / (n0 + n1 + n2). The tree cover
# divided by this share is the sum of the tree cover / (n1 + n2), i.e. in % of
# the land and inland water area. Cells with ocean only (no valid pixels) get
# land = 0 and are missing values (min_land).
tree <- read_band(file.path(workdir, "hansen_05", "treecover2000.nc"))
dm_all <- read_band(file.path(workdir, "hansen_05", "datamask_all.nc"))$data
dm_valid <- read_band(file.path(workdir, "hansen_05", "datamask_valid.nc"))$data
land <- ifelse(!is.na(dm_valid) & dm_valid > 0, dm_all / dm_valid * 100, 0)
write_grid(file.path(outdir, "Hansen2013", "treeFrac.nc"), "treeFrac",
           ifelse(land >= min_land, tree$data / land * 100, NA),
           tree$lon, tree$lat, year_bounds(2000),
           "%", "tree cover in % of the land and inland water area",
           hansen_attrs)
