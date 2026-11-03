################################################################################
# Add yield time series plots per country to an ILAMB report
#
# Usage:
#   Rscript site_series.R <build_dir> <model_dir> [<model_dir> ...]
#
# <build_dir> is the _build directory of a report created by ilamb_report.sh,
# the <model_dir>s are the report's MODELS/<name> directories. For the crops
# that exist both as reference sites in $ILAMB_DATA (CY-Bench per reporting
# region, FAOSTAT per country, both with their sites_<crop>.csv sidecars, see
# reference_data/) and as LPJmL yields yield_<crop>.nc in every model
# directory, this script
#
# - extracts the LPJmL yield of every reporting unit as the harvest-area
#   weighted mean over its grid cells (from the region polygons of CY-Bench
#   and the country boundaries for FAOSTAT), over the cells in which the crop
#   is simulated, weighted by the Monfreda areas circa 2000 - never only the
#   cell at the centroid, which for large units is land without the crop,
# - averages the units into countries weighted by their mean harvest area,
#   keeping only the years common to the reference and all model files,
# - plots the reference and LPJmL country time series, with the agreement
#   statistics per model in a corner of the panel that no line runs through,
#   into <build_dir>/sites/<reference>_yield_<crop>_series.png,
# - writes <build_dir>/sites/index.html, with the statistics of all panels in
#   a table above each figure that colors the models of a row on the
#   red-yellow-green scale of ILAMB, and links it from the report's
#   index.html, so the plots are reachable from the report.
#
# Called by ilamb_report.sh after ilamb-run has built the report; it works on
# the converted NetCDF files in MODELS, so it is unaffected by the deletion of
# the _build/*.nc analysis files. Crops with missing files are skipped with a
# warning, which is how runs without the pft_harvestc output are handled.
# Needs the R packages ncdf4 and sf (the latter for the grid cell joins, done
# once per grid).
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

suppressMessages(library(ncdf4))

args <- commandArgs(trailingOnly = TRUE)
if (length(args) < 2) {
  stop("usage: site_series.R <build_dir> <model_dir> [<model_dir> ...]")
}
build_dir <- args[1]
model_dirs <- args[-1]
model_names <- basename(model_dirs)
ilamb_data <- Sys.getenv("ILAMB_DATA", "/p/projects/lpjml/reference_data/iLAMB")
boundary_file <- paste0("/p/projects/macmit/data/reference_crop_yield/",
                        "original_dataset/Global boundary shapefile/",
                        "world-administrative-boundaries.shp")
polygons_dir <- paste0("/p/projects/macmit/data/reference_crop_yield/",
                       "original_dataset/CYBench/polygons")
monfreda_dir <- Sys.getenv("MONFREDA_05DEG",
                           paste0("/p/projects/lpjml/reference_data/yield/",
                                  "monfreda_2008/Rdata/05deg"))
plot_dir <- file.path(build_dir, "sites")

# Years of the time axis of a NetCDF file, taken from the start of its time
# bounds: 365-day years for the noleap calendar of the reference files, real
# calendar days for the standard calendar of the LPJmL files
years_of_time <- function(nc, calendar) {
  bounds <- ncvar_get(nc, "time_bnds")
  if (nrow(bounds) == 2) bounds <- t(bounds) # ncdf4 stores it as [nb, time]
  start <- bounds[, 1]
  if (calendar == "noleap") {
    return(1850L + as.integer(start %/% 365))
  }
  as.integer(format(as.Date("1850-01-01") + as.integer(round(start)), "%Y"))
}

# Values [site, time] of a site file, and its years
read_sites <- function(file, name) {
  nc <- nc_open(file)
  on.exit(nc_close(nc))
  list(data = ncvar_get(nc, name), years = years_of_time(nc, "noleap"))
}

# ISO3 codes of the country every cell of a lon/lat grid falls in, as a list
# of the ids matrix [lon, lat] and the (possibly longitude-shifted) grid
# coordinates; assigned once per grid with a point-in-polygon join of the
# cell centres against the boundary shapefile
cell_countries <- local({
  cached <- NULL
  function(grid_lon, grid_lat) {
    key <- list(length(grid_lon), grid_lon[c(1, length(grid_lon))],
                grid_lat[c(1, length(grid_lat))])
    if (is.null(cached$ids) || !identical(cached$key, key)) {
      suppressMessages(library(sf))
      # planar geometry on degrees: the spherical s2 engine rejects some of
      # the boundary polygons already when reading them
      suppressMessages(sf::sf_use_s2(FALSE))
      sh <- sf::st_read(boundary_file, quiet = TRUE)
      # grids in the 0-360 convention, if any, for the -180-180 shapefile
      if (any(grid_lon > 180)) {
        grid_lon <- (grid_lon + 180) %% 360 - 180
      }
      pts <- sf::st_as_sf(expand.grid(lon = grid_lon, lat = grid_lat),
                          coords = c("lon", "lat"), crs = sf::st_crs(sh))
      pts$nr <- seq_len(nrow(pts))
      # the planar-coordinates message is expected for lon/lat data;
      # overlapping maritime boundaries could assign a cell twice, keep the
      # first
      j <- suppressMessages(suppressWarnings(
        sf::st_join(pts, sh["iso3"], left = TRUE)))
      ids <- j$iso3[!duplicated(j$nr)]
      # expand.grid runs lon fastest, like the first dimension of the data
      cached <<- list(key = key, ids = matrix(ids, nrow = length(grid_lon)),
                      lon = grid_lon, lat = grid_lat)
    }
    cached
  }
})

# adm_id of the CY-Bench region every cell of a lon/lat grid falls in, as a
# list of the ids matrix [lon, lat] and the grid coordinates (see
# cell_countries), from the region polygons of every country under
# polygons_dir; cells elsewhere, and cells of a country outside its region
# polygons, are NA
cell_regions <- local({
  cached <- NULL
  function(grid_lon, grid_lat) {
    key <- list(length(grid_lon), grid_lon[c(1, length(grid_lon))],
                grid_lat[c(1, length(grid_lat))])
    if (is.null(cached$ids) || !identical(cached$key, key)) {
      suppressMessages(library(sf))
      # planar geometry on degrees, see cell_countries
      suppressMessages(sf::sf_use_s2(FALSE))
      # grids in the 0-360 convention, if any, for the -180-180 shapefiles
      if (any(grid_lon > 180)) {
        grid_lon <- (grid_lon + 180) %% 360 - 180
      }
      ids <- matrix(NA_character_, nrow = length(grid_lon),
                    ncol = length(grid_lat))
      for (cc in sort(list.files(polygons_dir))) {
        shp_file <- file.path(polygons_dir, cc, paste0(cc, ".shp"))
        if (!file.exists(shp_file)) next
        reg <- sf::st_read(shp_file, quiet = TRUE)
        # some of the CY-Bench region polygons have self-intersections
        reg <- sf::st_make_valid(reg)
        bb <- sf::st_bbox(reg)
        # only the cells within the bounding box of the country's regions
        i_lon <- which(grid_lon >= bb[["xmin"]] & grid_lon <= bb[["xmax"]])
        i_lat <- which(grid_lat >= bb[["ymin"]] & grid_lat <= bb[["ymax"]])
        if (length(i_lon) == 0 || length(i_lat) == 0) next
        pts <- sf::st_as_sf(expand.grid(lon = grid_lon[i_lon],
                                        lat = grid_lat[i_lat]),
                            coords = c("lon", "lat"), crs = sf::st_crs(reg))
        # overlapping region polygons could assign a cell twice, keep the
        # first; the planar-coordinates message is expected for lon/lat data
        pts$nr <- seq_len(nrow(pts))
        j <- suppressMessages(suppressWarnings(
          sf::st_join(pts, reg["adm_id"], left = TRUE)))
        j <- j[!duplicated(j$nr), ]
        # write back only the cells that fell in a polygon: the rest of the
        # bounding box is NA and would erase the ids written for countries
        # processed earlier whose bounding boxes overlap this one; locate the
        # rows by their number in the grid, not their position in j, which
        # the removal of duplicates above has shifted
        sel <- !is.na(j$adm_id)
        nr <- j$nr[sel]
        ids[cbind(i_lon[(nr - 1L) %% length(i_lon) + 1L],
                  i_lat[(nr - 1L) %/% length(i_lon) + 1L])] <- j$adm_id[sel]
      }
      cached <<- list(key = key, ids = ids, lon = grid_lon, lat = grid_lat)
    }
    cached
  }
})

# Monfreda harvest areas circa 2000, as the weight of the cell means: an
# equal-weighted mean over cells dilutes the yields of the areas that
# actually produce the crop (for US maize it is ~1 t ha-1 lower and clearly
# flatter than the area-weighted one that both references represent), loaded
# once per crop and grid, resampled to the grid by nearest cell
monfreda_area <- local({
  cached <- NULL
  function(crop, grid_lon, grid_lat) {
    file <- file.path(monfreda_dir, crop, "production_harvestedarea_yield.Rdata")
    if (!file.exists(file)) {
      warning("no Monfreda harvest areas for ", crop, " in ", monfreda_dir,
              ", cell means weighted equally")
      return(NULL)
    }
    key <- list(crop, grid_lon[c(1, length(grid_lon))],
                grid_lat[c(1, length(grid_lat))], length(grid_lon))
    if (is.null(cached$area) || !identical(cached$key, key)) {
      prod05 <- NULL # to be sure what load() defines
      area05 <- NULL
      load(file)
      # the stored matrix is [lon, lat] with latitude from north to south
      area05 <- area05[, rev(seq_len(ncol(area05)))]
      mon_lon <- seq(-179.75, 179.75, by = 0.5)
      mon_lat <- seq(-89.75, 89.75, by = 0.5)
      if (any(grid_lon > 180)) {
        grid_lon <- (grid_lon + 180) %% 360 - 180
      }
      i_lon <- vapply(grid_lon, function(x) which.min(abs(mon_lon - x)),
                      integer(1))
      i_lat <- vapply(grid_lat, function(x) which.min(abs(mon_lat - x)),
                      integer(1))
      cached <<- list(key = key, area = area05[i_lon, i_lat])
    }
    cached$area
  }
})

# Values [site, time] of a gridded file for every administrative unit: the
# harvest-area weighted mean over the cells that fall in the unit (the cells
# in which the gridded file has a value - yield files mask cells without the
# crop - weighted by their Monfreda harvest area, or equally weighted where
# those are not available), falling back to the nearest cell of the unit's
# centre (lat, lon) when no cell centre falls in it, as is the rule for units
# smaller than the grid. Units or years without any value are NA.
read_adms_from_grid <- function(file, name, adm_ids, adm_lat, adm_lon,
                                ids_fun, area_fun) {
  nc <- nc_open(file)
  on.exit(nc_close(nc))
  data <- ncvar_get(nc, name) # [lon, lat, time]
  grid <- ids_fun(nc$dim$lon$vals, nc$dim$lat$vals)
  ids <- as.vector(grid$ids)
  n_cell <- length(ids)
  n_lon <- length(grid$lon)
  area <- area_fun(nc$dim$lon$vals, nc$dim$lat$vals)
  # NULL (Monfreda not available) becomes all-zero, which makes the means
  # equal-weighted below
  area <- if (is.null(area)) rep(0, n_cell) else as.vector(area)
  i_lon <- vapply(adm_lon, function(x) which.min(abs(grid$lon - x)),
                  integer(1))
  i_lat <- vapply(adm_lat, function(x) which.min(abs(grid$lat - x)),
                  integer(1))
  out <- t(vapply(seq_along(adm_ids), function(k) {
    cells <- which(ids == adm_ids[k])
    if (length(cells) == 0) {
      cells <- i_lon[k] + (i_lat[k] - 1L) * n_lon
    }
    w <- area[cells]
    w[is.na(w) | w < 0] <- 0
    vapply(seq_len(dim(data)[3]), function(t) {
      v <- data[cells + (t - 1) * n_cell]
      ok <- !is.na(v)
      if (!any(ok)) return(NA_real_)
      # cells the model crops but Monfreda does not (area 0 everywhere) are
      # then weighted equally, as are the fallback cells outside any polygon
      if (sum(w[ok]) > 0) sum(v[ok] * w[ok]) / sum(w[ok]) else mean(v[ok])
    }, numeric(1))
  }, numeric(dim(data)[3])))
  rownames(out) <- adm_ids
  out[out == NaN] <- NA
  list(data = out, years = years_of_time(nc, "standard"))
}

# Weighted mean over a set of sites: one value per year of keep_years, sites
# with a missing value in a year skipped, weights of missing area set to 1
site_mean <- function(data, years, weight, keep_years) {
  w <- weight
  w[is.na(w) | w <= 0] <- 1
  values <- data[, match(keep_years, years), drop = FALSE]
  vapply(seq_len(ncol(values)), function(t) {
    v <- values[, t]
    m <- !is.na(v)
    if (!any(m)) return(NA_real_)
    sum(v[m] * w[m]) / sum(w[m])
  }, numeric(1))
}

# Harvest-area weighted means per country: [country, year]
country_means <- function(data, years, country, area, keep_years) {
  countries <- sort(unique(country))
  # vapply returns [keep_years, country], one column per country
  out <- t(vapply(countries, function(cc) {
    j <- which(country == cc)
    site_mean(data[j, , drop = FALSE], years, area[j], keep_years)
  }, numeric(length(keep_years))))
  dimnames(out) <- list(countries, keep_years)
  out
}

# The corner of a panel where a box of w x h data units fits without crossing
# one of the series, sampled at the years it spans; tried in the order bottom
# right, bottom left, top right, as most series trend upwards into the top
# left, which the legend of the first panel occupies anyway. Falls back to
# the bottom right when all corners are hit.
free_corner <- function(years, series, ylim, w, h) {
  xr <- range(years)
  occupied <- function(x0, x1, y0, y1) {
    any(vapply(series, function(s) {
      v <- s[years >= x0 & years <= x1]
      any(v >= y0 & v <= y1, na.rm = TRUE)
    }, logical(1)))
  }
  cand <- list(
    c(xr[2] - 1 - w, xr[2] - 1, ylim[1] + 0.03 * diff(ylim),
      ylim[1] + 0.03 * diff(ylim) + h),
    c(xr[1] + 1, xr[1] + 1 + w, ylim[1] + 0.03 * diff(ylim),
      ylim[1] + 0.03 * diff(ylim) + h),
    c(xr[2] - 1 - w, xr[2] - 1, ylim[2] - 0.03 * diff(ylim) - h,
      ylim[2] - 0.03 * diff(ylim))
  )
  for (c_ in cand) {
    if (!occupied(c_[1], c_[2], c_[3], c_[4])) return(c_)
  }
  cand[[1]]
}

# Colors of the red-yellow-green scale ILAMB uses for its scores: best green,
# worst red, by rank among the models with a value; a single model, and
# missing values, stay uncoloured. Values that are indistinguishable at the
# two decimals in which they are displayed are as good as equal and also
# stay uncoloured; for the abs metric that is judged on the magnitude.
score_colors <- local({
  ramp <- colorRampPalette(c("#d73027", "#fcae23", "#ffffbf", "#addd8e",
                             "#1a9850"))
  function(values, better = c("high", "low", "abs")) {
    better <- match.arg(better)
    v <- switch(better, high = values, low = -values, abs = -abs(values))
    n <- sum(!is.na(v))
    cols <- rep("", length(values))
    if (n >= 2) {
      # average ranks of tied values put them in the middle of the scale
      u <- (rank(v)[!is.na(v)] - 1) / (n - 1)
      col <- ramp(64)[round(u * 63) + 1L]
      shown <- sprintf("%.2f", if (better == "abs") abs(values) else values)
      tied <- duplicated(shown) | duplicated(shown, fromLast = TRUE)
      col[tied[!is.na(v)]] <- ""
      cols[!is.na(v)] <- col
    }
    cols
  }
})

# The series without its trend: minus the moving average over the last L
# years (the window partial at the start of the series) and minus the mean
# of what remains; this removes the slow management and technology trend and
# leaves the year-to-year, weather-driven variability
detrend <- function(x, L = 3) {
  ma <- vapply(seq_along(x), function(i) {
    mean(x[max(1L, i - L + 1L):i], na.rm = TRUE)
  }, numeric(1))
  d <- x - ma
  d[is.nan(d)] <- NA
  d - mean(d, na.rm = TRUE)
}

# The r2 / r2_det / rmse / bias matrix [model, 4] of a panel, over the years
# in which both the reference and the model have a value; r2_det is the
# squared correlation of the detrended series, the skill on the
# year-to-year variability which the plain r2 shares with the trend
panel_stats <- function(ref_line, model_lines) {
  t(vapply(model_lines, function(s) {
    ok <- !is.na(ref_line) & !is.na(s)
    if (sum(ok) < 3) return(rep(NA_real_, 4))
    r <- ref_line[ok]
    m <- s[ok]
    # r2 is undefined when one of the series is constant
    r2 <- if (sd(r) > 0 && sd(m) > 0) cor(r, m)^2 else NA_real_
    # detrended over the whole series before selecting the years, so the
    # moving averages always see the full record
    dr <- detrend(ref_line)[ok]
    dm <- detrend(s)[ok]
    r2_det <- if (sd(dr) > 0 && sd(dm) > 0) cor(dr, dm)^2 else NA_real_
    c(r2, r2_det, sqrt(mean((m - r)^2)), mean(m - r))
  }, numeric(4)))
}

# One row of the HTML table of statistics, r2 / r2_det / rmse / bias per
# model colored by rank within the row
stat_row <- function(label, area, stats, bold = FALSE) {
  cell <- function(v, col, fmt) {
    sprintf("<td%s>%s</td>",
            if (col == "") "" else sprintf(" style=\"background:%s\"", col),
            if (is.na(v)) "" else sprintf(fmt, v))
  }
  color <- list(score_colors(stats[, 1], "high"),
                score_colors(stats[, 2], "high"),
                score_colors(stats[, 3], "low"),
                score_colors(stats[, 4], "abs"))
  fmt <- c("%.2f", "%.2f", "%.2f", "%+.2f")
  paste0("<tr>",
         sprintf("<td%s>%s</td>", if (bold) " style=\"font-weight:bold\""
                 else "", label),
         sprintf("<td>%.1f</td>", area),
          paste0(vapply(seq_len(nrow(stats)), function(i) paste0(
            vapply(1:4, function(j) cell(stats[i, j], color[[j]][i], fmt[j]),
                   character(1)), collapse = ""), character(1)), collapse = ""),
          "</tr>")
}

# the site references to plot, with their crops, the names to label them and
# the mapping of grid cells to the administrative units reported by the
# reference; the LPJmL yield of a unit is the harvest-area weighted mean over
# its cells, never just the cell at a centroid, which for large units can be
# land without the crop
refs <- list(
  list(dir = file.path(ilamb_data, "yield", "CYBench"), label = "CY-Bench",
       converter = "cybench_to_ilamb.R", ids_fun = cell_regions,
       crops = c("maize", "wheat")),
  list(dir = file.path(ilamb_data, "yield", "FAOSTAT"), label = "FAOSTAT",
       converter = "faostat_to_ilamb.R", ids_fun = cell_countries,
       crops = c("maize", "wheat", "rice", "soybean"))
)

if (!dir.exists(plot_dir)) dir.create(plot_dir)
# figures from an earlier run are regenerated, old file names removed
unlink(list.files(plot_dir, pattern = "\\.png$", full.names = TRUE))
figures <- character()
# statistics table rows per figure, keyed like figures
tables <- list()

# one definition per reference and crop
plot_defs <- local({
  out <- list()
  for (ref_def in refs) {
    for (crop in ref_def$crops) {
      out[[length(out) + 1L]] <- c(ref_def, list(crop = crop))
    }
  }
  out
})

for (def in plot_defs) {
  crop <- def$crop
  ref_file <- file.path(def$dir, paste0("yield_", crop, ".nc"))
  meta_file <- file.path(def$dir, paste0("sites_", crop, ".csv"))
  model_files <- file.path(model_dirs, paste0("yield_", crop, ".nc"))
  if (!file.exists(ref_file) || !file.exists(meta_file)) {
    warning("needing ", basename(ref_file), " and its sidecar for the site ",
            "series of ", crop, ", run reference_data/", def$converter)
    next
  }
  if (any(!file.exists(model_files))) {
    warning("no yield_", crop, ".nc in ",
            paste(model_names[!file.exists(model_files)], collapse = ", "),
            ", no site series for ", crop)
    next
  }

  meta <- read.csv(meta_file, colClasses = c(adm_id = "character",
                                             country = "character"))
  ref_series <- read_sites(ref_file, paste0("yield_", crop))
  stopifnot(nrow(ref_series$data) == nrow(meta))
  models <- lapply(model_files, read_adms_from_grid,
                   name = paste0("yield_", crop), adm_ids = meta$adm_id,
                   adm_lat = meta$lat, adm_lon = meta$lon,
                   ids_fun = def$ids_fun,
                   area_fun = function(lon, lat) monfreda_area(crop, lon, lat))
  # only the years in which the reference and all models have values
  keep_years <- Reduce(intersect, c(list(ref_series$years),
                                    lapply(models, `[[`, "years")))
  if (length(keep_years) < 2) {
    warning("no common years between ", def$label, " and the LPJmL yields for ",
            crop, ", no site series")
    next
  }
  ref_series$mean <- country_means(ref_series$data, ref_series$years,
                                   meta$country, meta$area, keep_years)
  for (k in seq_along(models)) {
    models[[k]]$mean <- country_means(models[[k]]$data, models[[k]]$years,
                                      meta$country, meta$area, keep_years)
  }

  # one panel per country, sorted by harvest area, the mean of all countries
  # in the first panel
  total_area <- tapply(ifelse(is.na(meta$area) | meta$area <= 0, 1, meta$area),
                       meta$country, sum)
  panel_ids <- rownames(ref_series$mean)[order(
    total_area[rownames(ref_series$mean)], decreasing = TRUE)]

  file <- file.path(plot_dir, paste0(tolower(gsub("-", "", def$label)),
                                     "_yield_", crop, "_series.png"))
  n_row <- ceiling((length(panel_ids) + 1) / 6)
  # no X11 on the compute and login nodes, so draw with the cairo device; the
  # size and resolution are matched to readable statistics text when zooming
  png(file, width = 450 * min(6, length(panel_ids) + 1),
      height = 360 * n_row, res = 150, type = "cairo")
  par(mfrow = c(n_row, 6), mar = c(2.5, 3, 2, 0.5),
      mgp = c(1.5, 0.4, 0), tcl = -0.3, cex.axis = 0.7, cex.main = 0.9)
  colors <- c("black", "firebrick", "royalblue", "darkgreen", "darkorange",
              "purple")
  colors <- rep_len(colors, length(models) + 1)
  if (length(models) > 5) {
    warning("more models than colors, some lines in ", file, " share a color")
  }
  # global lines: harvest-area weighted mean over all sites
  lines_ref <- site_mean(ref_series$data, ref_series$years, meta$area,
                         keep_years)
  lines_models <- lapply(models, function(m)
    site_mean(m$data, m$years, meta$area, keep_years))
  panels <- c("all countries", panel_ids)
  stat_rows <- character()
  cex_stat <- 0.75
  for (p in seq_along(panels)) {
    if (p == 1) {
      ref_line <- lines_ref
      model_lines <- lines_models
    } else {
      ref_line <- ref_series$mean[panels[p], ]
      model_lines <- lapply(models, function(m) m$mean[panels[p], ])
      # panels where reference and models have no value at all, e.g. a crop
      # that LPJmL does not simulate in that country and the reference does
      # not report in the shared years
      if (!any(vapply(c(list(ref_line), model_lines),
                      function(x) any(!is.na(x)), logical(1)))) {
        next
      }
    }
    ylim <- range(c(ref_line, unlist(model_lines)), na.rm = TRUE) * c(0.9, 1.1)
    plot(NA, xlim = range(keep_years), ylim = ylim, xlab = "", ylab = "",
         main = panels[p], axes = FALSE, frame.plot = TRUE)
    axis(1)
    axis(2)
    lines(keep_years, ref_line, lwd = 2.5, col = colors[1])
    for (k in seq_along(model_lines)) {
      lines(keep_years, model_lines[[k]], col = colors[k + 1], lwd = 1.5)
    }
    # the agreement statistics as colored text, in the first corner that no
    # line runs through; the rmse marks a model as plottable, it is NA only
    # where the model and the reference share less than three years
    stats <- panel_stats(ref_line, model_lines)
    draw <- which(!is.na(stats[, 3]))
    if (length(draw) > 0) {
      f <- function(x, fmt) ifelse(is.na(x), "--", sprintf(fmt, x))
      txt <- paste0("r2 ", f(stats[, 1], "%.2f"), "  det ",
                    f(stats[, 2], "%.2f"), "  rmse ",
                    f(stats[, 3], "%.2f"), "  bias ", f(stats[, 4], "%+.2f"))
      w <- max(strwidth(txt[draw], units = "user", cex = cex_stat))
      lineh <- strheight("Xg", units = "user", cex = cex_stat) * 1.15
      pos <- free_corner(keep_years, c(list(ref_line), model_lines), ylim,
                         w, lineh * length(draw))
      for (i in seq_along(draw)) {
        text(pos[1], pos[4] - (i - 1) * lineh, txt[draw[i]], adj = c(0, 1),
             col = colors[draw[i] + 1], cex = cex_stat)
      }
    }
    if (p == 1) {
      legend("topleft", c(def$label, model_names),
             lwd = c(2.5, rep(1.5, length(models))),
             col = colors[seq_along(c(def$label, model_names))],
             bty = "n", cex = 0.7)
    }
    stat_rows <- c(stat_rows, stat_row(
      panels[p],
      (if (p == 1) sum(total_area[panel_ids]) else total_area[panels[p]])
      / 1e6,
      stats, bold = p == 1))
  }
  dev.off()

  key <- paste(def$label, crop)
  figures[key] <- basename(file)
  tables[[key]] <- stat_rows
  cat(file, ":", length(panels), "panels,", min(keep_years), "-",
      max(keep_years), "for", paste(model_names, collapse = ", "), "\n")
}

if (length(figures) == 0) {
  quit(save = "no")
}

# The site series page, and its link in the index of the report
page <- c(
  "<!DOCTYPE html>", "<html>", "<head>",
  "<meta charset=\"utf-8\">", "<title>Site time series</title>",
  "<style>body { font-family: sans-serif; } img { max-width: 100%; }",
  "table { border-collapse: collapse; font-size: 85%; }",
  "td, th { padding: 1px 8px; border: 1px solid #bbb; text-align: right; }",
  "th { background: #f0f0f0; }",
  "td:first-child, th:first-child, td:nth-child(2), th:nth-child(2) {",
  "text-align: left; }</style>",
  "</head>", "<body>", "<h1>Yield site time series</h1>",
  "<p>Mean yield per year in t ha-1 of the reference data and of the",
  "LPJmL yields on the years common to the reference and the model data.",
  "For every reporting unit of the reference (a CY-Bench region, a FAOSTAT",
  "country) the LPJmL yield is the harvest-area weighted mean (Monfreda",
  "areas, circa 2000) over the grid cells of that unit in which the crop is",
  "simulated; the units are averaged into countries",
  "weighted by their mean harvest area. This differs from ILAMB's site",
  "scores, which compare at the single grid cell nearest to the site",
  "centroid. The first panel holds all units weighted by harvest area, the",
  "other panels are sorted by harvest area. The colored text in each panel,",
  "placed in the first corner no line runs through, gives per model, over",
  "the years in which both series have a value, the squared Pearson",
  "correlation, its version r2_det for the two series after a 3-year moving",
  "average has been subtracted (which removes the management and technology",
  "trend and leaves the year-to-year variability that a crop model responds",
  "to), the RMSE and the bias of the model relative to the",
  "reference, in t ha-1.</p>",
  "<p>The table above each figure repeats these statistics for all panels,",
  "sorted by harvested area. Its colors follow the red-yellow-green scale",
  "ILAMB uses for its scores: within a row, the model with the best value is",
  "green and the one with the worst is red - highest r2 and r2_det, lowest",
  "RMSE and",
  "bias closest to zero being best; models whose values are",
  "indistinguishable at the two displayed decimals are as good as equal and",
  "stay uncolored, as does a single model.</p>"
)
for (key in names(figures)) {
  # statistics table: one row per panel, r2 / r2_det / rmse / bias per model
  head <- c("<tr>", "<th rowspan=\"2\">country</th>",
            "<th rowspan=\"2\">harvested<br>area (Mha)</th>",
            vapply(model_names, function(n) sprintf(
              "<th colspan=\"4\">%s</th>", n), character(1)), "</tr>",
            "<tr>", rep(c("<th>r2</th>", "<th>r2<sub>det</sub></th>",
                          "<th>rmse</th>", "<th>bias</th>"),
                        length(model_names)), "</tr>")
  page <- c(page, sprintf("<h2>%s</h2>", gsub(" ", "_", key)),
            paste0("<table>", paste(head, collapse = ""),
                   paste(tables[[key]], collapse = ""), "</table>"),
            sprintf("<p><img src=\"%s\" alt=\"%s yield time series\"></p>",
                    figures[[key]], gsub(" ", "_", key)))
}
page <- c(page, "</body>", "</html>")
writeLines(page, file.path(plot_dir, "index.html"))

index_file <- file.path(build_dir, "index.html")
index <- readLines(index_file, warn = FALSE)
# the opening tag of the link; data-ajax and target switch off the AJAX page
# navigation of jQuery Mobile in the report, which cannot load a plain page
# from file:// or a static server, as in the links ILAMB itself writes
link_tag <- "<a href=\"./sites/index.html\" data-ajax=\"false\" target=\"_blank\">"
if (any(grepl(link_tag, index, fixed = TRUE))) {
  warning("site series link already in ", index_file, ", not adding it again")
} else if (any(grepl("<a href=\"./sites/index.html\">", index, fixed = TRUE))) {
  index <- sub("<a href=\"./sites/index.html\">", link_tag, index, fixed = TRUE)
  writeLines(index, index_file)
  cat("Updated the site series link in ", index_file, "\n")
} else {
  footer <- grep("<div data-role=\"footer\">", index, fixed = TRUE)
  if (length(footer) == 0) {
    warning("no footer found in ", index_file, ", ", plot_dir, " not linked")
  } else {
    index <- append(index, paste0("<p><center>", link_tag,
                                  "Yield site time series</a></center></p>"),
                    after = footer[1] - 1)
    writeLines(index, index_file)
    cat("Linked ", file.path(plot_dir, "index.html"), " from ", index_file,
        "\n")
  }
}
