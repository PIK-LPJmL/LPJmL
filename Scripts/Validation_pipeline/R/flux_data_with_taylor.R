
# flux_data_with_taylor.R — Environment-parameterized
rm(list=ls(all=TRUE))

require(fields)
require(maps)
require(plotrix)

SCRIPTS_DIR <- Sys.getenv("SCRIPTS_DIR", "/p/projects/open/sibyll/Scripts/")
source(file.path(SCRIPTS_DIR,"benchmark_functions.r"))
source(file.path(SCRIPTS_DIR,"taylor.diagramm.adj.R"))

nep.fn <- Sys.getenv("NEP_CSV", "/p/projects/open/sibyll/Data/fluxdata/nep_ameriflux_short.csv")
wf.fn  <- Sys.getenv("WF_CSV",  "/p/projects/open/sibyll/Data/fluxdata/waterfluxes_ameriflux_cor_short.csv")
nep.description <- "Euroflux and Ameriflux Data"
wf.description  <- "Euroflux/Ameriflux Data"

path.out  <- Sys.getenv("RAW_OUT", "/p/projects/open/sibylls/LPJmL6/output/")
path.out2 <- Sys.getenv("RUN2_OUT", "/p/projects/lpjml/benchmark_run_outputs/5.10/output/")
file.intc.n <- Sys.getenv("FILE_INTC", "minterc.bin")
file.evap.n <- Sys.getenv("FILE_EVAP", "mevap.bin")
file.transp.n <- Sys.getenv("FILE_TRANSP", "mtransp.bin")
file.gpp.n <- Sys.getenv("FILE_GPP", "mgpp.bin")
file.npp.n <- Sys.getenv("FILE_NPP", "mnpp.bin")
file.rh.n  <- Sys.getenv("FILE_RH",  "mrh.bin")

grid.fn.out <- file.path(path.out,"grid.bin")
endian.out <- "little"
npixel.out <- file.info(grid.fn.out)$size/4
sizeof.data <- 4
data.type <- numeric()
nyear <- as.integer(Sys.getenv("NYEAR","119"))
res <- as.numeric(Sys.getenv("RES_DEG","0.5"))
startyear <- as.integer(Sys.getenv("START_YEAR","1901"))
offset <- 0
grid.out <- read.grid(grid.fn.out,npixel.out,res,endian.out)

file.npp.out <- file(file.path(path.out,file.npp.n),"rb")
file.rh.out  <- file(file.path(path.out,file.rh.n),"rb")
file.evap.out <- file(file.path(path.out,file.evap.n),"rb")
file.transp.out <- file(file.path(path.out,file.transp.n),"rb")
file.intc.out <- file(file.path(path.out,file.intc.n),"rb")
if(file.exists(file.path(path.out,file.gpp.n))) file.gpp.out <- file(file.path(path.out,file.gpp.n),"rb")

file.npp.out2 <- file(file.path(path.out2,file.npp.n),"rb")
file.rh.out2  <- file(file.path(path.out2,file.rh.n),"rb")
file.evap.out2 <- file(file.path(path.out2,file.evap.n),"rb")
file.transp.out2 <- file(file.path(path.out2,file.transp.n),"rb")
file.intc.out2 <- file(file.path(path.out2,file.intc.n),"rb")
if(file.exists(file.path(path.out2,file.gpp.n))) file.gpp.out2 <- file(file.path(path.out2,file.gpp.n),"rb")

if(file.exists(nep.fn)) fluxdata.nep <- list(fluxname=nep.fn,unit="gC/m2/month",title="NEE",des=nep.description)
if(file.exists(wf.fn))  fluxdata.wf  <- list(fluxname=wf.fn,unit="mm/month",title="Evapotranspiration",des=wf.description)
fluxvars <- ls(pattern=glob2rx("fluxdata*"))

for (d in fluxvars){
  t <- read.table(get(d)$fluxname,header=TRUE,sep=",")
  unit <- get(d)$unit
  nbands <- 12
  point.index <- which(is.na(t[,1])==FALSE)
  point.index.end <- c(point.index-1,length(t[,1]))[2:(length(point.index)+1)]
  coord <- t[point.index,1:2]
  names <- t[point.index,3]
  pixelnr.out <- find.nearest.pixel(grid.out,coord$lon,coord$lat,res)
  short_names1 <- sub("_.*", "", names)
  ##short_names2 <- sub("^((?:[^-]*-){2}).*", "\\1",short_names1)
  ##short_names <- gsub("[-–]$", "", short_names2)
  short_names <- gsub("-", " ",short_names1)
  labs <- c("LPJmL6", "LPJmL5.10.2", short_names)

  startyears <- t[point.index,4]
  startmonths <- t[point.index,5]
  endyears <- t[point.index.end,4]
  endyears <- ifelse((endyears-startyear)<(nyear-1),endyears,(startyear+nyear-1))
  endmonths <- t[point.index.end,5]
  fluxtime <- strptime(c(paste(t[,4],t[,5],15)),format("%Y %m %d"))
  startband <- (startyears-startyear)*nbands+startmonths
  endband <- (endyears-startyear)*nbands+endmonths
  startm <- ifelse(min(startband)%%nbands==0,nbands,min(startband)%%nbands)
  endm <- ifelse(max(endband)%%nbands==0,nbands,max(endband)%%nbands)
  LPJtime <- strptime(c(paste(as.integer(min(startband)/nbands)+startyear,startm,15),
                        paste(as.integer(max(endband)/nbands)+startyear-1,endm,15)),format("%Y %m %d"))

  if (d=="fluxdata.nep"||d=="fluxdata.rh"){
    rh.out <- extract.pixeldata(file.rh.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out <- rh.out
    rh.out2 <- extract.pixeldata(file.rh.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out2 <- rh.out2
  }
  if (d=="fluxdata.nep"){
    npp.out <- extract.pixeldata(file.npp.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out <- rh.out-npp.out
    npp.out2 <- extract.pixeldata(file.npp.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out2 <- rh.out2-npp.out2
  }
  if (d=="fluxdata.gpp"){
    data.out <- extract.pixeldata(file.gpp.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out2 <- extract.pixeldata(file.gpp.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
  }
  if (d=="fluxdata.wf"){
    evap.out <- extract.pixeldata(file.evap.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    transp.out <- extract.pixeldata(file.transp.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    intc.out <- extract.pixeldata(file.intc.out,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    evap.out2 <- extract.pixeldata(file.evap.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    transp.out2 <- extract.pixeldata(file.transp.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    intc.out2 <- extract.pixeldata(file.intc.out2,pixelnr.out,npixel.out,startband=min(startband),endband=max(endband),offset=offset,data.type=data.type,size=sizeof.data,endian=endian.out)
    data.out <- intc.out+evap.out+transp.out
    data.out2 <- intc.out2+evap.out2+transp.out2
  }

  if (d=="fluxdata.nep"||d=="fluxdata.rh"){
    epsname <- file.path(Sys.getenv("FIGURE_PATH","/p/projects/open/sibyll/figures/LPJmL6/"),"taylor-nee.pdf")
    dir.create(dirname(epsname), showWarnings=FALSE, recursive=TRUE)
    pdf(epsname,width=10,height=8,family="serif",pointsize=10)
    layout(matrix(c(1,2), nrow=2), heights=c(0.77,0.23))
    par(mar=c(2, 2, 2, 2))
    for (p in (length(names):1)){
      time <- fluxtime[point.index[p]:point.index.end[p]]
      tmp <- t[point.index[p]:point.index.end[p],6]
      tmp2 <- match(as.character(time),as.character(seq(LPJtime[1],LPJtime[2],by="month")))
      taylor.diagram.adj(tmp[!is.na(tmp2)],data.out[tmp2[!is.na(tmp2)],p], col=rainbow(length(names),end=0.85)[p],pch=23,pos.cor=F,normalize=T,main="", add=if(p==length(names)) F else T, mar=c(7.5,0,0,0), cex.axis=3, cor.fac=2.4, cex.lab=1, cex.grid.lab=0.7)
      taylor.diagram.adj(tmp[!is.na(tmp2)],data.out2[tmp2[!is.na(tmp2)],p], col=rainbow(length(names),end=0.85)[p],pch=16,pos.cor=F,normalize=T,main="",add=T, mar=c(7.5,0,0,0), cex.axis=3, cor.fac=2.4, cex.lab=1, cex.grid.lab=0.7)
    }
    par(mar=c(1,0,0,0)); plot(1, type="n", axes=FALSE, xlab="", ylab="")
    #title(main="Net Ecosystem Exchange (NEE) from Eddy Covariance",cex.main=0.9,line=0.2)
    w <- max(strwidth(labs, cex = 0.9))
    legend("center",ncol=8,pch=c(23, 16,rep(23, length(names))),legend=labs,
           col=c("black","black",rainbow(length(names),end=0.85)[1:(length(names))]),bty="n", x.intersp=0.7, y.intersp=0.9,cex=0.9,text.width = 0.98 * w)
    dev.off()
  }

  if (d=="fluxdata.wf"){
    epsname <- file.path(Sys.getenv("FIGURE_PATH","/p/projects/open/sibyll/figures/LPJmL6/"),"taylor-water.pdf")
    dir.create(dirname(epsname), showWarnings=FALSE, recursive=TRUE)
    pdf(epsname,width=10,height=8,family="serif",pointsize=10)
    layout(matrix(c(1,2), nrow=2), heights=c(0.77,0.23))
    par(mar=c(2, 2, 2, 2))
    for (p in 1:(length(names))){
      time <- fluxtime[point.index[p]:point.index.end[p]]
      tmp <- t[point.index[p]:point.index.end[p],6]
      tmp2 <- match(as.character(time),as.character(seq(LPJtime[1],LPJtime[2],by="month")))
      taylor.diagram.adj(tmp[!is.na(tmp2)],data.out[tmp2[!is.na(tmp2)],p], col=rainbow(length(names)+7,end=0.85)[p],pch=23,pos.cor=F,normalize=T,main="", add=if(p==1) F else T, mar=c(7.5,0,0,0), cex.axis=3, cor.fac=2.4, cex.lab=1, cex.grid.lab=0.7)
      taylor.diagram.adj(tmp[!is.na(tmp2)],data.out2[tmp2[!is.na(tmp2)],p], col=rainbow(length(names)+7,end=0.85)[p],pch=16,pos.cor=F,normalize=T,main="", add=T, mar=c(7.5,0,0,0), cex.axis=3, cor.fac=2.4, cex.lab=1, cex.grid.lab=0.7)
    }
    par(mar=c(1,0,0,0)); plot(1, type="n", axes=FALSE, xlab="", ylab="")
    w <- max(strwidth(labs, cex = 0.9))
    legend("center",ncol=8,pch=c(23,16,rep(23, length(names))),legend=labs,
      col=c("black","black",rainbow(length(names)+7,end=0.85)[1:(length(names))]), bty="n", x.intersp=0.7, y.intersp=0.9, cex=0.9,text.width = 0.98 * w)
    dev.off()
  }
}
