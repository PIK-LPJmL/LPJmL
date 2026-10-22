/**************************************************************************************/
/**                                                                                \n**/
/**              f  r  e  a  d  s  o  i  l  .  c                                   \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function reads soil data from restart file                                 \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

#define readrealarray(file,name,var,size) if(bstruct_readrealarray(file,name,var,size)) return TRUE
#define readreal(file,name,var) if(bstruct_readreal(file,name,var)) return TRUE
#define readint(file,name,var) if(bstruct_readint(file,name,var)) return TRUE
#define readbool(file,name,var) if(bstruct_readbool(file,name,var)) return TRUE

Bool freadpoolpararray(Bstruct file,const char *name,Poolpar *pool,int size)
{
  int i,n;
  if(bstruct_readbeginarray(file,name,&n))
    return TRUE;
  if(n!=size)
  {
    fprintf(stderr,"ERROR227: Size of %s=%d is not %d.\n",
            name,n,size);
    return TRUE;
  }
  for(i=0;i<size;i++)
  {
    if(bstruct_readbeginstruct(file,NULL))
      return TRUE;
    readreal(file,"slow",&pool[i].slow);
    readreal(file,"fast",&pool[i].fast);
    if(bstruct_readendstruct(file,NULL))
      return TRUE;
  }
  return bstruct_readendarray(file,name);
} /* of 'freadpoolpararray' */

Bool freadsoil(Bstruct file,           /**< pointer to restart file */
               const char *name,       /**< name of object */
               Soil *soil,             /**< Pointer to soil data */
               const Soilpar *soilpar, /**< soil parameter array */
               const Pftpar pftpar[],  /**< PFT parameter array */
               int ntotpft             /**< total number of PFTs */
              )            /** \return TRUE on error */
{
  int l,size;
  soil->par=soilpar;
  if(bstruct_readbeginstruct(file,name))
    return TRUE;
  if(bstruct_readbeginarray(file,"pool",&size))
    return TRUE;
  if(size!=LASTLAYER)
  {
    fprintf(stderr,"ERROR227: Size of pool=%d is not %d.\n",
            size,LASTLAYER);
    return TRUE;
  }
  forrootsoillayer(l)
  {
    if(freadpool(file,NULL,soil->pool+l))
    {
      fprintf(stderr,"ERROR227: Cannot read pool for layer %d.\n",l);
      return TRUE;
    }
  }
  if(bstruct_readendarray(file,"pool"))
    return TRUE;
  forrootsoillayer(l)
    soil->organic_frac[l]=min(1,max(0,
      ((soil->pool[l].fast.carbon+soil->pool[l].slow.carbon)/
       (soildepth[l]/1000))/MAX_SOM_C_DENSITY));
  soil->organic_frac[BOTTOMLAYER]=0;
  if(bstruct_readbeginarray(file,"c_shift",&size))
    return TRUE;
  if(size!=LASTLAYER)
  {
    fprintf(stderr,"ERROR227: Size of c_shift=%d is not %d.\n",
            size,LASTLAYER);
    return TRUE;
  }
  forrootsoillayer(l)
  {
    soil->c_shift[l]=newvec(Poolpar,ntotpft);
    if(soil->c_shift[l]==NULL)
    {
      printallocerr("c_shift");
      return TRUE;
    }
    if(freadpoolpararray(file,NULL,soil->c_shift[l],ntotpft))
      return TRUE;
  }
  if(bstruct_readendarray(file,"c_shift"))
    return TRUE;
  if(bstruct_readbeginarray(file,"socfraction",&size))
    return TRUE;
  if(size!=LASTLAYER)
  {
    fprintf(stderr,"ERROR227: Size of socfraction=%d is not %d.\n",
            size,LASTLAYER);
    return TRUE;
  }
  forrootsoillayer(l)
  {
    soil->socfraction[l]=newvec(Real,ntotpft);
    if(soil->socfraction[l]==NULL)
    {
      printallocerr("socfraction");
      return TRUE;
    }
    if(bstruct_readrealarray(file,NULL,soil->socfraction[l],ntotpft))
      return TRUE;
  }
  if(bstruct_readendarray(file,"socfraction"))
    return TRUE;
  if(freadlitter(file,"litter",&soil->litter,pftpar,ntotpft))
    return TRUE;
  readrealarray(file,"NO3",soil->NO3,LASTLAYER);
  readrealarray(file,"NH4",soil->NH4,LASTLAYER);
  readrealarray(file,"CH4",soil->CH4,LASTLAYER);
  readrealarray(file,"O2",soil->O2,LASTLAYER);
  readrealarray(file,"wsat",soil->wsat, NSOILLAYER);
  readrealarray(file,"wpwp",soil->wpwp, NSOILLAYER);
  readrealarray(file,"wfc",soil->wfc, NSOILLAYER);
  readrealarray(file,"whc",soil->whc, NSOILLAYER);
  readrealarray(file,"whcs",soil->whcs, NSOILLAYER);
  readrealarray(file,"wpwwps",soil->wpwps, NSOILLAYER);
  readrealarray(file,"wsats",soil->wsats, NSOILLAYER);
  readrealarray(file,"beta_soil",soil->beta_soil, NSOILLAYER);
  readrealarray(file,"bulkdens",soil->bulkdens, NSOILLAYER);
  readrealarray(file,"k_dry",soil->k_dry, NSOILLAYER);
  readrealarray(file,"Ks",soil->Ks, NSOILLAYER);
  readrealarray(file,"b",soil->b, NSOILLAYER);
  readrealarray(file,"psi_sat",soil->psi_sat, NSOILLAYER);
  readrealarray(file,"df_tillage",soil->df_tillage, NTILLLAYER);
  readrealarray(file,"w",soil->w,NSOILLAYER);
  readreal(file,"w_evap",&soil->w_evap);
  readrealarray(file,"w_fw",soil->w_fw,NSOILLAYER);
  readreal(file,"snowpack",&soil->snowpack);
  readreal(file,"snowheight",&soil->snowheight);
  readreal(file,"snowfraction",&soil->snowfraction);
  readrealarray(file,"temp",soil->temp,NSOILLAYER+1);
  readrealarray(file,"amean_temp",soil->amean_temp,NSOILLAYER+1);
  readrealarray(file,"enth",soil->enth,NHEATGRIDP);
  readrealarray(file,"wi_abs_enth_adj",soil->wi_abs_enth_adj,NSOILLAYER);
  readrealarray(file,"soil_abs_enth_adj",soil->sol_abs_enth_adj,NSOILLAYER);
  readrealarray(file,"ice_depth",soil->ice_depth,NSOILLAYER);
  readrealarray(file,"ice_fw",soil->ice_fw,NSOILLAYER);
  readrealarray(file,"freeze_depth",soil->freeze_depth,NSOILLAYER);
  readrealarray(file,"ice_pwp",soil->ice_pwp,NSOILLAYER);
  readrealarray(file,"perc_energy",soil->perc_energy,NSOILLAYER);
  readreal(file,"mean_maxthaw",&soil->mean_maxthaw);
  readreal(file,"rw_buffer",&soil->rw_buffer);
#ifdef MICRO_HEATING
  foreachsoillayer(l) soil->decomC[l]=soil->micro_heating[l]=0;
#endif
  if(freadpoolpararray(file,"k_mean",soil->k_mean,LASTLAYER))
    return TRUE;
  if(freadpoolpararray(file,"decay_rate",soil->decay_rate,LASTLAYER))
    return TRUE;
  if(!bstruct_isdefined(file,"som_n_litter"))
  {
    fprintf(stderr,"SOM nitrogen accounting missing; regenerate restart with this version.\n");
    return TRUE;
  }
  if(freadpoolpararray(file,"som_n_litter",soil->som_n_litter,LASTLAYER))
    return TRUE;
  if(freadpoolpararray(file,"som_n_immo",soil->som_n_immo,LASTLAYER))
    return TRUE;
  if(freadpoolpararray(file,"som_n_loss",soil->som_n_loss,LASTLAYER))
    return TRUE;
  if(freadpoolpararray(file,"som_n_exposure",soil->som_n_exposure,LASTLAYER))
    return TRUE;
  if(freadstocks(file,"decomp_litter_mean",&soil->decomp_litter_mean))
    return TRUE;
  soil->decomp_litter_pft=newvec(Stocks,ntotpft);
  if(soil->decomp_litter_pft==NULL)
  {
    printallocerr("decomp_litter_pft");
    return TRUE;
  }
  if(freadstocksarray(file,"decomp_litter_pft",soil->decomp_litter_pft,ntotpft))
    return TRUE;
  readint(file,"count",&soil->count);
#ifdef MICRO_HEATING
  foreachsoillayer(l) soil->decomC[l]=soil->micro_heating[l]=0;
#endif
  soil->YEDOMA=0;
//  soil->snowheight=soil->snowfraction=0;
  readreal(file,"wtable",&soil->wtable);
  if(!bstruct_isdefined(file,"pond_water"))
  {
    fprintf(stderr,"Pond restart state missing; regenerate restart with pond support.\n");
    return TRUE;
  }
  readreal(file,"pond_water",&soil->pond_water);
  readreal(file,"pond_green",&soil->pond_green);
  readreal(file,"pond_energy",&soil->pond_energy);
  readreal(file,"pond_no3",&soil->pond_no3);
  readreal(file,"pond_nh4",&soil->pond_nh4);
  if(soil->pond_water<0 || soil->pond_green<0 || soil->pond_green>soil->pond_water+epsilon ||
     soil->pond_no3<0 || soil->pond_nh4<0)
    return TRUE;
  readreal(file,"wa",&soil->wa);
  readbool(file,"iswetland",&soil->iswetland);
  readreal(file,"snowdens",&soil->snowdens);
  readreal(file,"fastfrac",&soil->fastfrac);
  return bstruct_readendstruct(file,name);
} /* of 'freadsoil' */
