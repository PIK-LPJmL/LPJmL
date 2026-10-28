################################################################################
# Compute LPJmL land cover fractions comparable to ESA CCI and Hansen for ILAMB
#
# Usage:
#   Rscript convert_fpc.R <fpc.bin.json> <outdir>
#
# In the LPJmL output fpc, band 1 is the natural stand fraction of the cell
# (including wetlands), the other bands the foliage projective cover (FPC) of
# each PFT within the natural stand. Writes <outdir>/<variable>.nc in % of the
# cell area, for the variables of ../reference_data/esacci_to_ilamb.R:
# - treeFracBE, treeFracBD, treeFracNE, treeFracND: natural stand fraction
#   times the FPC of the broadleaved evergreen, broadleaved deciduous,
#   needleleaved evergreen and needleleaved deciduous tree PFTs (by band name)
# - treeFrac: sum of the four tree types
# The other PFTs (grasses, graminoids, mosses) are not compared, and neither
# is bare ground, see ../documentation.md. Like LPJmL's stand fractions, all
# values refer to LPJmL's cell area (coord.area, output terr_area): without
# ocean and with lakes and reservoirs, as the reference data.
# Reads 10 years at a time to limit the memory. Called by convert_outputs.sh.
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

# Tree types (ILAMB variables) and patterns of their PFT band names
tree_types <- c(treeFracBE = "broadleaved evergreen",
                treeFracBD = "broadleaved (raingreen|summergreen)",
                treeFracNE = "needleleaved evergreen",
                treeFracND = "needleleaved summergreen")
# ILAMB variables written, with descriptions
long_names <- c(treeFrac = "tree cover",
                treeFracBE = "broadleaved evergreen tree cover",
                treeFracBD = "broadleaved deciduous tree cover",
                treeFracNE = "needleleaved evergreen tree cover",
                treeFracND = "needleleaved deciduous tree cover")

# PFT band names (band 1 is the natural stand fraction)
band_names <- read_meta(meta_file)$band_names
pfts <- band_names[2:length(band_names)]

# Type of each PFT: its tree type (ILAMB variable), or "grass" for non-trees
types <- c()
for (pft in pfts) {
  matching <- c()
  for (type in names(tree_types)) {
    if (grepl(tree_types[[type]], pft)) {
      matching <- c(matching, type) # add type to vector
    }
  }
  if (length(matching) == 1) {
    types <- c(types, matching)
  } else if (grepl("tree", pft)) {
    stop("unknown tree type of ", pft)
  } else {
    types <- c(types, "grass")
  }
}

# Band 1 of all years, for the grid, time axis and years of the output
natural <- read_io(meta_file, subset = list(band = 1), silent = TRUE)
years <- unique(substr(dimnames(natural$data)$time, 1, 4)) # e.g. "1901"
cover <- list() # results [cell, year] per ILAMB variable

# 10 years at a time to limit the memory
for (first in seq(1, length(years), by = 10)) {
  last <- min(first + 9, length(years))
  chunk <- years[first:last]

  # Arrays [cell, time, band]
  fpc <- read_io(meta_file, subset = list(year = chunk), silent = TRUE)$data
  natural_frac <- fpc[, , 1]

  # Cover of the PFTs of a type, as fraction of the cell. PFT bands start at
  # band 2; rowSums(..., dims = 2) sums over the bands.
  pft_cover <- function(type) {
    type_bands <- 1 + which(types == type)
    fpc_sum <- rowSums(fpc[, , type_bands, drop = FALSE], dims = 2)
    natural_frac * fpc_sum
  }

  chunk_cover <- list()
  for (type in names(tree_types)) {
    chunk_cover[[type]] <- pft_cover(type)
  }
  chunk_cover$treeFrac <- chunk_cover$treeFracBE + chunk_cover$treeFracBD +
    chunk_cover$treeFracNE + chunk_cover$treeFracND

  # Append the years of this chunk as columns
  for (name in names(long_names)) {
    cover[[name]] <- cbind(cover[[name]], chunk_cover[[name]])
  }
}

# Write in %; natural provides the grid and time axis
for (name in names(long_names)) {
  write_ilamb(natural, file.path(out_dir, paste0(name, ".nc")), name, "%",
              paste(long_names[[name]], "in % of the cell area"),
              cover[[name]] * 100)
}
