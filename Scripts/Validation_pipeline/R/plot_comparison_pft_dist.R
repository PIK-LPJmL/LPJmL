
# plot_comparison_pft_dist.R — Environment-parameterized
rm(list=ls(all=TRUE));gc()
library(ncdf4)
library(terra)
library(ggplot2)
library(gridExtra)
library(sf)
library(rnaturalearth)

path_LPJ     <- Sys.getenv("PATH_LPJ", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output_post/")
path_ESA     <- Sys.getenv("PATH_ESA", "/p/projects/open/sibyll/Data/PFT_distribution/")
figure.path  <- Sys.getenv("FIGURE_PATH", "/p/projects/open/sibyll/figures/LPJmL6/")

names_LPJ <- c("fpc_br_dec_sum.nc", "fpc_br_ev_sum.nc", "fpc_ne_ev_sum.nc", "fpc_ne_dec_sum.nc","fpc_treecover_sum.nc")
names_ESA <- c("ESACCI-LC-L4-PFT-Map.BrDec_mean.v2-0.5_valid.nc",
               "ESACCI-LC-L4-PFT-Map.BrEv_mean.v2-0.5_valid.nc",
               "ESACCI-LC-L4-PFT-Map.NeEv_mean.v2-0.5_valid.nc",
               "ESACCI-LC-L4-PFT-Map.NeDe_mean.v2-0.5_valid.nc",
               "ESACCI-LC-L4-PFT-Map.treecover_mean.v2-0.5_valid.nc")

legend <- c("Broadleaf Deciduous", "Broadleaf Evergreen", "Needleleaf Evergreen", "Needleleaf Deciduous" , "Tree Cover")
files_LPJ <- paste0(path_LPJ, names_LPJ)
files_ESA <- paste0(path_ESA, names_ESA)

world <- rnaturalearth::ne_countries(scale = "medium", returnclass = "sf")
rob_proj <- "+proj=robin +datum=WGS84"
world_rob <- st_transform(world, crs = rob_proj)

generate_graticule <- function() {
  lons <- seq(-180, 180, by = 60)
  lats <- seq(-90, 90, by = 30)
  lon_lines <- lapply(lons, function(lon) st_linestring(matrix(c(rep(lon, 181), seq(-90, 90)), ncol = 2)))
  lat_lines <- lapply(lats, function(lat) st_linestring(matrix(c(seq(-180, 180), rep(lat, 361)), ncol = 2)))
  graticule <- st_sfc(c(lon_lines, lat_lines), crs = 4326)
  st_transform(graticule, crs = rob_proj)
}
graticule <- generate_graticule()

plot_pft_distribution <- function(r_ESA_rob, r_LPJ_rob,diff_rob, legend_label) {
  df_LPJ <- as.data.frame(r_LPJ_rob, xy = TRUE, na.rm = TRUE); colnames(df_LPJ)[3] <- "value"
  df_ESA <- as.data.frame(r_ESA_rob, xy = TRUE, na.rm = TRUE); colnames(df_ESA)[3] <- "value"
  df_diff <- as.data.frame(diff_rob, xy = TRUE, na.rm = TRUE); colnames(df_diff)[3] <- "value"

  p1 <- ggplot(df_LPJ, aes(x = x, y = y, fill = value)) +
    geom_raster() +
    geom_sf(data = world_rob, inherit.aes = FALSE, fill = NA, color = "black",linewidth = 0.1) +
    geom_sf(data = graticule, inherit.aes = FALSE, color = "gray70", linetype = "dotted") +
    scale_fill_gradientn(colors = rev(terrain.colors(100)), limits = c(0, 1)) +
    labs(title = paste("LPJmL6:", legend_label), fill = "Value") +
    theme_void()+ theme(plot.margin = margin(0, 0, 0, 0))

  p2 <- ggplot(df_ESA, aes(x = x, y = y, fill = value)) +
    geom_raster() +
    geom_sf(data = world_rob, inherit.aes = FALSE, fill = NA, color = "black",linewidth = 0.1) +
    geom_sf(data = graticule, inherit.aes = FALSE, color = "gray70", linetype = "dotted") +
    scale_fill_gradientn(colors = rev(terrain.colors(100)), limits = c(0, 1)) +
    labs(title = paste("ESACCI-LC-L4:", legend_label), fill = "Value") +
    theme_void()+ theme(plot.margin = margin(0, 0, 0, 0))

  p3 <- ggplot(df_diff, aes(x = x, y = y, fill = value)) +
    geom_raster() +
    geom_sf(data = world_rob, inherit.aes = FALSE, fill = NA, color = "black",linewidth = 0.1) +
    geom_sf(data = graticule, inherit.aes = FALSE, color = "gray70", linetype = "dotted") +
    scale_fill_gradientn(colors = rev(c("blue", "#F2F2F2", "red")), limits = c(-1, 1)) +
    labs(title = "Difference (LPJmL6 - ESACCI-LC-L4)", fill = "Value") +
    theme_void()+ theme(plot.margin = margin(0, 0, 0, 0))

  list(p2, p1, p3)
}

all_plots <- list()
for (i in seq_along(files_LPJ)) {
  nc_LPJ <- nc_open(files_LPJ[i])
  data_LPJ <- ncvar_get(nc_LPJ, "FPC")
  lon_LPJ <- ncvar_get(nc_LPJ, "lon")
  lat_LPJ <- ncvar_get(nc_LPJ, "lat")
  nc_close(nc_LPJ)
  data_LPJ <- t(data_LPJ)
  data_LPJ <- data_LPJ[nrow(data_LPJ):1, ]

  nc_ESA <- nc_open(files_ESA[i])
  data_ESA <- ncvar_get(nc_ESA, "FPC")
  lon_ESA <- ncvar_get(nc_ESA, "Lon")
  lat_ESA <- ncvar_get(nc_ESA, "Lat")
  nc_close(nc_ESA)
  data_ESA <- t(data_ESA)

  r_LPJ <- rast(data_LPJ, extent = c(min(lon_LPJ), max(lon_LPJ), min(lat_LPJ), max(lat_LPJ)), crs = "EPSG:4326")
  r_ESA <- rast(data_ESA, extent = c(min(lon_ESA), max(lon_ESA), min(lat_ESA), max(lat_ESA)), crs = "EPSG:4326")
  r_ESA_resampled <- resample(r_ESA, r_LPJ, method = "bilinear")

  r_LPJ_rob <- project(r_LPJ, rob_proj)
  r_ESA_rob <- project(r_ESA_resampled, rob_proj)
  diff_rob <- project(r_LPJ - r_ESA_resampled, rob_proj)

  all_plots <- c(all_plots, plot_pft_distribution(r_ESA_rob,r_LPJ_rob,diff_rob, legend[i]))
}

pdf(file.path(figure.path, paste0("PFT_Distribution_Comparison",Sys.Date(),".pdf")), width = 15, height = 12)
par(oma = c(0, 3, 1, 2))
grid.arrange(grobs = all_plots, nrow = 5, ncol = 3, padding = unit(0.1, "lines"))
dev.off()
