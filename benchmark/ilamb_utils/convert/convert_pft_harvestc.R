################################################################################
# Compute LPJmL crop yields comparable to Monfreda et al. (2008) for ILAMB
#
# Usage:
#   Rscript convert_pft_harvestc.R <pft_harvestc.bin.json> <outdir>
#
# Uses pft_harvestc (harvested carbon in gC per m2 of each crop functional type
# (CFT) stand, rainfed and irrigated) and cftfrac (fraction of the cell of each
# CFT). Writes <outdir>/yield_<crop>.nc, the annual yield in t fresh matter per
# ha of harvested area as Monfreda (../reference_data/monfreda_to_ilamb.R):
# - crops: wheat (temperate cereals), rice, maize, soybean (oil crops soybean)
# - yield = (Y_rf * f_rf + Y_ir * f_ir) / (f_rf + f_ir) of the rainfed (rf)
#   and irrigated (ir) yields Y and fractions f
# - unit conversion to that of the reference data: t ha-1 = gC m-2 / 0.45 /
#   dm * 0.01, with 0.45 gC per g dry matter (biomass2c in include/units.h)
#   and dm the dry matter fraction at standard moisture (list crops)
# - missing values where the crop covers less than min_frac of the cell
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
out_dir <- args[2]   # directory for the NetCDF file(s)

# LPJmL CFT (cft) and dry matter fraction (dm) of the Monfreda crops. dm is 1 -
# the water content in Müller et al. (2017, doi:10.5194/gmd-10-1403-2017),
# following Wirsenius (2000).
crops <- list(wheat = list(cft = "temperate cereals", dm = 0.88),
              rice = list(cft = "rice", dm = 0.87),
              maize = list(cft = "maize", dm = 0.88),
              soybean = list(cft = "oil crops soybean", dm = 0.91))
carbon_per_dm <- 0.45 # gC per g dry matter (biomass2c in include/units.h)
min_frac <- 0.001     # minimum crop fraction, as in monfreda_to_ilamb.R

# Band names, e.g. "rainfed rice" and "irrigated rice"
all_bands <- c()
for (crop in names(crops)) {
  all_bands <- c(all_bands,
                 paste("rainfed", crops[[crop]]$cft),
                 paste("irrigated", crops[[crop]]$cft))
}

# Harvest (LPJmLData object) and crop fractions (array [cell, time, band])
harvest <- read_io(meta_file, subset = list(band = all_bands), silent = TRUE)
cftfrac_file <- find_varfile(dirname(meta_file), "cftfrac")
cftfrac <- read_io(cftfrac_file, subset = list(band = all_bands),
                   silent = TRUE)$data

for (crop in names(crops)) {
  rainfed <- paste("rainfed", crops[[crop]]$cft)
  irrigated <- paste("irrigated", crops[[crop]]$cft)

  # Arrays [cell, time] of one band each
  cftfrac_rainfed <- cftfrac[, , rainfed]
  cftfrac_irrigated <- cftfrac[, , irrigated]
  harvest_rainfed <- harvest$data[, , rainfed]
  harvest_irrigated <- harvest$data[, , irrigated]

  # Yield weighted by the rainfed and irrigated fractions
  cftfrac_sum <- cftfrac_rainfed + cftfrac_irrigated
  yield <- (harvest_rainfed * cftfrac_rainfed +
              harvest_irrigated * cftfrac_irrigated) / cftfrac_sum
  # Missing (NA) where the crop covers less than min_frac
  yield[cftfrac_sum < min_frac] <- NA
  # gC m-2 -> t fresh matter ha-1
  yield <- yield / carbon_per_dm / crops[[crop]]$dm * 0.01

  name <- paste0("yield_", crop)
  write_ilamb(harvest, file.path(out_dir, paste0(name, ".nc")), name, "t ha-1",
              paste(crop, "yield (fresh matter per harvested area)"), yield)
}
