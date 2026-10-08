
# plot_emissions_20century — Environment-parameterized (full logic adapted)
rm(list=ls(all=TRUE));gc()
library(fields)

path_out <- Sys.getenv("BASE_PATH", "/p/projects/open/sibyll/")
path <- Sys.getenv("RAW_OUT", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/")
figure.path <- Sys.getenv("FIGURE_PATH","/p/projects/open/sibyll/figures/LPJmL6/")
startyear <- as.integer(Sys.getenv("CH4_START_YEAR","1990"))
endyear <- as.integer(Sys.getenv("CH4_END_YEAR","2019"))

setwd(path)
globalfiles <- list.files(path=path,pattern= "globalflux.csv")
globalfiles <- globalfiles[!grepl('.json', globalfiles)]

make_series_from_third <- function(v_dec1, v_dec2,
                                   years1 = 2000:2009, years2 = 2010:2019,
                                   continuity_2010 = TRUE,
                                   enforce_mean_2000_2010 = FALSE) {
  stopifnot(length(v_dec1) >= 3, length(v_dec2) >= 3)
# Use the 3rd element as the decade mean in both cases
  m1 <- v_dec1[3]   # target mean for 2000–2010
  m2 <- v_dec2[3]   # target mean for 2010–2019

  y1 <- rep(m1, length(years1))  # 2000–2009 konstant

 # 2010 value
  if (enforce_mean_2000_2010) {
    # If 2000–2009 are all m1, then mean(2000–2010)=m1 implies y2010 = m1
    y2010 <- m1
  } else if (continuity_2010) {
    y2010 <- tail(y1, 1L)  # = m1
  } else {
    y2010 <- m1            # fallback: same here
  }

  # 2019-Wert so wählen, dass Mittel 2010–2019 = m2 ist
  # Für arithm. Reihe gilt: mean = (y2010 + y2019)/2
  y2019 <- 2 * m2 - y2010

  # Linear von 2010 nach 2019 (10 Werte)
  y2 <- seq(from = y2010, to = y2019, length.out = length(years2))

  series <- c(y1, y2)
  names(series) <- c(years1, years2)
  series
}


nonwet <- -180; oceanCH4 <- 13; fireCH4 <- 10; termitesCH4 <- 10; stratCH4 <- -12
tau <- c(8,9,10)
other_nat_sources_TD<-c(40,46,44)          #### 2000-2009 Saunois etal. 2025
other_nat_sources_BU<-c(61,246,152)
other_anthr_sources_TD<-c(195,208,218)
other_anthr_sources_BU<-c(174,225,195)
other_nat_sources_TD_10<-c(40,46,43)       #### 2010-2019
other_nat_sources_BU_10<-c(64,259,152)
other_anthr_sources_TD_10<-c(214,232,223)
other_anthr_sources_BU_10<-c(222,230,222)


ts_other_nat_TD   <- make_series_from_third(other_nat_sources_TD,   other_nat_sources_TD_10)
ts_other_nat_BU   <- make_series_from_third(other_nat_sources_BU,   other_nat_sources_BU_10)
ts_other_anthr_TD <- make_series_from_third(other_anthr_sources_TD, other_anthr_sources_TD_10)
ts_other_anthr_BU <- make_series_from_third(other_anthr_sources_BU, other_anthr_sources_BU_10)

ts_other_nat<-(ts_other_nat_TD+ts_other_nat_BU)/2
ts_others_anthr<-(ts_other_anthr_TD+ts_other_anthr_BU)/2
ts_other_sources<-ts_other_nat+ts_others_anthr
ts_others_BU<-ts_other_nat_BU+ts_other_anthr_BU
ts_others_TD<-ts_other_nat_TD+ts_other_anthr_TD

ts_other_sources_1990s <- rep(ts_other_sources[1:10], times = 1)
names(ts_other_sources_1990s) <- 1990:1999
ts_other_BU_1990s <- rep(ts_others_BU[1:10], times = 1)
names(ts_other_BU_1990s) <- 1990:1999
ts_others_TD_1990s <- rep(ts_others_TD[1:10], times = 1)
names(ts_others_TD_1990s) <- 1990:1999

# put together
ts_other_sources_full <- c(ts_other_sources_1990s, ts_other_sources)
ts_other_BU_full<-c(ts_other_BU_1990s,ts_others_BU)
ts_others_TD_full<-c(ts_others_TD_1990s,ts_others_TD)


color.legend <- c(hsv(250/360,1,1),hsv(200/360,1,1),hsv(150/360,1,1),hsv(50/360,1,1),hsv(20/360,1,1))
color.uncert <- c(hsv(250/360,1,1,0.1),hsv(200/360,1,1,0.1),hsv(150/360,1,1,0.1),hsv(50/360,1,1,0.1),hsv(20/360,1,1,0.1))

CH4_DIR <- Sys.getenv("CH4_INPUT_DIR","/p/projects/open/sibyll/Data/Methane")
CH4_atmos_concentration <- read.table(file.path(CH4_DIR,"CH4_concentration_1841-2022.dat"))
CH4_atmos_change<- read.csv(file.path(CH4_DIR,"ch4_gr_gl_pure.csv"))
NOAA_CH4_emissions<- read.csv(file.path(CH4_DIR,"noaa_methane_emissions.csv"))

row.year<-dim(CH4_atmos_concentration)[1]
CH4_emissions_LPJ_all <-read.csv(globalfiles[1],header=FALSE,skip=2)

headers<- read.csv(globalfiles[1],nrows=1,header=FALSE)
i_year<-which(headers=="Year")
i_CH4<-which(headers=="CH4 emiss.")
i_soilc<-which(headers=="SoilC")
i_vegc<-which(headers=="VegC")
i_CH4_fire<-which(headers=="CH4 fire")
i_no3<-which(headers=="Soil_NO3")
i_GPP<-which(headers=="GPP")
i_NPP<-which(headers=="NPP")
i_CH4_sink<-which(headers=="CH4 sink")
i_firec<-which(headers=="firec")
i_CH4_rice<-which(headers=="CH4 rice")
i_CH4_grass<-which(headers=="CH4 grass")
i_CH4_agr<-which(headers=="CH4 agr")
i_NBP<-which(headers=="NBP")

row.year.lpj<-length(CH4_emissions_LPJ_all[,i_year])
endyear<-CH4_emissions_LPJ_all[row.year.lpj,i_year]
i<-which(CH4_atmos_concentration[,1]==(startyear))
t<-which(CH4_atmos_concentration[,1]==(endyear))
start=i; end=t
y_CH4<-CH4_atmos_concentration[start:end,1]
CH4 <- CH4_atmos_concentration[start:end,2]*1e12*2.7476
atmoph_sink_high <- CH4/tau[1]*1e-12
atmoph_sink_low <- CH4/tau[3]*1e-12
fossil_fuel<-y_CH4; fossil_fuel[]<-NA
for(i in 1:length(y_CH4)){
  tt<-which(NOAA_CH4_emissions[, 1] == y_CH4[i])
  if(length(tt)>0){
    fossil_fuel[i]<-(NOAA_CH4_emissions[tt, 2])
  }
}
tt<-which(fossil_fuel>0)
fossil_fuel[is.na(fossil_fuel)]<-fossil_fuel[tt[1]]

i<-which(CH4_atmos_change[,1]==(startyear))
t<-which(CH4_atmos_change[,1]==(endyear))
start2=i; end2=t
CH4_change <- CH4_atmos_change[start2:end2,2]*2.7476

startLPJ<-which(CH4_emissions_LPJ_all[,i_year]==(startyear))
endLPJ<-which(CH4_emissions_LPJ_all[,i_year]==(endyear))

pdf(file.path(figure.path,paste("CH4-emissions_observed_",Sys.Date(),".pdf",sep="")),width=13,height=8.5,pointsize=10)
plot(y_CH4,atmoph_sink_high+CH4_change,type="l",ylim=c(200,800),col="deepskyblue3",ylab=NA,xlab=NA, xaxs="i",cex.axis=1.2)
lines(y_CH4,atmoph_sink_low+CH4_change,col="blue")
lines(y_CH4,CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4]*1000+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_sink]*1000+fossil_fuel+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_fire]*1000,col="darkgreen")
lines(y_CH4,CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4]*1000+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_sink]*1000+fossil_fuel+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_fire]*1000+ts_other_sources_full,col="red")
lines(y_CH4,CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4]*1000+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_sink]*1000+fossil_fuel+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_fire]*1000+ts_other_BU_full,col="darkred")
lines(y_CH4,CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4]*1000+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_sink]*1000+fossil_fuel+CH4_emissions_LPJ_all[startLPJ:endLPJ,i_CH4_fire]*1000+ts_others_TD_full,col="orange")
xpos <- c(y_CH4,rev(y_CH4)); ypos <- c(atmoph_sink_high+CH4_change,rev(atmoph_sink_low+CH4_change))
polygon(xpos,ypos,col=color.uncert[2],border=NA)
legend("topleft", bty="n", cex=1.4,
       legend=c("lifetime = 8 yr",
                "lifetime = 10 yr"),
       col=c("deepskyblue3","blue"),lwd=2)
mtext(side = 2, line = 2, expression(paste("CH"[4]," emissions [Tg yr"^-1,"]")), cex=1.4)
mtext(side=1,line=3,"years", cex=1.4)
mtext(side=3,line=-40,"methane emissions LPJmL6 plus fossil fuel",adj=0.969,col="darkgreen", cex=1.4)  ## line=-40
mtext(side=3,line=-25,"methane emissions LPJmL6 plus",adj=0.971,col="red", cex=1.4)
mtext(side=3,line=-27,"all other sources ->",adj=0.82,col="red", cex=1.4)
mtext(side=3,line=-27," BU ",adj=0.87,col="darkred", cex=1.4)
mtext(side=3,line=-27,"- mean ",adj=0.93,col="red", cex=1.4)
mtext(side=3,line=-27,"- TD",adj=0.9715,col="orange", cex=1.4)
dev.off()

pdf(file.path(figure.path,"VegC_soilC.pdf"),width=13,height=8.5,pointsize=10)
d_1=data.frame(x=y_CH4,soilc=CH4_emissions_LPJ_all[startLPJ:endLPJ,i_soilc],vegc=CH4_emissions_LPJ_all[startLPJ:endLPJ,i_vegc])
split.screen(c(2,1)); screen(1)
par(oma=c(2,2,2,2)); cex=1.2; cex.axis=1.5
with(d_1, plot(y_CH4,vegc,type="l", axes= F, xlab=NA, ylab=NA, cex=cex,lwd=1.5,col="deepskyblue3"))
axis(side = 2, cex=cex,col.axis="deepskyblue3")
mtext(side = 2, line = 3, expression(paste("Vegetation carbon [PgC]")),col="deepskyblue3", cex=cex)
screen(2)
with(d_1,plot(y_CH4,soilc,type="l", axes= F, xlab=NA, ylab=NA, cex=cex,lwd=1.5,col="brown"))
axis(side = 4,col.axis="brown", cex=cex.axis)
mtext(side = 4, line = 3, expression(paste("Soil carbon [PgC]")),col="brown", cex=cex)
axis(side = 3,y_CH4,line=3, cex=cex.axis)
close.screen(all = TRUE)
xlim=c(y_CH4[length(y_CH4)],y_CH4[1])
par(fig=c(0,1,0,1),new=TRUE); par(oma=c(0,2,0,2))
plot(rep(2019,length(1:10)),1:10,col='grey', type="l",axes= F,xlab=NA, ylab=NA,xlim=xlim,ylim=c(1,8),lwd=1.5,lty=2)
lines(rep(2019,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
lines(rep(2009,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
lines(rep(1999,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
mtext(side=3,line=-1,paste("VegC =", (round(mean(d_1$vegc[1:10]))),"PgC"),adj=0.205)
mtext(side=1,line=-1,paste("SoilC =", (round(mean(d_1$soilc[1:10]))),"PgC"),adj=0.206)
mtext(side=3,line=-1,paste("VegC =", (round(mean(d_1$vegc[11:20]))),"PgC"),adj=0.52)
mtext(side=1,line=-1,paste("SoilC =", (round(mean(d_1$soilc[11:20]))),"PgC"),adj=0.523)
mtext(side=3,line=-1,paste("VegC =", (round(mean(d_1$vegc[21:30]))),"PgC"),adj=0.92)
mtext(side=1,line=-1,paste("SoilC =", (round(mean(d_1$soilc[21:30]))),"PgC"),adj=0.926)
dev.off()

pdf(file.path(figure.path,"NBP_fireC.pdf"),width=13,height=8.5,pointsize=10)
d_1=data.frame(x=y_CH4,NBP=CH4_emissions_LPJ_all[startLPJ:endLPJ,i_NBP],fireC=CH4_emissions_LPJ_all[startLPJ:endLPJ,i_firec])
split.screen(c(2,1)); screen(1)
par(oma=c(2,2,2,2)); cex=1.2; cex.axis=1.5
with(d_1, plot(y_CH4,NBP,type="l", axes= F, xlab=NA, ylab=NA, cex=cex,lwd=1.5,col="deepskyblue3"))
axis(side = 2, cex=cex,col.axis="deepskyblue3")
mtext(side = 2, line = 3, expression(paste("Net biome production [PgC]")),col="deepskyblue3", cex=cex)
abline(h=0)
screen(2)
with(d_1,plot(y_CH4,fireC,type="l", axes= F, xlab=NA, ylab=NA, cex=cex,lwd=1.5,col="brown"))
axis(side = 4,col.axis="brown", cex=cex.axis)
mtext(side = 4, line = 3, expression(paste("Fire carbon emissions [PgC]")),col="brown", cex=cex)
axis(side = 3,y_CH4,line=3, cex=cex.axis)
close.screen(all = TRUE)
xlim=c(y_CH4[length(y_CH4)],y_CH4[1])
par(fig=c(0,1,0,1),new=TRUE); par(oma=c(0,2,0,2))
plot(rep(2019,length(1:10)),1:10,col='grey', type="l",axes= F,xlab=NA, ylab=NA,xlim=xlim,ylim=c(1,8),lwd=1.5,lty=2)
lines(rep(2019,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
lines(rep(2009,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
lines(rep(1999,length(1:10)),1:10,col='grey', lwd=1.5,lty=2)
mtext(side=3,line=-1,paste("NBP =", (round(mean(d_1$NBP[1:10]),2)),"PgC"),adj=0.205)
mtext(side=1,line=-1,paste("FireC =", (round(mean(d_1$fireC[1:10]),2)),"PgC"),adj=0.206)
mtext(side=3,line=-1,paste("NBP =", (round(mean(d_1$NBP[11:20]),2)),"PgC"),adj=0.52)
mtext(side=1,line=-1,paste("FireC =", (round(mean(d_1$fireC[11:20]),2)),"PgC"),adj=0.523)
mtext(side=3,line=-1,paste("NBP =", (round(mean(d_1$NBP[21:30]),2)),"PgC"),adj=0.92)
mtext(side=1,line=-1,paste("FireC =", (round(mean(d_1$fireC[21:30]),2)),"PgC"),adj=0.926)
dev.off()
