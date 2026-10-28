################################################################################
# Helper functions to write NetCDF files for ILAMB
#
# - write_ilamb(): values computed from an LPJmL output, on its grid and time
#   axis (used by the converters convert_<variable>.R)
# - to_lon_lat(): values computed from an LPJmL output on its lon/lat grid,
#   the grid of all converted outputs (used by write_ilamb() and
#   convert_terr_area.R)
# - write_grid(), year_bounds(): gridded data with time bounds (also used by
#   ../reference_data/)
# - write_static(): gridded data without time axis (the land fraction and cell
#   area of convert_terr_area.R)
# - write_sites(): data at point sites with time bounds (reference data that
#   ILAMB reads as data sites, ../reference_data/cybench_to_ilamb.R)
#
# (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file
# authors, and contributors see AUTHORS file
# This file is part of LPJmL and licensed under GNU AGPL Version 3
# or later. See LICENSE file or go to http://www.gnu.org/licenses/
# Contact: https://github.com/PIK-LPJmL/LPJmL
################################################################################

suppressMessages(library(lpjmlkit))

# Values on the lon/lat grid of the LPJmLData object x, as a list of
# - data: array [lon, lat, time], NA outside the run's cells, without the time
#   dimension for a single time step
# - lon, lat: the coordinates, latitudes in ascending order
# - time: the names of the time steps, their last day (e.g. "1901-01-31")
# values: one value per cell and time step of x$data, in the same order, i.e.
#   an array [cell, time] or [cell, time, 1]. Only the cell and time
#   dimensions of x$data and x$meta are used, so x may have several bands; the
#   default values = x$data requires x to have a single band.
to_lon_lat <- function(x, values = x$data, name = "values") {
  n_cell <- dim(x$data)[["cell"]]
  n_time <- dim(x$data)[["time"]]
  if (length(values) != n_cell * n_time) {
    stop("values must have one value per cell and time step of x$data")
  }
  # LPJmLData object with one band; lpjmlkit needs the dimension names
  values <- array(values, dim = c(cell = n_cell, time = n_time, band = 1),
                  dimnames = list(cell = dimnames(x$data)$cell,
                                  time = dimnames(x$data)$time,
                                  band = name))
  y <- LPJmLData$new(values, x$meta)
  # Cells on the lon/lat grid: [lon, lat, time, band], NA outside the run
  y$add_grid()
  y$transform(to = "lon_lat")

  lon <- as.numeric(dimnames(y$data)$lon)
  lat <- as.numeric(dimnames(y$data)$lat)
  lat_order <- order(lat)
  list(data = y$data[, lat_order, , 1], lon = lon, lat = lat[lat_order],
       time = dimnames(y$data)$time)
}

# Write values on the grid and time axis of the LPJmLData object x.
# values: as in to_lon_lat()
write_ilamb <- function(x, file, name, unit, long_name, values = x$data) {
  grid <- to_lon_lat(x, values, name)

  # Time bounds; lpjmlkit names time steps by their last day, e.g. "1901-01-31".
  # Time steps per year of the data, not x$meta$nstep, which stays 12 when
  # only December is kept (convert_maxthaw_depth.R).
  steps_per_year <- dim(x$data)[["time"]] / x$meta$nyear
  if (!steps_per_year %in% c(1, 12)) {
    stop("values must be monthly or annual")
  }
  end <- as.Date(grid$time)
  if (steps_per_year == 12) {
    start <- as.Date(format(end, "%Y-%m-01"))
    step <- "month"
  } else {
    start <- as.Date(format(end, "%Y-01-01"))
    step <- "year"
  }
  # Each time step ends where the next starts (not on its last day + 1, which
  # is February 29 in leap years, since LPJmL has no leap days)
  next_start <- seq(start[1], by = step, length.out = length(start) + 1)[-1]
  origin <- as.Date("1850-01-01")
  bounds <- cbind(as.numeric(start - origin), as.numeric(next_start - origin))

  write_grid(file, name, grid$data, grid$lon, grid$lat, bounds, unit,
             long_name, calendar = "standard")
}

# Write data [lon, lat, time] with time bounds [time, 2] in days since
# 1850-01-01, which ILAMB cannot derive for a single time step, and the global
# attributes attrs
write_grid <- function(file, name, data, lon, lat, bounds, unit, long_name,
                       attrs = list(), calendar = "noleap") {
  dir.create(dirname(file), showWarnings = FALSE, recursive = TRUE)
  dim_lon <- ncdf4::ncdim_def("lon", "degrees_east", lon)
  dim_lat <- ncdf4::ncdim_def("lat", "degrees_north", lat)
  dim_time <- ncdf4::ncdim_def("time", "days since 1850-01-01",
                               rowMeans(bounds), calendar = calendar)
  dim_nb <- ncdf4::ncdim_def("nb", "", 1:2, create_dimvar = FALSE)
  vars <- list(
    ncdf4::ncvar_def(name, unit, list(dim_lon, dim_lat, dim_time), NA,
                     longname = long_name, prec = "float"),
    ncdf4::ncvar_def("time_bnds", "days since 1850-01-01",
                     list(dim_nb, dim_time), prec = "double")
  )
  nc <- ncdf4::nc_create(file, vars, force_v4 = TRUE)
  ncdf4::ncvar_put(nc, name, data)
  ncdf4::ncvar_put(nc, "time_bnds", t(bounds))
  ncdf4::ncatt_put(nc, "time", "bounds", "time_bnds")
  for (att in names(attrs)) {
    ncdf4::ncatt_put(nc, 0, att, attrs[[att]]) # 0: global attribute
  }
  ncdf4::nc_close(nc)
}

# Write variables without time axis on a lon/lat grid into one file. vars: a
# named list with one element per variable, a list of data [lon, lat], unit,
# long_name and standard_name. The variables are (lat, lon) in the file, as in
# write_grid()
write_static <- function(file, vars, lon, lat) {
  dir.create(dirname(file), showWarnings = FALSE, recursive = TRUE)
  dim_lon <- ncdf4::ncdim_def("lon", "degrees_east", lon)
  dim_lat <- ncdf4::ncdim_def("lat", "degrees_north", lat)
  defs <- lapply(names(vars), function(name) {
    ncdf4::ncvar_def(name, vars[[name]]$unit, list(dim_lon, dim_lat), NA,
                     longname = vars[[name]]$long_name, prec = "double")
  })
  nc <- ncdf4::nc_create(file, defs, force_v4 = TRUE)
  on.exit(ncdf4::nc_close(nc))
  for (name in names(vars)) {
    ncdf4::ncvar_put(nc, name, vars[[name]]$data)
    ncdf4::ncatt_put(nc, name, "standard_name", vars[[name]]$standard_name)
  }
}

# Write data [time, site] at point sites (lat, lon one value per site) with the
# same time bounds convention as write_grid(), for reference data that ILAMB is
# to read as data sites. The site dimension must be named "site": ILAMB
# (ilamblib.FromNetCDF4) recognises it as the datasite dimension and takes the
# variables whose names start with "lat"/"lon" as the site coordinates.
write_sites <- function(file, name, data, lat, lon, bounds, unit, long_name,
                        attrs = list(), calendar = "noleap") {
  # data is [time, site]; a plain matrix, so the dimensions are checked by
  # position (R stores matrix dimnames as row- and column names, the names of
  # dim() are then lost)
  stopifnot(length(lat) == length(lon), ncol(data) == length(lat),
            nrow(data) == nrow(bounds))
  dir.create(dirname(file), showWarnings = FALSE, recursive = TRUE)
  dim_time <- ncdf4::ncdim_def("time", "days since 1850-01-01",
                               rowMeans(bounds), calendar = calendar)
  dim_site <- ncdf4::ncdim_def("site", "", seq_along(lat))
  dim_nb <- ncdf4::ncdim_def("nb", "", 1:2, create_dimvar = FALSE)
  # ncdf4 turns its dimension lists into the netCDF order, so the dimensions of
  # the variable are (time, site) in the file, as in ILAMB's own site data
  # (FCH4: (time, data)); ILAMB reads and assumes that order
  vars <- list(
    ncdf4::ncvar_def(name, unit, list(dim_site, dim_time), NA,
                     longname = long_name, prec = "float"),
    ncdf4::ncvar_def("time_bnds", "days since 1850-01-01",
                     list(dim_nb, dim_time), prec = "double"),
    ncdf4::ncvar_def("lat", "degrees_north", dim_site, prec = "double"),
    ncdf4::ncvar_def("lon", "degrees_east", dim_site, prec = "double")
  )
  nc <- ncdf4::nc_create(file, vars, force_v4 = TRUE)
  on.exit(ncdf4::nc_close(nc))
  ncdf4::ncvar_put(nc, name, t(data))
  ncdf4::ncvar_put(nc, "time_bnds", t(bounds))
  ncdf4::ncvar_put(nc, "lat", lat)
  ncdf4::ncvar_put(nc, "lon", lon)
  ncdf4::ncatt_put(nc, "time", "bounds", "time_bnds")
  for (att in names(attrs)) {
    ncdf4::ncatt_put(nc, 0, att, attrs[[att]]) # 0: global attribute
  }
}

# Time bounds [year, 2] of yearly values in days since 1850-01-01 (noleap)
year_bounds <- function(years) {
  cbind((years - 1850) * 365, (years - 1850 + 1) * 365)
}
