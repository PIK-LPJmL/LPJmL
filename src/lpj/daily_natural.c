/**************************************************************************************/
/**                                                                                \n**/
/**                d  a  i  l  y  _  n  a  t  u  r  a  l  .  c                     \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function of daily update of natural stand                                  \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "natural.h"

Real daily_natural(Stand *stand,                /**< [inout] stand pointer */
                   Real co2,                    /**< [in] atmospheric CO2 (ppmv) */
                   const Dailyclimate *climate, /**< [in] Daily climate values */
                   int day,                     /**< [in] day (1..365) */
                   int month,                   /**< [in] month (0..11) */
                   Real daylength,              /**< [in] length of day (h) */
                   Real gtemp_air,              /**< [in] value of air temperature response function */
                   Real gtemp_soil,             /**< [in] value of soil temperature response function */
                   Real eeq,                    /**< [in] equilibrium evapotranspiration (mm) */
                   Real par,                    /**< [in] photosynthetic active radiation flux  (J/m2/day) */
                   Real melt,                   /**< [in] melting water (mm/day) */
                   int npft,                    /**< [in] number of natural PFTs */
                   int ncft,                    /**< [in] number of crop PFTs   */
                   int year,                    /**< [in] simulation year (AD) */
                   Bool UNUSED(intercrop),      /**< [in] enabled intercropping */
                   Real agrfrac,
                   const Config *config         /**< [in] LPJ config */
                  )                             /** \return runoff (mm/day) */
{
  int p,l;
#ifdef PERMUTE
  int *pvec;
#endif
  Pft *pft;
  Real *gp_pft;         /**< pot. canopy conductance for PFTs & CFTs (mm/s) */
  Real gp_stand;               /**< potential stomata conductance  (mm/s) */
  Real gp_stand_leafon;        /**< pot. canopy conduct.at full leaf cover  (mm/s) */
  Real fpc_total_stand;
  Output *output;
  Real aet_stand[LASTLAYER];
  Real green_transp[LASTLAYER];
  Real evap,evap_blue; /* evaporation (mm) */
  Real *wet; /* wet from pftlist */
  Real rd,gpp,frac_g_evap,runoff,wet_all;
  Real return_flow_b; /* irrigation return flows from surface runoff, lateral runoff and percolation (mm)*/
  Real cover_stand,intercep_stand;
  Real npp; /* net primary productivity (gC/m2) */
  Real wdf; /* water deficit fraction */
  Real gc_pft;
  Real transp;
  Real vol_water_enth; /* volumetric enthalpy of water (J/m^3) */
  Real water_in;       /* rain and melt water entering the soil (mm) */
  Real lateral_avail;  /* lateral water offered to the wetland stand (mm of stand area) */
  Real lateral_in=0;

#ifdef DAILY_ESTABLISHMENT
  Stocks flux_estab = {0,0};
#endif
  Soil *soil;
  soil = &stand->soil;
  output=&stand->cell->output;
#ifdef DEBUG
  String line;
#endif
#ifdef CHECK_BALANCE
  Stand *checkstand;
  Real end = 0;
  Real methane_start=soilmethane(&stand->soil)*WC/WCH4;
  Real wa=stand->soil.wa*stand->frac;
  Real dcflux=0;
  Stocks start={0,0};
  Stocks fluxes_in,fluxes_out;
  int s;

  start.carbon = standstocks(stand).carbon + soilmethane(&stand->soil)*WC/WCH4;//+stand->cell->output.dcflux;
  Real exess_old=(stand->cell->balance.excess_water+stand->cell->lateral_water);
  Real groundwater=(stand->cell->ground_st+stand->cell->ground_st_am);
  Real water_before=((stand->cell->discharge.dmass_lake+stand->cell->discharge.dmass_river)/stand->cell->coord.area+stand->cell->ground_st+stand->cell->ground_st_am);
  Real water_after=0;
  Real balanceW=0;
  Real wfluxes_old=(stand->cell->balance.awater_flux+stand->cell->balance.atransp+stand->cell->balance.aevap+stand->cell->balance.ainterc+stand->cell->balance.aevap_lake
      +stand->cell->balance.aevap_res-stand->cell->balance.airrig-stand->cell->balance.aMT_water);
  water_before+=soilwater(&stand->soil)*stand->frac;
   fluxes_in.nitrogen=stand->cell->balance.flux_estab.nitrogen+stand->cell->balance.influx.nitrogen; //influxes
  fluxes_out.nitrogen=stand->cell->balance.fire.nitrogen+stand->cell->balance.n_outflux+stand->cell->balance.neg_fluxes.nitrogen
      +stand->cell->balance.flux_harvest.nitrogen+stand->cell->balance.biomass_yield.nitrogen+stand->cell->balance.deforest_emissions.nitrogen; //outfluxes
  foreachstand(checkstand,s,stand->cell->standlist)
  {
    start.nitrogen+=standstocks(checkstand).nitrogen*checkstand->frac;
  }
  start.nitrogen+=stand->cell->ml.product.fast.nitrogen+stand->cell->ml.product.slow.nitrogen+stand->cell->NO3_lateral+
      stand->cell->balance.estab_storage_grass[0].nitrogen+stand->cell->balance.estab_storage_tree[0].nitrogen+stand->cell->balance.estab_storage_grass[1].nitrogen+stand->cell->balance.estab_storage_tree[1].nitrogen;
#endif
  evap=evap_blue=cover_stand=intercep_stand=wet_all=0;

  runoff=return_flow_b=0.0;
  stand->growing_days++;
  if(getnpft(&stand->pftlist)>0)
  {
    wet=newvec(Real,getnpft(&stand->pftlist)); /* wet from pftlist */
    check(wet);
#ifdef PERMUTE
    pvec=newvec(int,getnpft(&stand->pftlist));
    check(pvec);
    permute(pvec,getnpft(&stand->pftlist),stand->cell->seed);
#endif
    for(p=0;p<getnpft(&stand->pftlist);p++)
      wet[p]=0;
  }
  else
  {
    wet=NULL;
#ifdef PERMUTE
    pvec=NULL;
#endif
  }
  gp_pft=newvec(Real,npft+ncft);
  check(gp_pft);
  gp_stand=gp_sum(&stand->pftlist,co2,climate->temp,par,daylength,
                  &gp_stand_leafon,gp_pft,&fpc_total_stand,config);

  for(l=0;l<LASTLAYER;l++)
    aet_stand[l]=green_transp[l]=0;
#ifdef PERMUTE
  for(p=0;p<getnpft(&stand->pftlist);p++)
#else
  foreachpft(pft,p,&stand->pftlist)
#endif
  {
#ifdef PERMUTE
    pft=getpft(&stand->pftlist,pvec[p]);
#endif
    /* calculate old or new phenology*/
    if (config->gsi_phenology)
      phenology_gsi(pft, climate->temp, climate->swdown, day,climate->isdailytemp,daylength,config);
    else
      leaf_phenology(pft,climate->temp,day,climate->isdailytemp,config);
    cover_stand+=pft->fpc*pft->phen;

    /* calculate albedo and FAPAR of PFT  already called in update_daily via albedo_stand*/
    albedo_pft(pft, soil->snowheight, soil->snowfraction);
    intercep_stand+=interception(&wet[p],pft,eeq,climate->prec);
    wet_all+=wet[p]*pft->fpc;
  }
  /* calc enthalpy of soil infiltration */
  if(climate->prec+melt-intercep_stand>0)
    /* assume infiltrating water is liquid and thus contains latent heat, melt water only has latent heat */
    vol_water_enth=climate->temp*c_water*(climate->prec-intercep_stand)/(climate->prec-intercep_stand+melt)+c_water2ice;
  else
    vol_water_enth=0;

  /* soil inflow: infiltration and percolation */
  if ((stand->type->landusetype!=WETLAND || stand->frac<0.0001))
  {
#ifdef DEBUG
    if(climate->prec+melt < 0)
      fprintf(stderr,"WARNING044: Negative water input to infiltration on day %d of year %d in cell (%s): rain=%g, melt=%g\n",
              day,year,sprintcoord(line,&stand->cell->coord),climate->prec, melt);
#endif
    if(stand->type->landusetype==URBAN)
    {
      runoff+=climate->prec+melt-intercep_stand;
      runoff+=infil_perc(stand,0,0,0,&return_flow_b,npft,ncft,config);
    }
    else
      runoff+=infil_perc(stand,climate->prec+melt-intercep_stand,vol_water_enth,climate->prec,&return_flow_b,npft,ncft,config);
    if(stand->type->landusetype==WETLAND)     //if stand frac is very small
    {
      runoff+= stand->cell->lateral_water/stand->frac;
      stand->cell->lateral_water=0;
    }
  }
  else if(stand->type->landusetype==WETLAND)
  {
    /* The wetland takes lateral water up to its capacity and at most LATERAL_IN_MAX per day;
     * retain the remainder up to LATERAL_FLOW_RETENTION over the cell area. */
    lateral_avail=stand->cell->lateral_water/stand->frac;
    water_in=max(0.0,climate->prec+melt-intercep_stand);
    lateral_in=min(min(lateral_avail,LATERAL_IN_MAX),max(0.0,lateral_capacity(&stand->soil)-water_in));
    stand->cell->lateral_water=(lateral_avail-lateral_in)*stand->frac;
#ifdef DEBUG
    if(climate->prec+melt < 0)
      fprintf(stderr,"WARNING044: Negative water input to infiltration on day %d of year %d in cell (%s): rain=%g, melt=%g\n",
              day,year,sprintcoord(line,&stand->cell->coord), climate->prec, melt);
#endif

    /* lateral water is liquid at air temperature; mix its enthalpy with that of rain and melt water */
    if(water_in+lateral_in>0)
      vol_water_enth=(water_in*vol_water_enth+lateral_in*(c_water*climate->temp+c_water2ice))/(water_in+lateral_in);
    runoff+= infil_perc(stand,climate->prec+lateral_in+melt-intercep_stand,vol_water_enth,climate->prec,&return_flow_b,npft,ncft,config);
  }

  /* Only excess lateral storage becomes runoff.
   * lateral_water is in cell-mm, whereas runoff is in stand-mm. */
  if(stand->cell->lateral_water>LATERAL_FLOW_RETENTION)
  {
    runoff+=(stand->cell->lateral_water-LATERAL_FLOW_RETENTION)/stand->frac;
    stand->cell->lateral_water=LATERAL_FLOW_RETENTION;
  }

  #ifdef PERMUTE
  for(p=0;p<getnpft(&stand->pftlist);p++)
#else
  foreachpft(pft,p,&stand->pftlist)
#endif
  {
/*
 *  Calculate net assimilation, i.e. gross primary production minus leaf
 *  respiration, including conversion from FPC to grid cell basis.
 *
 */
#ifdef PERMUTE
    pft=getpft(&stand->pftlist,pvec[p]);
#endif
    gpp=water_stressed(pft,aet_stand,gp_stand,gp_stand_leafon,
                       gp_pft[getpftpar(pft,id)],&gc_pft,&rd,
                       &wet[p],eeq,co2,climate->temp,par,daylength,&wdf,pft->par->id,npft,ncft,config);
    getoutput(output,RD,config)+=rd*stand->frac;
    if(gp_pft[getpftpar(pft,id)]>0.0)
    {
      getoutputindex(output,PFT_GCGP_COUNT,pft->par->id,config)++;
      getoutputindex(output,PFT_GCGP,pft->par->id,config)+=gc_pft/gp_pft[getpftpar(pft,id)];
    }

    npp=npp(pft,gtemp_air,gtemp_soil,gpp-rd-pft->npp_bnf-pft->npp_nrecovery,config);
    pft->npp_bnf=pft->npp_nrecovery=0.0;
    output->dcflux-=npp*stand->frac;
#ifdef CHECK_BALANCE
    dcflux+=npp;
#endif

#if defined IMAGE && defined COUPLED
    if(isnatural(stand))
    {
      stand->cell->npp_nat+=npp*stand->frac;
    }
#endif
    if(isnatural(stand))
      stand->cell->balance.nat_fluxes+=npp*stand->frac;
    stand->cell->balance.anpp+=npp*stand->frac;
    stand->cell->balance.agpp+=gpp*stand->frac;
    getoutput(output,NPP,config)+=npp*stand->frac;
    getoutput(output,GPP,config)+=gpp*stand->frac;
    getoutput(output,FAPAR,config) += pft->fapar * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));
    if (getlandusetype(stand) == SETASIDE_RF || getlandusetype(stand) == SETASIDE_IR || getlandusetype(stand) == SETASIDE_WETLAND)
      getoutput(output,NPP_AGR,config) += npp*stand->frac / agrfrac;

    getoutput(output,PHEN_TMIN,config)  += pft->fpc * pft->phen_gsi.tmin * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));
    getoutput(output,PHEN_TMAX,config)  += pft->fpc * pft->phen_gsi.tmax * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));
    getoutput(output,PHEN_LIGHT,config) += pft->fpc * pft->phen_gsi.light * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));
    getoutput(output,PHEN_WATER,config) += pft->fpc * pft->phen_gsi.wscal * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));
    getoutput(output,WSCAL,config)      += pft->fpc * pft->wscal * stand->frac * (1.0/(1-stand->cell->lakefrac-stand->cell->ml.reservoirfrac));


    if(isnatural(stand))
    {
      getoutputindex(output,PFT_PHEN,pft->par->id,config)+=pft->phen;
      if(config->pft_output_scaled)
        getoutputindex(output,PFT_NPP,pft->par->id,config)+=npp*stand->frac;
      else
        getoutputindex(output,PFT_NPP,pft->par->id,config)+=npp;
      getoutputindex(output,PFT_LAI,pft->par->id,config)+=actual_lai(pft);
    }
  } /* of foreachpft */
  free(gp_pft);

  /* soil outflow: evap and transpiration */
  waterbalance(stand,aet_stand,green_transp,&evap,&evap_blue,wet_all,eeq,cover_stand,
               &frac_g_evap,FALSE,config);

  transp=0;
  forrootsoillayer(l)
  {
    transp+=aet_stand[l]*stand->frac;
    getoutput(output,TRANSP_B,config)+=(aet_stand[l]-green_transp[l])*stand->frac;
  }
  getoutput(output,TRANSP,config)+=transp;
  stand->cell->balance.atransp+=transp;
  getoutput(output,INTERC,config)+=intercep_stand*stand->frac;
  getoutput(output,EVAP,config)+=evap*stand->frac;
  stand->cell->balance.aevap+=evap*stand->frac;
  stand->cell->balance.ainterc+=intercep_stand*stand->frac;
  getoutput(output,EVAP_B,config)+=evap_blue*stand->frac;
  getoutput(output,RETURN_FLOW_B,config)+=return_flow_b*stand->frac;
#if defined(IMAGE) && defined(COUPLED)
  if(stand->cell->ml.image_data!=NULL)
    stand->cell->ml.image_data->mevapotr[month] += transp + (evap + intercep_stand)*stand->frac;
#endif
  if(isnatural(stand))
    foreachpft(pft, p, &stand->pftlist)
    {
      getoutputindex(output,NV_LAI,getpftpar(pft,id),config)+=actual_lai(pft);
    }

#ifdef DAILY_ESTABLISHMENT
  if (year==911 && day==365) /* TODO: replace the hardcoded value 911 with a more indicative flag like first_year_of_spinup */
    flux_estab=establishmentpft(stand,config->pftpar,npft,config->ntypes,stand->cell->climbuf.aprec,year);
  else if (year>911)
    flux_estab=establishmentpft(stand,config->pftpar,npft,config->ntypes,stand->cell->climbuf.aprec,year);
  getoutput(output,FLUX_ESTABC,config)+=flux_estab.carbon*stand->frac;
  getoutput(output,FLUX_ESTABN,config)+=flux_estab.nitrogen*stand->frac;
  stand->cell->balance.flux_estab.carbon+=flux_estab.carbon*stand->frac;
  stand->cell->balance.flux_estab.nitrogen+=flux_estab.nitrogen*stand->frac;
  if(isnatural(stand))
    stand->cell->balance.nat_fluxes+=flux_estab.carbon*stand->frac;
  dcflux+=flux_estab.carbon;
  if(isnatural(stand))
    stand->cell->balance.nat_fluxes+=flux_estab.carbon*stand->frac;
#endif

#ifdef CHECK_BALANCE
  end = standstocks(stand).carbon + soilmethane(&stand->soil)*WC/WCH4;
  if (fabs(end -start.carbon -dcflux )>param.error_limit.stocks_fcn.carbon)
  {
    fail(INVALID_CARBON_BALANCE_ERR,config->fail_on_balance,FALSE,"Invalid carbon balance in %s: error: %.3f start: %.3f end: %.3f type: %s\n"
         "=====001: flux_estab: %.3f dcflux: %.3f methane: start: %.3f  end: %.3f dcflux: %.3f",
         __FUNCTION__,end-start.carbon-dcflux, start.carbon, end,stand->type->name,stand->cell->balance.flux_estab.carbon,stand->cell->output.dcflux,
         methane_start,soilmethane(&stand->soil)*WC/WCH4,dcflux);
  }
  water_after=(stand->cell->discharge.dmass_lake+stand->cell->discharge.dmass_river)/stand->cell->coord.area+stand->cell->ground_st+stand->cell->ground_st_am;
  water_after+=soilwater(&stand->soil)*stand->frac;
  balanceW=water_after-water_before-(climate->prec+melt)*stand->frac+
          ((stand->cell->balance.awater_flux+stand->cell->balance.atransp+stand->cell->balance.aevap+stand->cell->balance.ainterc+stand->cell->balance.aevap_lake+runoff*stand->frac+stand->cell->balance.aevap_res
              -stand->cell->balance.airrig-stand->cell->balance.aMT_water)-wfluxes_old)
          +((stand->cell->balance.excess_water+stand->cell->lateral_water)-exess_old);

  if(fabs(balanceW)>param.error_limit.w_fcn)
  {
    fail(INVALID_WATER_BALANCE_ERR,config->fail_on_balance,FALSE,"Invalid water balance in %s: day: %d balanceW: %g exess_old: %g balance.excess_water: %g lateral_in: %g water_after: %g water_before: %g prec: %g melt: %g\n"
         "=====001: evapotransp: %g aevap_lake: %g aevap_res: %g airrig: %g aMT_water: %g runoff: %g awater_flux: %g lateral_water: %g mfin-mfout: %g dmass_lake: %g\n"
         "=====002: dmassriver: %g  ground_st_am: %g ground_st: %g gw_balance:%g\n"
         "=====003: bal_lat_exess:%g groundwater:%g groundwater_new:%g standfrac:%g wa_old: %g wa: %g",
         __FUNCTION__,day,balanceW,exess_old,stand->cell->balance.excess_water,lateral_in*stand->frac,
         water_after,water_before,climate->prec*stand->frac,melt*stand->frac,transp+(intercep_stand+evap+runoff)*stand->frac,stand->cell->balance.aevap_lake,stand->cell->balance.aevap_res,stand->cell->balance.airrig,stand->cell->balance.aMT_water,
         stand->cell->discharge.drunoff,stand->cell->balance.awater_flux,stand->cell->lateral_water,((stand->cell->discharge.mfout-stand->cell->discharge.mfin)/stand->cell->coord.area),stand->cell->discharge.dmass_lake/stand->cell->coord.area,
         stand->cell->discharge.dmass_river/stand->cell->coord.area, stand->cell->ground_st_am,stand->cell->ground_st,groundwater-(stand->cell->ground_st_am+stand->cell->ground_st),
         ((stand->cell->balance.excess_water+stand->cell->lateral_water)-exess_old),groundwater,stand->cell->ground_st+stand->cell->ground_st_am,stand->frac,wa,stand->soil.wa*stand->frac);
  }
  fluxes_out.nitrogen=(stand->cell->balance.fire.nitrogen+stand->cell->balance.n_outflux+stand->cell->balance.neg_fluxes.nitrogen
      +stand->cell->balance.flux_harvest.nitrogen+stand->cell->balance.biomass_yield.nitrogen+stand->cell->balance.deforest_emissions.nitrogen)-fluxes_out.nitrogen;
  fluxes_in.nitrogen=(stand->cell->balance.flux_estab.nitrogen+stand->cell->balance.influx.nitrogen)-fluxes_in.nitrogen;
  end=0;

  foreachstand(checkstand,s,stand->cell->standlist)
    end+=standstocks(checkstand).nitrogen*checkstand->frac;
  end+=stand->cell->ml.product.fast.nitrogen+stand->cell->ml.product.slow.nitrogen+stand->cell->NO3_lateral+
      stand->cell->balance.estab_storage_grass[0].nitrogen+stand->cell->balance.estab_storage_tree[0].nitrogen+stand->cell->balance.estab_storage_grass[1].nitrogen+stand->cell->balance.estab_storage_tree[1].nitrogen;
  if (fabs(end-start.nitrogen+fluxes_out.nitrogen-fluxes_in.nitrogen)>param.error_limit.stocks_fcn.nitrogen)
  {
    fprintf(stderr,"ERROR037: Invalid nitrogen balance in %s: day: %d error: %g start: %g end: %g\n"
           "=====001: flux_estab.nitrogen: %g flux_harvest.nitrogen: %g influx: %g outflux: %g neg_fluxes: %g NO3_lateral: %g\n",
           __FUNCTION__,day,end-start.nitrogen-fluxes_in.nitrogen+fluxes_out.nitrogen,start.nitrogen, end,stand->cell->balance.flux_estab.nitrogen,stand->cell->balance.flux_harvest.nitrogen,
          fluxes_in.nitrogen,fluxes_out.nitrogen, stand->cell->balance.neg_fluxes.nitrogen,stand->cell->NO3_lateral);
    foreachstand(checkstand,s,stand->cell->standlist)
      fprintf(stderr,"=====%03d: stand: %d standfrac: %g standtype: %s iswetland: %s\n",
              s+2,s,checkstand->frac, checkstand->type->name,bool2str(checkstand->soil.iswetland));
    if(config->withlanduse)
      fprintf(stderr,"=====%03d: cropfraction_rf: %g cropfraction_irr: %g grasfrac_rf: %g grasfrac_irr: %g\n",
              s+2,crop_sum_frac(stand->cell->ml.landfrac,ncft,config->nagtree,stand->cell->ml.reservoirfrac+stand->cell->lakefrac,FALSE),
              crop_sum_frac(stand->cell->ml.landfrac,ncft,config->nagtree,stand->cell->ml.reservoirfrac+stand->cell->lakefrac,TRUE),
              stand->cell->ml.landfrac[0].grassland+stand->cell->ml.landfrac[0].others_perennial,stand->cell->ml.landfrac[1].grassland+stand->cell->ml.landfrac[1].others_perennial);
    fail(INVALID_NITROGEN_BALANCE_ERR,config->fail_on_balance,FALSE,NULL);
  }

#endif

  free(wet);
#ifdef PERMUTE
  free(pvec);
#endif
  return runoff;
} /* of 'daily_natural' */
