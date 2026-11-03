################################################################################
# Convert the subnational crop yields of CY-Bench to ILAMB reference data
#
# Usage:
#   Rscript cybench_to_ilamb.R [outdir]
#
# Reads the CY-Bench v1 data in
# /p/projects/macmit/data/reference_crop_yield/original_dataset/CYBench (see
# https://zenodo.org/records/15008945): the files cybench-data/<crop>/<country>
# /yield_<crop>_<country>.csv with the reported yield per administrative region
# and harvest year, and the region centroids in centroids/<country>/<country>
# .shp/.dbf, and writes <outdir>/yield_<crop>.nc in ILAMB format (default
# outdir: /p/projects/lpjml/reference_data/iLAMB/yield/CYBench). Each crop
# becomes one file with the yields as data sites: one site per region at its
# centroid, one time step per year, values in t per ha as reported. Regions
# without yield data or without a centroid are skipped with a warning; where a
# region and year have several rows (white and yellow maize in Mexico), the
# yield is the mean weighted by the harvest area. A sidecar file
# <outdir>/sites_<crop>.csv lists for every site of the netCDF file, in the
# order of its site dimension, the region id, the country and the mean harvest
# area, which ../site_series.R uses to average the sites into countries. The
# matching LPJmL yields yield_maize and yield_wheat are computed by
# ../convert/convert_pft_harvestc.R
# (wheat from temperate cereals); keep the crops in sync with it.
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

script <- sub("--file=", "", grep("--file=", commandArgs(FALSE), value = TRUE))
if (length(script) == 0) {
  # not run by Rscript but sourced: take the file name from the frame of
  # source()
  script <- sys.frames()[[1]]$filename
}
source(file.path(dirname(script), "..", "convert", "ilamb_ncdf.R"))

args <- commandArgs(trailingOnly = TRUE)
indir <- "/p/projects/macmit/data/reference_crop_yield/original_dataset/CYBench"
outdir <- if (length(args) > 0) args[1] else
  "/p/projects/lpjml/reference_data/iLAMB/yield/CYBench"
crops <- c("maize", "wheat")

attrs <- list(
  title = paste0("CY-Bench subnational crop yields, one site per ",
                 "administrative region at its centroid"),
  source = paste0(
    "https://zenodo.org/records/15008945, cybench-data/",
    "<crop>/<country>/yield_<crop>_<country>.csv as downloaded to ", indir,
    "; yields as reported, at the centroids of centroids/<country>"
  ),
  references = paste0(
    "Paudel, D. et al. (2025): CY-Bench: A comprehensive benchmark dataset ",
    "for sub-national crop yield forecasting. Earth System Science Data ",
    "Discussions, 2025, 1-28, doi:10.5194/essd-2025-83"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "cybench_to_ilamb.R"))
)

# Region ids and centroids of an ESRI point shapefile and its dBase attribute
# table, as data.frame adm_id, lon, lat. Both formats have fixed record
# layouts, so they are read with readBin and no geographic R package is needed.
# The .dbf field adm_id holds the region ids of the CSV files and its records
# are in the same order as the shape records of the .shp.
read_centroids <- function(shp_file) {
  # .shp: 100 byte header, then records with an 8 byte header (record number
  # and content length in 16 bit words, big endian) and content (shape type as
  # little endian int32, for type 1 "point" followed by lon and lat as little
  # endian doubles; type 0 is an empty record)
  shp <- readBin(shp_file, raw(), n = file.info(shp_file)$size)
  lon <- c()
  lat <- c()
  i <- 101L
  while (i + 27L <= length(shp)) {
    content_length <- readBin(shp[i + 4 + 0:3], "integer", 1, 4, endian = "big")
    shape_type <- readBin(shp[i + 8 + 0:3], "integer", 1, 4, endian = "little")
    if (shape_type == 1L) {
      lon <- c(lon, readBin(shp[i + 12 + 0:7], "double", 1, endian = "little"))
      lat <- c(lat, readBin(shp[i + 20 + 0:7], "double", 1, endian = "little"))
    } else if (shape_type != 0L) {
      stop("expected a point shapefile, found shape type ", shape_type,
           " in ", shp_file)
    }
    i <- i + 8L + 2L * content_length
  }
  # .dbf: 32 byte header (record count at 5-8, header length at 9-10, record
  # length at 11-12, little endian), then field descriptors of 32 bytes (name
  # at 1-11, field length at 17), then the records, each starting with a
  # deletion flag byte followed by the fixed-width fields
  dbf_file <- sub("\\.shp$", ".dbf", shp_file)
  dbf <- readBin(dbf_file, raw(), n = file.info(dbf_file)$size)
  n_rec <- readBin(dbf[5 + 0:3], "integer", 1, 4, endian = "little")
  header_length <- readBin(dbf[9 + 0:1], "integer", 1, 2, endian = "little")
  record_length <- readBin(dbf[11 + 0:1], "integer", 1, 2, endian = "little")
  adm_offset <- NA_integer_
  field_width <- NA_integer_
  offset <- 0L
  for (j in seq_len((header_length - 33L) %/% 32L)) {
    descriptor <- 32L + (j - 1L) * 32L   # name starts at descriptor + 1
    name <- dbf[descriptor + 1 + 0:10]
    field <- trimws(rawToChar(name[name != as.raw(0)]))
    if (field == "adm_id") {
      adm_offset <- offset
      field_width <- as.integer(dbf[descriptor + 17])
      break
    }
    offset <- offset + as.integer(dbf[descriptor + 17])
  }
  if (is.na(adm_offset)) stop("no field adm_id in ", dbf_file)
  adm_id <- character(n_rec)
  for (r in seq_len(n_rec)) {
    # first byte of the record is the deletion flag, fields start after it
    record <- header_length + (r - 1L) * record_length + 1L
    field <- dbf[record + 1L + adm_offset + seq_len(field_width) - 1L]
    adm_id[r] <- trimws(rawToChar(field[field != as.raw(0)]))
  }
  if (n_rec != length(lon)) {
    stop(length(lon), " shapes but ", n_rec, " records in ", shp_file)
  }
  data.frame(adm_id = adm_id, lon = lon, lat = lat, stringsAsFactors = FALSE)
}

# Yield per region and year: the rows as they are unless some region and year
# appears several times (the Mexico file separates white and yellow maize),
# which are combined into the mean yield weighted by the area, or the simple
# mean if no areas are available.
combine_regions <- function(adm_id, year, yield, area = NULL) {
  if (!anyDuplicated(paste(adm_id, year))) {
    return(data.frame(adm_id = adm_id, year = year, yield = yield,
                      stringsAsFactors = FALSE))
  }
  weight <- if (is.null(area)) rep(1, length(yield)) else
    ifelse(is.na(area), 0, area)
  rows <- split(seq_along(yield), list(adm_id = adm_id, year = year),
                drop = TRUE)
  do.call(rbind, lapply(rows, function(i) {
    w <- weight[i]
    yield <- if (sum(w) > 0) sum(yield[i][w > 0] * w[w > 0]) / sum(w[w > 0]) else
      mean(yield[i])
    data.frame(adm_id = adm_id[i[1]], year = year[i[1]], yield = yield,
               stringsAsFactors = FALSE)
  }))
}

for (crop in crops) {
  dat <- NULL      # long format: adm_id, year, yield of all countries
  centroids <- NULL
  countries <- NULL # long format: adm_id, country
  areas <- NULL     # long format: adm_id, year, harvest area
  n_country <- 0
  for (cc in sort(list.files(file.path(indir, "cybench-data", crop)))) {
    country <- file.path(indir, "cybench-data", crop, cc)
    if (!dir.exists(country)) next
    d <- read.csv(file.path(country, paste0("yield_", crop, "_", cc, ".csv")),
                  colClasses = c(adm_id = "character"))
    year <- suppressWarnings(as.integer(d$harvest_year))
    yield <- suppressWarnings(as.numeric(d$yield))
    keep <- !is.na(year) & !is.na(yield)
    if (!sum(keep)) {
      warning(cc, ": no yield data for ", crop, ", skipped")
      next
    }
    area <- if ("harvest_area" %in% names(d) && any(!is.na(d$harvest_area))) {
      d$harvest_area
    } else if ("planted_area" %in% names(d)) {
      d$planted_area
    }
    shp_file <- file.path(indir, "centroids", cc, paste0(cc, ".shp"))
    if (!file.exists(shp_file)) {
      warning(cc, ": no centroids for ", crop, ", skipped")
      next
    }
    cent <- read_centroids(shp_file)
    keep <- keep & d$adm_id %in% cent$adm_id
    n_missing <- sum(!keep) - sum(is.na(year) | is.na(yield))
    if (n_missing > 0) {
      warning(cc, ": ", n_missing, " rows of ", crop, " in regions without a",
              " centroid, skipped")
    }
    if (!sum(keep)) {
      warning(cc, ": no usable yield data for ", crop, ", skipped")
      next
    }
    rows <- combine_regions(d$adm_id[keep], year[keep], yield[keep],
                            if (is.null(area)) NULL else area[keep])
    dat <- rbind(dat, rows)
    centroids <- rbind(centroids, cent)
    countries <- rbind(countries, data.frame(
      adm_id = unique(d$adm_id[keep]), country = cc, stringsAsFactors = FALSE))
    if (!is.null(area)) {
      has_area <- keep & !is.na(area)
      if (any(has_area)) {
        areas <- rbind(areas, data.frame(
          adm_id = d$adm_id[has_area], year = year[has_area],
          area = area[has_area], stringsAsFactors = FALSE))
      }
    }
    n_country <- n_country + 1
  }
  if (is.null(dat)) {
    stop("no usable CY-Bench yield data for ", crop)
  }
  # One site per region, sorted by region id; the region ids are globally
  # unique as they start with the country code
  site <- sort(unique(dat$adm_id))
  years <- min(dat$year):max(dat$year)
  values <- matrix(NA_real_, nrow = length(years), ncol = length(site),
                   dimnames = list(time = as.character(years), site = site))
  values[cbind(match(dat$year, years), match(dat$adm_id, site))] <- dat$yield
  cent <- centroids[!duplicated(centroids$adm_id), ]
  match_site <- match(site, cent$adm_id)
  file <- file.path(outdir, paste0("yield_", crop, ".nc"))
  write_sites(file, paste0("yield_", crop), values, cent$lat[match_site],
              cent$lon[match_site], year_bounds(years), "t ha-1",
              paste(crop, "yield (fresh matter per harvested area)"), attrs)
  cat(file, ":", length(site), "sites in", n_country, "countries,",
      min(years), "-", max(years), "; mean yield",
      round(mean(values, na.rm = TRUE), 2), "t/ha\n")

  # Sidecar of the netCDF file for ../site_series.R: one row per site, in the
  # order of the site dimension, with the country of the region and its mean
  # harvest area over the years (summed over the rows of the same year, as for
  # the white and yellow maize of Mexico), as the weight of the country means
  area <- NA_real_
  if (!is.null(areas)) {
    per_year <- tapply(areas$area, list(adm_id = areas$adm_id,
                                        year = areas$year), sum)
    area_site <- rowMeans(per_year, na.rm = TRUE)[site]
    area[seq_along(site)] <- ifelse(is.na(area_site), NA_real_,
                                    as.numeric(area_site))
  }
  countries <- countries[!duplicated(countries$adm_id), ]
  meta_file <- file.path(outdir, paste0("sites_", crop, ".csv"))
  write.csv(data.frame(
    site = seq_along(site), adm_id = site,
    country = countries$country[match(site, countries$adm_id)],
    lat = cent$lat[match_site], lon = cent$lon[match_site], area = area),
    meta_file, row.names = FALSE)
  cat(meta_file, ":", length(unique(countries$country)), "countries\n")
}
