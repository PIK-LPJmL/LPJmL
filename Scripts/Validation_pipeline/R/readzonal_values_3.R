# source /p/system/modulefiles/defaults/piam/module_load_piam
# readzonal_values_3.R — Environment-parameterized
# rm(list=ls(all=TRUE));gc()
library(fields)
library(ncdf4)
library(raster)
library(ggplot2)

makeTransparent<-function(someColor, alpha=100){
  newColor<-col2rgb(someColor)
  apply(newColor, 2, function(curcoldata){rgb(red=curcoldata[1], green=curcoldata[2],
    blue=curcoldata[3],alpha=alpha, maxColorValue=255)})
}

input.path<- Sys.getenv("VALID_DATA_DIR", "/p/projects/open/sibyll/Data/valid/")
image.path<- Sys.getenv("FIGURE_PATH", "/p/projects/open/sibyll/figures/")

names<-c("World_WetlandGWLD_0.5_zonalsum_inv.nc","World_WetlandV10_2016_CIFOR_0.5_zonalsum_inv.nc","kaplan2007_global_wetland_0.5_zonalsum_inv.nc","WAD2M_wetlands_2000-2018_05deg_zonalsum.nc","lpjml_wetlandfrac_zonsum.nc","lpjml_wetlandfrac_zonsum_pnv.nc")
datanc <- array(data=0,dim=c(length(names),280))
legend<-c("GLWD","SWAMP","Kaplan (2007)","Zhang etal. (2021)","LPJmL6","LPJmL6-PNV")
col<-c("gold1","chartreuse3","blue4","goldenrod3","red2","maroon3","skyblue1")
var<-c("layer","cell_area","wetland","Fw","wetlandfrac","wetlandfrac","wetlandfrac")
output<-paste(var[3],"LPJmL6",sep="_")

for (n in 1:length(names)) {
  inputfile <- file.path(input.path, names[n])
  zz <- nc_open(inputfile)
  fillvalue <- ncatt_get(zz, var[n], "_FillValue")$value
  nclon <- ncvar_get(zz, "lon"); if (is.matrix(nclon)) { nclon <- unique(nclon[, 1]) } else { nclon <- unique(nclon) }
  nclat <- ncvar_get(zz, "lat"); if (is.matrix(nclat)) { nclat <- unique(nclat[1, ]) } else { nclat <- unique(nclat) }

  if (n > 2) {
    srt <- c(1, 1, 1); cnt <- c(length(nclon), length(nclat), 1)
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data); datanc[datanc == fillvalue] <- NA
  } else {
    srt <- c(1, 1); cnt <- c(length(nclon), length(nclat))
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data); datanc[n, datanc[n, ] == fillvalue] <- NA
  }
  nc_close(zz)
}

# Nice-looking zonal plot with ggplot2
suppressPackageStartupMessages(library(ggplot2))

# 1) Daten in Long-Form bringen (ohne tidyr)
lat_vec <- nclat
labs_vec <- legend              # "GLWD","SWAMP","Kaplan (2007)","Zhang etal. (2021)","LPJmL6","LPJmL6-PNV"
areas_mkm2 <- lapply(1:6, function(i) datanc[i,] / 1e6)

df_long <- data.frame(
  latitude = rep(lat_vec, times = length(labs_vec)),
  dataset  = factor(rep(labs_vec, each = length(lat_vec)), levels = labs_vec),
  area_mkm2 = as.numeric(do.call(c, areas_mkm2))
)

xlab <- expression("Wetland area [10"^6*" km"^2*"]")
ylab <- "latitude"


cols <- c(
  "GLWD"              = "#f1c40f",   # gold1
  "SWAMP"             = "#27ae60",   # chartreuse3
  "Kaplan (2007)"     = "#1f4e79",   # blue4-ish
  "Zhang etal. (2021)"= "#c27c0e",   # goldenrod3
  "LPJmL6"            = "#e74c3c",   # red2-ish
  "LPJmL6-PNV"        = "#7f1d1d"    # maroon3-ish
)



# Plot Wetland Area
p_area <- ggplot(df_long, aes(x = area_mkm2, y = latitude, color = dataset)) +
  geom_line(linewidth = 0.8, na.rm = TRUE) +
  scale_color_manual(values = c("gold1","chartreuse3","blue4","goldenrod3","red2","maroon3")) +
  labs(x = "Wetland area [Million km²]", y = "latitude", color = "Dataset") +
  theme_minimal(base_size = 11) +
  theme(
    panel.grid.minor = element_blank(),
    plot.margin = margin(5, 10, 5, 5),
    plot.title = element_blank()
  )


# Save
pdf(file.path(image.path, output), width = 8, height = 6)
print(p_area)
dev.off()

#
# pdf(file.path(image.path,paste0(output,".pdf")), width=8, height=6)
# plot(datanc[1,]/1e6,nclat,type="l",col=col[1],xlab="wetland area km2",ylab="latitude")
# lines(datanc[2,]/1e6,nclat,type="l",col=col[2])
# lines(datanc[3,]/1e6,nclat,type="l",col=col[3])
# lines(datanc[4,]/1e6,nclat,type="l",col=col[4])
# lines(datanc[5,]/1e6,nclat,type="l",col=col[5])
# lines(datanc[6,]/1e6,nclat,type="l",col=col[6])
# legend("bottomright", col=col,legend=legend,lty=1, bty = "n",border = "")
# dev.off()

N50<-which(nclat>60)
Nmid<-which(nclat>=30 & nclat<=60)
south<-which(nclat<30)
Wetlandarea_N<-apply(datanc[,N50]/1e6,1,sum,na.rm=TRUE)
Wetlandarea_Nmid<-apply(datanc[,Nmid]/1e6,1,sum,na.rm=TRUE)
Wetlandarea_S<-apply(datanc[,south]/1e6,1,sum,na.rm=TRUE)
Wetlandarea_gl<-apply(datanc/1e6,1,sum,na.rm=TRUE)
write(rbind(c("",legend)),file.path(image.path,"global_mean_wetarea.txt"),ncolumns=length(legend)+1,sep=",")
write(cbind(c("Global",Wetlandarea_gl),c(">60 N",Wetlandarea_N),c(">30N - 60N",Wetlandarea_Nmid),c("<30N",Wetlandarea_S)),file.path(image.path,"global_mean_wetarea.txt"),ncolumns=length(legend)+1,sep=",",append = TRUE)

# CH4 emissions zonal
names<-c("WetCHARTs_full_ensemble_zonsum_inv.nc","WetCHARTs_full_ensemble_zonsum_min_inv.nc","WetCHARTs_full_ensemble_zonsum_max_inv.nc","lpjml_aCH4_emissions_zonsum.nc","lpjml_aCH4_emissions_zonsum_pnv.nc")
datanc <- array(data=0,dim=c(length(names),280))
legend<-c("Bloom etal. 2016","LPJmL6","LPJmL6-PNV")
var<-c("cell_area","cell_area","cell_area","CH4_emissions","CH4_emissions","CH4_emissions")
output<-paste(var[4],"2.pdf",sep="")
col_range<-makeTransparent(col[1],alpha=30)

for (n in 1:length(names)) {
  inputfile <- file.path(input.path, names[n])
  zz <- nc_open(inputfile)
  fillvalue <- ncatt_get(zz, var[n], "_FillValue")$value
  nclon <- ncvar_get(zz, "lon"); if (is.matrix(nclon)) { nclon <- unique(nclon[, 1]) } else { nclon <- unique(nclon) }
  nclat <- ncvar_get(zz, "lat"); if (is.matrix(nclat)) { nclat <- unique(nclat[1, ]) } else { nclat <- unique(nclat) }

  if (n > 3) {
    srt <- c(1,1,1); cnt <- c(length(nclon), length(nclat), 1)
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data); datanc[datanc == fillvalue] <- NA
  } else {
    srt <- c(1,1); cnt <- c(length(nclon), length(nclat))
    data <- ncvar_get(zz, var[n], start = srt, count = cnt)
    datanc[n, ] <- as.vector(data); datanc[n, datanc[n, ] == fillvalue] <- NA
  }
  nc_close(zz)
}
# hübscher CH4-Zonalplot mit ggplot2
suppressPackageStartupMessages(library(ggplot2))

# ensure plain numeric vectors (avoid matrix columns sneaking in)
lat <- as.numeric(nclat)

df <- data.frame(
  lat     = lat,
  wc_mean = as.numeric(datanc[1,]) / 1e15 * 30,     # WetCHARTs mean
  wc_min  = as.numeric(datanc[2,]) / 1e15 * 30,     # WetCHARTs min
  wc_max  = as.numeric(datanc[3,]) / 1e15 * 30,     # WetCHARTs max
  lpj     = as.numeric(datanc[4,]) / 1e12 * 16/12,  # LPJmL6
  lpj_pnv = as.numeric(datanc[5,]) / 1e12 * 16/12   # LPJmL6-PNV
)

# keep rows where lat is finite
df <- df[is.finite(df$lat), ]

# make sure ymin <= ymax for the ribbon
# swap <- df$wc_min > df$wc_max
# if (any(swap, na.rm = TRUE)) {
#   tmp <- df$wc_min[swap]
#   df$wc_min[swap] <- df$wc_max[swap]
#   df$wc_max[swap] <- tmp
# }
xlab <- expression("CH"[4]*" emissions [Tg ("*0.5^degree*")"^{-1}*" a"^{-1}*"]")
ylab <- "latitude"

p <- ggplot(df, aes(y = lat)) +
  # Uncertainty band (WetCHARTs range as x-span)
  geom_ribbon(aes(xmin = wc_min, xmax = wc_max),
              fill = "goldenrod", alpha = 0.25, na.rm = TRUE) +
  # WetCHARTs mean
  geom_line(aes(x = wc_mean), linewidth = 0.7, color = "goldenrod4", na.rm = TRUE) +
  # LPJmL series
  geom_line(aes(x = lpj,     colour = "LPJmL6"),     linewidth = 0.8, na.rm = TRUE) +
  geom_line(aes(x = lpj_pnv, colour = "LPJmL6-PNV"), linewidth = 0.8, na.rm = TRUE) +
  scale_colour_manual(values = c("LPJmL6" = "red2", "LPJmL6-PNV" = "maroon3"), name = NULL) +
  labs(x = xlab, y = ylab) +
  coord_cartesian(xlim = c(0, NA), ylim = range(df$lat, na.rm = TRUE)) +
  theme_minimal(base_size = 11) +
  theme(
    legend.position = "bottom",
    panel.grid.minor = element_blank(),
    plot.margin = margin(5, 10, 5, 5)
  )

pdf(file.path(image.path, output), width = 8, height = 6)
print(p)
dev.off()


# ypos <- c(datanc[2,],rev(datanc[3,])); xpos <- c(nclat,rev(nclat)); ypos[which(is.na(ypos))]<-0
# xlab<-expression("CH"[4]*" emissions [Tg ("~0.5^{~degree}*")"^{-1}~a^{-1 }*"]")
# pdf(file.path(image.path,output), width=8, height=6)
# plot(datanc[1,]/1e15*30,nclat,type="l",col=col[1],xlab=xlab,ylab="latitude",xlim=c(0,20))
# polygon(ypos/1e15*30,xpos,col=col_range,border=NA)
# lines(datanc[1,]/1e15*30,nclat,type="l",col=col[1])
# lines(datanc[4,]/1e12*16/12,nclat,type="l",col=col[5])
# lines(datanc[5,]/1e12*16/12,nclat,type="l",col=col[6])
# col2<-c(col[1],col[5],col[6])
# legend("bottomright", col=col2,legend=legend,lty=1, bty = "n",border = "")
# dev.off()

N50<-which(nclat>60); Nmid<-which(nclat>=30 & nclat<=60); south<-which(nclat<30)
Wetcharts_N<-sum(datanc[1,N50]/1e15*30,na.rm=TRUE)
Wetcharts_N_min<-sum(datanc[2,N50]/1e15*30,na.rm=TRUE)
Wetcharts_N_max<-sum(datanc[3,N50]/1e15*30,na.rm=TRUE)
Wetcharts_Nmid<-sum(datanc[1,Nmid]/1e15*30,na.rm=TRUE)
Wetcharts_Nmid_min<-sum(datanc[2,Nmid]/1e15*30,na.rm=TRUE)
Wetcharts_Nmid_max<-sum(datanc[3,Nmid]/1e15*30,na.rm=TRUE)
Wetcharts_S<-sum(datanc[1,south]/1e15*30,na.rm=TRUE)
Wetcharts_gl<-sum(datanc[1,]/1e15*30,na.rm=TRUE)
lpjml_N<-sum(datanc[4,N50]/1e12,na.rm=TRUE)
lpjml_Nmid<-sum(datanc[4,Nmid]/1e12,na.rm=TRUE)
lpjml_S<-sum(datanc[4,south]/1e12,na.rm=TRUE)
lpjml_gl<-sum(datanc[4,]/1e12,na.rm=TRUE)
write(rbind(c("",legend,"Saunois etal. 2016")),file.path(image.path,"global_mean_emiss2.txt"),ncolumns=5,sep=",")
write(cbind(c("Global",Wetcharts_gl,lpjml_gl,"161.7"),c(">60 N",Wetcharts_N,lpjml_N,"12.7"),c(">30N - 60N",Wetcharts_Nmid,lpjml_Nmid,"27.9"),c("<30N",Wetcharts_S,lpjml_S,"121,2")),file.path(image.path,"global_mean_emiss2.txt"),ncolumns=5,sep=",",append = TRUE)
