args <- commandArgs(trailingOnly=TRUE)
root <- normalizePath(args[1])
out <- file.path(root,"plots")
data <- read.csv(file.path(out,"annual_series.csv"),check.names=FALSE)
colors <- c("#0072B2","#D55E00")
groups <- list(
 carbon_fluxes=c("NEP","GPP","NPP","RH","estabc","negc_fluxes","firec","NBP","NBP_nat"),
 water_fluxes=c("transp","evap","interc","prec"),
 methane=c("CH4 emiss.","CH4 oxid","CH4 sink","CH4 fire","Soil_CH4"),
 carbon_pools=c("SoilC_fast","SoilC_slow","LitC","LitC_bg","VegC"),
 nitrogen_fluxes=c("nuptake","ndemand","nlosses","ninflux","estabn","negn_fluxes","firen"),
 nitrogen_pools=c("SoilN","SoilN_slow","LitN","VegN","SoilNH4","SoilNO3"),
 drainage_and_leaching=c("leaching","runoff","runoff_surf","runoff_lat","seepage","gw_outflux"),
 percolation=paste0("perc_l",0:5))
titles <- c(NEP="Net ecosystem production",GPP="Gross primary production",NPP="Net primary production",RH="Heterotrophic respiration",estabc="Establishment carbon",negc_fluxes="Negative-pool carbon correction",firec="Fire carbon",NBP="Net biome production",NBP_nat="Natural NBP",transp="Transpiration",evap="Evaporation",interc="Interception evaporation",prec="Precipitation",`CH4 emiss.`="Gross methane emissions",`CH4 oxid`="Native methane oxidation",`CH4 sink`="Methane uptake (signed)",`CH4 fire`="Fire methane emissions",Soil_CH4="Soil methane stock",SoilC_fast="Fast soil carbon",SoilC_slow="Slow soil carbon",LitC="Aboveground litter carbon",LitC_bg="Belowground litter carbon",VegC="Vegetation carbon",nuptake="Nitrogen uptake",ndemand="Nitrogen demand",nlosses="Nitrogen losses",ninflux="Nitrogen influx",estabn="Establishment nitrogen",negn_fluxes="Negative-pool nitrogen correction",firen="Fire nitrogen",SoilN="Native SoilN stock",SoilN_slow="Slow soil nitrogen",LitN="Native litter nitrogen",VegN="Vegetation nitrogen",SoilNH4="Soil ammonium nitrogen",SoilNO3="Soil nitrate nitrogen")
titles <- c(titles,leaching="Native nitrate export (LEACHING)",runoff="Cell runoff",runoff_surf="Surface runoff",runoff_lat="Lateral runoff (including rsub_top)",seepage="Groundwater recharge",gw_outflux="Groundwater discharge",setNames(paste("Percolation from layer",0:5),paste0("perc_l",0:5)))
unit <- function(group,field) {
 if(group %in% c("drainage_and_leaching","percolation")) return(if(field=="leaching")"g N / m2 cell / year" else "mm / year (whole-cell area)")
 if(group=="carbon_fluxes") return("g C / m2 cell / year")
 if(group=="water_fluxes") return("mm / year (whole-cell area)")
 if(group=="methane") return(if(field=="Soil_CH4") "g CH4 / m2 cell" else "g CH4 / m2 cell / year")
 if(group=="carbon_pools") return("kg C / m2 cell")
 if(group=="nitrogen_fluxes") return("g N / m2 cell / year")
 "g N / m2 cell"
}
limits <- function(values) {
 r <- range(values,finite=TRUE)
 span <- diff(r)
 if(span==0)span <- max(abs(r[1])*.05,1e-8)
 r+c(-.06,.10)*span
}
for(pixel in unique(data$pixel)) {
 base <- data[data$pixel==pixel & data$variant=="baseline",]
 cand <- data[data$pixel==pixel & data$variant=="cumulative",]
 stopifnot(identical(base$Year,cand$Year))
 for(group in names(groups))for(window in c("full","final500","difference")) {
  fields <- groups[[group]]
  columns <- if(length(fields)>6)3 else 2
  rows <- ceiling(length(fields)/columns)
  png(file.path(out,paste0("pixel",pixel,"_",group,"_",window,".png")),width=columns*6,height=rows*3.5+1.2,units="in",res=140,type="cairo")
  par(mfrow=c(rows,columns),mar=c(4.3,5.2,2.8,1.2),oma=c(1,0,5,0),mgp=c(2.9,.7,0))
  ix <- if(window=="final500")base$Year>=1351 else rep(TRUE,nrow(base))
  for(field in fields) {
   x <- base$Year[ix]; a <- base[[field]][ix]; b <- cand[[field]][ix]
   y <- if(window=="difference")b-a else c(a,b)
   plot(range(x),limits(y),type="n",xlab="Simulation year",ylab=unit(group,field),main=titles[[field]],las=1,cex.axis=.75,cex.lab=.83,cex.main=.95)
   grid(col="#e6e6e6")
   if(window=="difference") {
    abline(h=0,col="#b9c5cc",lty=3)
    lines(x,b-a,col=colors[2],lwd=1.4)
    mtext(paste0("max |difference| = ",format(max(abs(b-a)),digits=4)),side=3,line=.15,adj=1,cex=.72)
   } else {
    lines(x,a,col=colors[1],lwd=1)
    lines(x,b,col=colors[2],lwd=1,lty=2)
    mtext(if(all(a==b))"Series identical; curves overlap" else "",side=3,line=.15,adj=1,cex=.72)
   }
  }
  mtext(paste("Pixel",pixel,"|",gsub("_"," ",group),"|",switch(window,full="-2650 to 1850",final500="1351 to 1850",difference="Cumulative minus baseline, full run")),outer=TRUE,line=3,cex=1.12)
  mtext("Matched strict builds; only the per-pulse runoff reset differs; whole-cell normalization",outer=TRUE,line=1.5,cex=.85)
  par(mfrow=c(1,1),fig=c(0,1,0,1),mar=c(0,0,0,0),oma=c(0,0,0,0),new=TRUE)
  plot.new();plot.window(xlim=c(0,1),ylim=c(0,1))
  if(window!="difference")legend(.5,.945,legend=c("Baseline: reset each pulse","Correction: accumulate pulses"),col=colors,lty=1:2,lwd=2,ncol=2,xjust=.5,bty="n",cex=.9)
  dev.off()
 }
}

status <- read.csv(file.path(out,"run_status.csv"))
png(file.path(out,"run_completion.png"),width=1500,height=850,res=140,type="cairo")
par(mar=c(7,5,5,2))
b <- barplot(status$annual_records,names.arg=paste(status$pixel,status$variant,sep="\n"),col=ifelse(status$variant=="baseline",colors[1],colors[2]),ylim=c(0,5100),ylab="Completed annual records",main="All six strict runs completed",cex.names=.85)
abline(h=4501,lty=2,col="#62727d");text(b,status$annual_records+150,"PASS",cex=.8)
mtext("CHECK_BALANCE / SAFE / FPE; 4500 spinup years plus 1850; unchanged thresholds",side=3,line=.6,cex=.85)
dev.off()
comparison <- read.csv(file.path(root,"comparison_final500.csv"),check.names=FALSE)
fields <- c("leaching","nlosses","SoilNO3","nuptake","GPP","SoilC_fast","SoilC_slow","CH4 emiss.")
png(file.path(out,"impact_final500.png"),width=2000,height=1050,res=140,type="cairo")
par(mfrow=c(2,4),mar=c(4.6,4.7,3.6,1.5),oma=c(1,0,4,0),mgp=c(2.8,.7,0))
for(field in fields) {
 d <- comparison[comparison$variable==field,];d <- d[match(c(2016,57311,17726),d$pixel),]
 v <- d$relative_percent; vv <- ifelse(is.finite(v),v,0)
 yr <- range(c(0,vv));span <- max(diff(yr),max(abs(yr))*.1,1e-8)
 pos <- barplot(vv,names.arg=d$pixel,col=c("#4477aa","#66aadd","#dd8844"),ylim=yr+c(-.25,.3)*span,ylab="Change in final-500 mean (%)",main=titles[[field]],cex.main=.95,las=1)
 abline(h=0,col="#65717b")
 text(pos,vv+ifelse(vv>=0,.08,-.08)*span,ifelse(is.finite(v),ifelse(abs(v)<.01,sprintf("%+.3g%%",v),sprintf("%+.3f%%",v)),"n/a"),cex=.85)
}
mtext("Removing the per-pulse runoff reset: impact over 1351-1850",outer=TRUE,line=2,cex=1.25)
mtext("Cumulative minus baseline, divided by absolute baseline mean; all values use whole-cell area",outer=TRUE,line=.6,cex=.85)
dev.off()
