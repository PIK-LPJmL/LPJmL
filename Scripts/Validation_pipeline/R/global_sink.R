
# global_sink.R — Environment-parameterized
rm(list=ls(all=TRUE))

BASE_PATH <- Sys.getenv("BASE_PATH","/p/projects/open/sibyll/")
RAW_OUT  <- Sys.getenv("RAW_OUT","/p/tmp/sibylls/LPJmL6/LPJmL_internal/")
CO2_GLOBAL_DIR <- Sys.getenv("CO2_GLOBAL_DIR", file.path(BASE_PATH,"Data/CO2_global"))
FIG_DIR <- Sys.getenv("FIGURE_PATH", file.path(BASE_PATH,"figures"))

reference.runtime <- c(1901, 2019)
years <-119
ppm2PgtC<-2.124

filename <- file.path(RAW_OUT, "globalflux.csv")
filename3 <- file.path(CO2_GLOBAL_DIR, "carbon_budget_lequere_2023.csv")
filename4 <- file.path(CO2_GLOBAL_DIR, "co2_gr_mlo_2023.csv")

global_values <- read.csv(filename,header=FALSE,skip=2)
headers<- read.csv(filename,nrows=1,header=FALSE)
units<- sapply(read.csv(filename,nrows=2,header=FALSE)[2,],paste)
headers_names <- sapply(headers,paste)
names(global_values)<-headers_names

budget <- as.matrix(read.csv(filename3))
co2 <- as.matrix(read.csv(filename4,header=FALSE))
co2[,2]<-co2[,2]*ppm2PgtC

y1<-which(global_values$Year==1981)
y2<-which(global_values$Year==1991)
y3<-which(global_values$Year==2000)
y4<-which(global_values$Year==2010)
y5<-which(global_values$Year==2019)
st<-which(budget[,1]==1981)
end<-which(budget[,1]==2019)
st2<-which(co2[,1]==1981)
end2<-which(co2[,1]==2019)

pdf(file.path(FIG_DIR,"global_sink.pdf"), width=8, height=6)
par(mar=c(5,5,3,2))
plot(global_values$Year[y1:y5],-global_values$NBP[y1:y5],type="l",ylim=c(-6,6),xlim=c(1982,2018),ylab="carbon fluxes [PgC/yr]", xlab="years",,cex.lab=1.6,cex.axis=1.2)
sink <- co2[st2:end2,2]-budget[st:end,2]
terrestr.sink <- sink+budget[st:end,5]
xpos <- c(global_values$Year[y1:y5],rev(global_values$Year[y1:y5]))
ypos <- c((co2[st2:end2,2]),rev(sink))
polygon(xpos,ypos,col="aliceblue",border=NA)
lines(global_values$Year[y1:y5],-global_values$NBP[y1:y5],col="dark green",lwd=2)
lines(global_values$Year[y1:y5],co2[st2:end2,2],col="red")
lines(global_values$Year[y1:y5],sink,col="springgreen4")
lines(global_values$Year[y1:y5],terrestr.sink,col="blue")
abline(0,0)
legend.text <- c(expression(paste("atmospheric ",CO[2], " content growth")),"apparent global sink","terrestrial sink estimated by simulating ocean fluxes","terrestrial sink simulated by LPJmL")
color.legend <- c("red","springgreen4","blue","dark green")
legend (x="bottomleft",legend=legend.text,col=color.legend,lwd=c(1,1,1,2),bty="n",inset=0.0,cex=1.1, x.intersp=1.15, y.intersp=1.05)
box()
dev.off()
