#!/usr/bin/env Rscript
# readzonal_values_clean.R
# Zonal plots for wetland area and CH4 emissions (latitude on Y axis)
# Env vars:
#   VALID_DATA_DIR  (defaults to /p/projects/open/sibyll/Data/valid/)
#   FIGURE_PATH     (defaults to /p/projects/open/sibyll/figures/)
#   SMOOTH_K        (rolling median window; default 7; set 1 to disable)

suppressPackageStartupMessages({
  library(ncdf4)
  library(ggplot2)
  library(zoo)     # for rollapply
})

# --------------------------- config ---------------------------
input.path <- Sys.getenv("VALID_DATA_DIR", "/p/projects/open/sibyll/Data/valid/")
image.path <- Sys.getenv("FIGURE_PATH",   "/p/projects/open/sibyll/figures/LPJmL6")


dir.create(image.path, showWarnings = FALSE, recursive = TRUE)

# -------------------- helper: NetCDF zonal read ----------------
# Returns a list(lat, vec) with length(vec) == length(lat).
# If data is 2D/3D and one dimension equals length(lat), sums across the other dims.

# ------------------ (A) Wetland area (zonal) -------------------
names<-c("World_WetlandGWLD_0.5_zonalsum_inv.nc","World_WetlandV10_2016_CIFOR_0.5_zonalsum_inv.nc","kaplan2007_global_wetland_0.5_zonalsum_inv.nc","WAD2M_wetlands_2000-2018_05deg_zonalsum.nc","lpjml_wetlandfrac_zonsum.nc","lpjml_wetlandfrac_zonsum_pnv.nc")
datanc <- array(data=0,dim=c(length(names),280))
legend<-c("GLWD","SWAMP","Kaplan (2007)","Zhang et al. (2021)","LPJmL6","LPJmL6-PNV")

col<-c("gold1","chartreuse3","blue4","goldenrod3","red2","maroon3","skyblue1")
var<-c("layer","cell_area","wetland","Fw","wetlandfrac","wetlandfrac","wetlandfrac")
output<-paste(var[3],"LPJmL6",sep="_")


for (n in 1:length(names)) {
  # Open the NetCDF file
  inputfile <- paste0(input.path, names[n])
  zz <- nc_open(inputfile)

  # Retrieve the fill value
  fillvalue <- ncatt_get(zz, var[n], "_FillValue")$value
  cat(sprintf("INFO 'fillvalue = %s'\n", fillvalue))

  # Retrieve longitude values
  nclon <- ncvar_get(zz, "lon")
  if (is.matrix(nclon)) {
    nclon <- unique(nclon[, 1])
  } else {
    nclon <- unique(nclon)
  }
  nclonlen <- length(nclon)
  cat(sprintf("INFO 'found %d longitude values'\n", nclonlen))

  # Retrieve latitude values
  nclat <- ncvar_get(zz, "lat")
  if (is.matrix(nclat)) {
    nclat <- unique(nclat[1, ])
  } else {
    nclat <- unique(nclat)
  }
  nclatlen <- length(nclat)
  cat(sprintf("INFO 'found %d latitude values'\n", nclatlen))

  # Retrieve the data
  if (n > 2) {
    srt <- c(1, 1, 1)
    cnt <- c(length(nclon), length(nclat), 1)
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data)
    datanc[datanc == fillvalue] <- NA
    cat("INFO 'dimension of datanc is: '\n")
    print(dim(datanc))
  } else {
    srt <- c(1, 1)
    cnt <- c(length(nclon), length(nclat))
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data)
    datanc[n, datanc[n, ] == fillvalue] <- NA
    cat("INFO 'dimension of datanc is: '\n")
    print(dim(datanc))
  }

  # Close the NetCDF file
  nc_close(zz)
}

# Long-Frame: je Datensatz die (area, latitude)-Paare
df <- do.call(rbind, lapply(seq_len(nrow(datanc)), function(i) {
  data.frame(
    latitude = as.numeric(nclat),
    area     = as.numeric(datanc[i, ]) / 1e6,   # km² wie in base-Plot
    dataset  = legend[i],
    stringsAsFactors = FALSE
  )
}))

lvl <- legend
df$dataset <- factor(df$dataset, levels = lvl)
df <- df[order(df$dataset, df$latitude), ]
cols <- c(
  "GLWD"               = "#f1c40f",
  "SWAMP"              = "#2ecc71",
  "Kaplan (2007)"      = "#1f4e79",
  "Zhang et al. (2021)" = "#c27c0e",
  "LPJmL6"             = "#e74c3c",
  "LPJmL6-PNV"         = "#9b59b6"
)

p <- ggplot(df, aes(x = area, y = latitude, group = dataset, colour = dataset)) +
  geom_path(linewidth = 0.7, na.rm = TRUE) +
  scale_colour_manual(values = cols, breaks = lvl, name = NULL) +  # breaks = lvl fixiert Legende
  labs(x = "wetland area km²", y = "latitude") +
  coord_cartesian(xlim = c(0, NA), ylim = range(df$latitude, na.rm = TRUE)) +
  theme_minimal(base_size = 11) +
  theme(
    panel.grid.minor = element_blank(),
    legend.position = "bottom",
    legend.text = element_text(size = 12),
    legend.key.size = unit(0.6, "cm"),
    legend.direction = "horizontal",
    axis.title.x = element_text(size = 14),
    axis.title.y = element_text(size = 14),
    axis.text   = element_text(size = 12)
) +
  guides(colour = guide_legend(nrow = 1, byrow = TRUE))


out_area_pdf <- file.path(image.path, "wetland_area_zonal.pdf")
pdf(out_area_pdf, width = 9, height = 6); print(p); dev.off()
cat("[OK] wrote: ", out_area_pdf, "\n")

N50  <- which(nclat > 60)
Nmid <- which(nclat >= 30 & nclat <= 60)
south<- which(nclat < 30)

# Summen (in Mio km^2)
Wetlandarea_N     <- apply(datanc[, N50 ] / 1e6, 1, sum, na.rm = TRUE)
Wetlandarea_Nmid  <- apply(datanc[, Nmid] / 1e6, 1, sum, na.rm = TRUE)
Wetlandarea_S     <- apply(datanc[, south] / 1e6, 1, sum, na.rm = TRUE)
Wetlandarea_gl    <- apply(datanc          / 1e6, 1, sum, na.rm = TRUE)

# Matrix (Zeilen = Regionen, Spalten = Datensätze in der Reihenfolge von `legend`)
mat <- rbind(Wetlandarea_gl, Wetlandarea_N, Wetlandarea_Nmid, Wetlandarea_S)
rownames(mat) <- c("Global", ">60 N", "30–60 N", "<30 N")
colnames(mat) <- legend  # damit die Spaltennamen stimmen

# In DataFrame mit Regionsspalte umwandeln
df_out <- data.frame(Region = rownames(mat), mat, check.names = FALSE, row.names = NULL)

# Datei sauber schreiben (Pfad korrekt bauen!)
out_file <- file.path(image.path, "global_mean_wetarea.csv")
write.csv(df_out, out_file, row.names = FALSE)
cat("Wrote:", out_file, "\n")


# ------------------ (B) CH4 emissions (zonal) ------------------

names<-c("WetCHARTs_extended_ensemble_zonsum_inv.nc","WetCHARTs_extended_ensemble_zonsum_min_inv.nc","WetCHARTs_extended_ensemble_zonsum_max_inv.nc","lpjml_aCH4_emissions_zonsum_inv.nc") #,
names<-c("WetCHARTs_full_ensemble_zonsum_inv.nc","WetCHARTs_full_ensemble_zonsum_min_inv.nc","WetCHARTs_full_ensemble_zonsum_max_inv.nc","lpjml_aCH4_emissions_zonsum.nc","lpjml_aCH4_emissions_zonsum_pnv.nc")
datanc <- array(data=0,dim=c(length(names),280))
legend<-c("Bloom etal. 2016","LPJmL6","LPJmL6-PNV")     #,"LPJmL45-Arreh-oxid","LPJmL45-soild+oxid+Q10")# ,"LPJmL45-0.9", "LPJmL45-0.2","LPJmL45-noperm")
var<-c("cell_area","cell_area","cell_area","CH4_emissions","CH4_emissions","CH4_emissions")

for (n in 1:length(names)) {
  # Öffnen der NetCDF-Datei
  inputfile <- paste0(input.path, names[n])
  zz <- nc_open(inputfile)

  fillvalue <- ncatt_get(zz, var[n], "_FillValue")$value
  cat(sprintf("INFO 'fillvalue = %s'\n", fillvalue))

  nclon <- ncvar_get(zz, "lon")
  if (is.matrix(nclon)) {
    nclon <- unique(nclon[, 1])
  } else {
    nclon <- unique(nclon)
  }
  nclonlen <- length(nclon)
  cat(sprintf("INFO 'found %d longitude values'\n", nclonlen))

  # Abrufen der Breitengrad-Werte
  nclat <- ncvar_get(zz, "lat")
  if (is.matrix(nclat)) {
    nclat <- unique(nclat[1, ])
  } else {
    nclat <- unique(nclat)
  }
  nclatlen <- length(nclat)
  cat(sprintf("INFO 'found %d latitude values'\n", nclatlen))

  if (n > 3) {
    srt <- c(1, 1, 1)
    cnt <- c(length(nclon), length(nclat), 1)
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data)
    datanc[datanc == fillvalue] <- NA
    cat("INFO 'dimension of datanc is: '\n")
    print(dim(datanc))
  } else {
    srt <- c(1, 1)
    cnt <- c(length(nclon), length(nclat))
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data)
    datanc[n, datanc[n, ] == fillvalue] <- NA
    cat("INFO 'dimension of datanc is: '\n")
    print(dim(datanc))
  }
  nc_close(zz)
}

wc_mean <- as.numeric(datanc[1,]) / 1e15 * 30
wc_min  <- as.numeric(datanc[2,]) / 1e15 * 30
wc_max  <- as.numeric(datanc[3,]) / 1e15 * 30

## LPJmL: convert TgC -> TgCH4 (×16/12)
lpj     <- as.numeric(datanc[4,]) / 1e12 * (16/12)
lpj_pnv <- as.numeric(datanc[5,]) / 1e12 * (16/12)

lat <- as.numeric(nclat)

df <- data.frame(
  lat     = lat,
  wc_mean = wc_mean,
  wc_min  = wc_min,
  wc_max  = wc_max,
  lpj     = lpj,
  lpj_pnv = lpj_pnv
)

## Ensure the ribbon bounds are valid (and keep rows where lat is finite)
df <- df[is.finite(df$lat), ]
swap <- df$wc_min > df$wc_max
if (any(swap, na.rm = TRUE)) {
  tmp <- df$wc_min[swap]
  df$wc_min[swap] <- df$wc_max[swap]
  df$wc_max[swap] <- tmp
}

## X-axis limit from the data (so LPJ and WetCHARTs are on the same scale)
x_max <- max(df$wc_max, df$lpj, df$lpj_pnv, na.rm = TRUE)

## --- Plot (Variant A: ribbon + three lines, point-to-point, no smoothing) ---
xlab <- expression("CH"[4]*" emissions [Tg ("*0.5^degree*")"^{-1}*" a"^{-1}*"]")

cols <- c(
  "WetCHARTs mean" = "goldenrod4",
  "LPJmL6"         = "red2",
  "LPJmL6-PNV"     = "magenta3"
)

p <- ggplot(df, aes(y = lat)) +
  ## uncertainty band from WetCHARTs
  geom_ribbon(aes(xmin = wc_min, xmax = wc_max),
              fill = "goldenrod", alpha = 0.28, na.rm = TRUE) +
  ## WetCHARTs mean
  geom_path(aes(x = wc_mean, colour = "WetCHARTs mean"),
            linewidth = 0.6, na.rm = TRUE) +
  ## LPJmL series
  geom_path(aes(x = lpj,     colour = "LPJmL6"),
            linewidth = 0.7, na.rm = TRUE) +
  geom_path(aes(x = lpj_pnv, colour = "LPJmL6-PNV"),
            linewidth = 0.7, na.rm = TRUE) +
  scale_colour_manual(values = cols, name = NULL) +
  labs(x = xlab, y = "latitude") +
  scale_x_continuous(limits = c(0, x_max),
                     expand = expansion(mult = c(0, 0.02))) +
  coord_cartesian(ylim = range(df$lat, na.rm = TRUE)) +
  theme_minimal(base_size = 11) +
  theme(
    legend.position = "bottom",
    legend.direction = "horizontal",
    legend.box = "horizontal",
    legend.text = element_text(size = 12),
    legend.key.size = unit(0.6, "cm"),
    panel.grid.minor = element_blank(),
    plot.margin = margin(5, 10, 5, 5),
    axis.title.x = element_text(size = 14),
    axis.title.y = element_text(size = 14),
    axis.text   = element_text(size = 12)
  ) +
  guides(color = guide_legend(nrow = 1, byrow = TRUE))

out_ch4_pdf <- file.path(image.path, "CH4_emissions_zonal.pdf")
pdf(out_ch4_pdf, width = 8, height = 6); print(p); dev.off()
cat("[OK] wrote: ", out_ch4_pdf, "\n")
