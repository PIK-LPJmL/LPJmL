################################################################################
# Convert the national crop yields of FAOSTAT to ILAMB reference data
#
# Usage:
#   Rscript faostat_to_ilamb.R [outdir] [indir]
#
# Reads FAOSTAT QCL (https://www.fao.org/faostat/en/#data/QCL), the bulk file
# Production_Crops_Livestock_E_All_Data_(Normalized).zip from
# https://bulks-faostat.fao.org/production/, in indir (default
# /p/projects/lpjml/reference_data/yield/faostat). The current file is
# downloaded into indir at every run; when the download fails, the newest
# snapshot QCL_<date>.zip in indir is used instead. Writes
# <outdir>/yield_<crop>.nc in ILAMB format (default outdir:
# /p/projects/lpjml/reference_data/iLAMB/yield/FAOSTAT). Each crop becomes one
# file with the yields as data sites: one site per country at its centre, one
# time step per year, values in t per ha. Regional aggregates, historical
# entities whose territory no longer exists, and the China subareas (kept as
# the "China" total, which matches its ISO3 geometry) are dropped; countries
# without yield data for a crop are skipped with a warning. A sidecar file
# <outdir>/sites_<crop>.csv lists for every site of the netCDF file, in the
# order of its site dimension, the ISO3 code, the FAOSTAT area name, the
# coordinates and the mean harvest area, which ../site_series.R uses as the
# weight of the mean of all countries. The flags of the values (A official
# figure, E FAO estimate, X from an external organization) are collected, per
# crop and site, in <outdir>/flags_<crop>.csv; all values are converted
# regardless of them. The matching LPJmL yields are computed by
# ../convert/convert_pft_harvestc.R (wheat from temperate cereals); keep the
# crops in sync with it.
#
# Needs the unzip and grep commands (to filter the 545 MB csv inside the zip
# while reading it) and the R packages data.table, ncdf4 and sf.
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
suppressMessages(library(data.table))
suppressMessages(library(sf))

args <- commandArgs(trailingOnly = TRUE)
outdir <- if (length(args) > 0) args[1] else
  "/p/projects/lpjml/reference_data/iLAMB/yield/FAOSTAT"
indir <- if (length(args) > 1) args[2] else
  "/p/projects/lpjml/reference_data/yield/faostat"
# FAOSTAT QCL item codes of the crops to convert, with their names (item
# 131) in QCL of the download used. Extend to add more crops, e.g. the other
# codes and names from the ItemCodes.csv in the zip, and note that the names,
# unlike the codes, do change between QCL revisions
items <- c("15" = "wheat", "27" = "rice", "56" = "maize", "236" = "soybean")
boundary_file <- paste0("/p/projects/macmit/data/reference_crop_yield/",
                        "original_dataset/Global boundary shapefile/",
                        "world-administrative-boundaries.shp")

# FAOSTAT areas that cannot be sites: historical entities whose territory no
# longer exists, and the China subareas, whose total ("China", code 351) also
# includes Hong Kong and Macao and therefore matches the ISO3 geometry CHN
# better than "China, mainland" does
dropped_areas <- c("Belgium-Luxembourg", "Czechoslovakia", "Ethiopia PDR",
                   "Serbia and Montenegro", "Sudan (former)", "USSR",
                   "Yugoslav SFR", "China, mainland", "China, Hong Kong SAR",
                   "China, Macao SAR", "China, Taiwan Province of")

# FAOSTAT area names that the boundary shapefile (world-administrative-
# boundaries from public.opendatosoft.com) lists under another name
iso_map <- c(
  "Antigua and Barbuda" = "ATG",
  "Bolivia (Plurinational State of)" = "BOL",
  "Bosnia and Herzegovina" = "BIH",
  "Cabo Verde" = "CPV",
  "Czechia" = "CZE",
  "Eswatini" = "SWZ",
  "Libya" = "LBY",
  "Netherlands (Kingdom of the)" = "NLD",
  "North Macedonia" = "MKD",
  "Palestine" = "PSE",
  "Republic of Moldova" = "MDA",
  "Réunion" = "REU",
  "Türkiye" = "TUR",
  "United Kingdom of Great Britain and Northern Ireland" = "GBR",
  "Venezuela (Bolivarian Republic of)" = "VEN",
  "Viet Nam" = "VNM"
)

# The bulk file as a snapshot QCL_<date>.zip in indir: freshly downloaded if
# the download succeeds, otherwise the newest snapshot there
bulk_file <- local({
  dir.create(indir, showWarnings = FALSE, recursive = TRUE)
  url <- paste0("https://bulks-faostat.fao.org/production/",
                "Production_Crops_Livestock_E_All_Data_(Normalized).zip")
  zip_file <- file.path(indir, paste0("QCL_", format(Sys.Date()), ".zip"))
  if (!file.exists(zip_file)) {
    cat("downloading", url, "\n")
    ok <- system2("curl", c("-s", "-S", "--fail", "-o", shQuote(zip_file),
                            shQuote(url)))
    # a snapshot is kept only if it is the zip it claims to be
    if (ok != 0 || system2("unzip", c("-qq", "-t", shQuote(zip_file))) != 0) {
      warning("download failed, falling back to a snapshot")
      unlink(zip_file)
      zip_file <- ""
    }
  }
  if (zip_file == "") {
    snapshots <- sort(list.files(indir, "^QCL_.*\\.zip$"))
    if (length(snapshots) == 0) {
      stop("no FAOSTAT QCL file in ", indir, " and download failed")
    }
    zip_file <- file.path(indir, snapshots[length(snapshots)])
    cat("using snapshot", zip_file, "\n")
  }
  zip_file
})

attrs <- list(
  title = paste0("FAOSTAT national crop yields, one site per country at its ",
                 "centre"),
  source = paste0(
    "https://www.fao.org/faostat/en/#data/QCL, from ", basename(bulk_file),
    " as downloaded to ", indir, "; yields divided by 1000 from kg/ha to ",
    "t/ha, at the centres of ", boundary_file
  ),
  references = paste0(
    "FAO: FAOSTAT - Crops and livestock products. Food and Agriculture ",
    "Organization of the United Nations, Rome, https://www.fao.org/faostat/"
  ),
  history = paste(format(Sys.time()),
                  paste0("created with benchmark/ilamb_utils/reference_data/",
                         "faostat_to_ilamb.R"))
)

# Centre of every country of the boundary shapefile (some countries have
# several features, e.g. the West Bank and the Gaza Strip), as data.frame
# iso3, lon, lat sorted by iso3
country_centres <- function(boundary_file) {
  sh <- sf::st_read(boundary_file, quiet = TRUE)
  iso3 <- sort(unique(sh$iso3))
  pts <- lapply(iso3, function(iso) {
    # GEOS warns that point_on_surface is only exact in projected coordinates;
    # in degrees it is still a point inside the country, good enough for the
    # 0.5 degree grid cells ILAMB compares at
    suppressWarnings(sf::st_point_on_surface(
      sf::st_combine(sf::st_geometry(sh[sh$iso3 == iso, ]))))
  })
  xy <- do.call(rbind, lapply(pts, sf::st_coordinates))
  data.frame(iso3 = iso3, lon = xy[, "X"], lat = xy[, "Y"],
             stringsAsFactors = FALSE)
}

# Yield rows of the crops, from the bulk file: only the Yield element of crops
# (code 5412, kg per ha) is read out of the 545 MB csv with grep. FAOSTAT's
# regional aggregates (area codes from 5000, from World to small island
# groupings) are dropped by code, the other dropped areas by name. With the
# header consumed by grep's filtering, the columns are named here; the M49 and
# CPC codes (unused) carry an apostrophe that the shell quoting is built for.
read_yield <- function(zip_file) {
  # an empty column name skips a column
  columns <- c("area_code", "", "area", "item_code", "", "item",
               "element_code", "element", "", "year", "unit", "value",
               "flag", "note")
  cmd <- paste("unzip -p", shQuote(zip_file),
               shQuote("Production_Crops_Livestock_E_All_Data_(Normalized).csv"),
               "| tail -n +2 | grep '\"5412\",\"Yield\"'")
  dat <- data.table::fread(cmd = cmd, col.names = columns,
                           showProgress = FALSE)
  # the quoted codes are read as integers, names(items) are character
  dat[, item_code := as.character(item_code)]
  dat[, value := suppressWarnings(as.numeric(value))]
  extra <- unique(dat[area_code < 5000 & !is.na(value) &
                      !area %in% dropped_areas &
                      !item_code %in% names(items),
                      .(item_code, item)])
  if (nrow(extra) > 0) {
    warning("crop yields not converted, extend the items map: ",
            paste(extra$item_code, extra$item, collapse = ", "))
  }
  dat[area_code < 5000 & !is.na(value) & !area %in% dropped_areas &
        item_code %in% names(items)]
}

# Harvested areas (element 5312, ha) of the crops, for the weights of the
# site series in ../site_series.R
read_areas <- function(zip_file) {
  columns <- c("area_code", "", "area", "item_code", "", "item",
               "element_code", "element", "", "year", "unit", "value",
               "flag", "note")
  cmd <- paste("unzip -p", shQuote(zip_file),
               shQuote("Production_Crops_Livestock_E_All_Data_(Normalized).csv"),
               "| tail -n +2 | grep '\"5312\",\"Area harvested\"'")
  dat <- data.table::fread(cmd = cmd, col.names = columns,
                           showProgress = FALSE)
  dat[, item_code := as.character(item_code)]
  dat[, value := suppressWarnings(as.numeric(value))]
  dat[area_code < 5000 & unit == "ha" & !is.na(value) & value > 0 &
        !area %in% dropped_areas & item_code %in% names(items)]
}

dat <- read_yield(bulk_file)
areas <- read_areas(bulk_file)
country_iso3 <- local({
  sh <- sf::st_read(boundary_file, quiet = TRUE)
  iso3 <- sh$iso3[match(dat$area, sh$name)]
  known <- dat$area %in% names(iso_map)
  iso3[is.na(iso3) & known] <- iso_map[dat$area[is.na(iso3) & known]]
  unknown <- unique(dat$area[is.na(iso3)])
  if (length(unknown) > 0) {
    stop("no country code for: ", paste(unknown, collapse = ", "))
  }
  iso3 <- setNames(iso3, dat$area)
  iso3[!duplicated(names(iso3))]   # one entry per area
})
centres <- country_centres(boundary_file)

for (code in names(items)) {
  crop <- unname(items[code])
  s <- dat[item_code == code]
  if (nrow(s) == 0) {
    warning("no yield data for item ", code, " (", crop, "), skipped")
    next
  }
  if (anyDuplicated(paste(s$area, s$year))) {
    stop("unexpected duplicate rows for ", crop, ", FAOSTAT changed its file")
  }
  # One site per country, sorted by ISO3 code
  site <- sort(unique(country_iso3[s$area]))
  years <- min(s$year):max(s$year)
  values <- matrix(NA_real_, nrow = length(years), ncol = length(site),
                   dimnames = list(time = as.character(years), site = site))
  values[cbind(match(s$year, years), match(country_iso3[s$area], site))] <-
    s$value / 1000
  match_site <- match(site, centres$iso3)
  if (anyNA(match_site)) {
    stop("no centre in the boundary shapefile for: ",
         paste(site[is.na(match_site)], collapse = ", "))
  }
  file <- file.path(outdir, paste0("yield_", crop, ".nc"))
  write_sites(file, paste0("yield_", crop), values, centres$lat[match_site],
              centres$lon[match_site], year_bounds(years), "t ha-1",
              paste(crop, "yield (fresh matter per harvested area)"), attrs)
  cat(file, ":", length(site), "countries,", min(years), "-", max(years),
      "; mean yield", round(mean(values, na.rm = TRUE), 2), "t/ha\n")

  # Sidecar of the netCDF file for ../site_series.R: one row per site, in the
  # order of the site dimension, with the FAOSTAT area name and the mean
  # harvested area of the crop over the reported years.
  meta_file <- file.path(outdir, paste0("sites_", crop, ".csv"))
  area_mean <- tapply(areas[item_code == code, value],
                      areas[item_code == code, area], mean)
  write.csv(data.frame(
    site = seq_along(site), adm_id = site,
    country = names(country_iso3)[match(site, country_iso3)],
    lat = centres$lat[match_site], lon = centres$lon[match_site],
    area = as.numeric(area_mean[names(country_iso3)[match(site, country_iso3)]])),
    meta_file, row.names = FALSE)

  # Flags of the values, for documentation: A official figure, E FAO estimate,
  # X from an external organization (see the Flags.csv in the bulk file); all
  # flagged values are currently converted, so the flags are only reported here
  flags <- s[flag != "", c("area", "year", "flag")]
  flags$area <- country_iso3[flags$area]
  flags_file <- file.path(outdir, paste0("flags_", crop, ".csv"))
  write.csv(flags[order(area, year), ], flags_file, row.names = FALSE)
  cat(meta_file, ":", length(site), "countries;", flags_file, ":", nrow(flags),
      "flagged values (",
      paste(names(table(flags$flag)), table(flags$flag), sep = " ",
            collapse = ", "), ")\n")
}
