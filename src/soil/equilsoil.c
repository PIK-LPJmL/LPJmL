/**************************************************************************************/
/**                                                                                \n**/
/**                     e  q  u  i  l  s  o  i  l  . c                             \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     SOIL DECOMPOSITION EQUILIBRIUM CALCULATION                                 \n**/
/**                                                                                \n**/
/**     Analytical solution of differential flux equations for fast and            \n**/
/**     slow soil carbon pools.  Needs be to called several times to reach         \n**/
/**     equilibrium.                                                               \n**/
/**                                                                                \n**/
/**       Rate of change of soil pool size = litter input - decomposition          \n**/
/**         (5) dc/dt = litter_decom - kc                                          \n**/
/**       At equilibrium,                                                          \n**/
/**         (6) dc/dt = 0                                                          \n**/
/**       From (5) & (6),                                                          \n**/
/**         (7) c = litter_decom / k                                               \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include <float.h>

static Bool update_pool(Real *pool,Real input,Real rate,Real relaxation)
{
  Real target;
  if(!isfinite(rate) || rate<=EQUILSOIL_MIN_DECAY_RATE ||
     !isfinite(input) || input<0 || relaxation==0)
    return FALSE;
  /* Check the quotient before division, including builds with FPE traps. */
  if(rate<1 && input>DBL_MAX*rate)
    return FALSE;
  target=input/rate;
  if(!isfinite(target))
    return FALSE;
  *pool=(1-relaxation)*(*pool)+relaxation*target;
  return TRUE;
}

static Bool update_n_pool(Real *pool,Real litter,Real immo,Real loss,
                          Real exposure,Real days,Real relaxation)
{
  Real input,rate;
  if(!isfinite(days) || days<=0 || !isfinite(exposure) || exposure<=0 ||
     !isfinite(litter) || litter<0 || !isfinite(immo) || immo<0 ||
     !isfinite(loss) || loss<=0 || litter>DBL_MAX-immo)
    return FALSE;
  /* k_N reproduces the measured loss at the time-weighted donor stock. */
  if((exposure<1 && loss>DBL_MAX*exposure) ||
     (days<1 && litter+immo>DBL_MAX*days))
    return FALSE;
  rate=loss/exposure;
  input=(litter+immo)/days;
  return update_pool(pool,input,rate,relaxation);
}

void equilsoil(Soil *soil,            /**< pointer to soil data */
               int ntotpft,           /**< total number of PFTs */
               const Pftpar pftpar[], /**< PFT parameter array */
               Bool iswetland,        /**< stand is wetland (TRUE/FALSE) */
               Bool nremove,          /**< remove mineral N */
               Real relaxation        /**< fraction of the equilibrium adjustment */
              )                       /** \return void         */
{
  int l,p;
  Real epsilon_gas, soilmoist, V;
  Poolpar sum;
  Real input_fast,input_slow;
  Bool valid_fast,valid_slow;
  if(soil->count<=0)
    return;

  /* calculate c_shift */
  forrootsoillayer(l)
  {
    if(nremove)
    {
      V=getV(soil,l);  /*soil air content (m3 air/m3 soil)*/
      soilmoist=getsoilmoist(soil,l);
      epsilon_gas=getepsilon_O2(V,soilmoist,soil->wsat[l],BO2);
      soil->O2[l]=p_s/R_gas/(10+273.15)*O2s*WO2*soildepth[l]*epsilon_gas/1000; /*266 g/m3 converted to g/m2 per layer*/
      epsilon_gas=getepsilon_CH4(V,soilmoist,soil->wsat[l],BCH4);
      soil->CH4[l]=p_s/R_gas/(10+273.15)*param.pch4*1e-9*WCH4*soildepth[l]*epsilon_gas/1000;    /* corresponding to atmospheric CH4 concentration to g/m2 per layer*/
    }
    soil->decay_rate[l].fast/=soil->count;
    soil->decay_rate[l].slow/=soil->count;
  }
  for(p=0;p<ntotpft;p++)
  {
    sum.fast=sum.slow=0;
    valid_fast=valid_slow=TRUE;
    forrootsoillayer(l)
    {
      if(soil->socfraction[l][p]>0)
      {
        if(!isfinite(soil->decay_rate[l].fast) ||
           soil->decay_rate[l].fast<0)
          valid_fast=FALSE;
        else
          sum.fast+=soil->decay_rate[l].fast*soil->socfraction[l][p];
        if(!isfinite(soil->decay_rate[l].slow) ||
           soil->decay_rate[l].slow<0)
          valid_slow=FALSE;
        else
          sum.slow+=soil->decay_rate[l].slow*soil->socfraction[l][p];
      }
    }
    /* Small positive rates still allocate input; zero rates give zero weight.
     * Retain allocation for invalid rates or a zero weighted sum. */
    forrootsoillayer(l)
    {
      if(valid_fast && isfinite(sum.fast) && sum.fast>0)
        soil->c_shift[l][p].fast=soil->socfraction[l][p]>0 ?
          soil->decay_rate[l].fast*soil->socfraction[l][p]/sum.fast : 0;
      if(valid_slow && isfinite(sum.slow) && sum.slow>0)
        soil->c_shift[l][p].slow=soil->socfraction[l][p]>0 ?
          soil->decay_rate[l].slow*soil->socfraction[l][p]/sum.slow : 0;
    }
  }

  /* Calculate targets separately; unavailable targets must not erase stocks. */
  for(p=0;p<ntotpft;p++)
  {
    soil->decomp_litter_pft[p].carbon/=soil->count;
    soil->decomp_litter_pft[p].nitrogen/=soil->count;
  }
  forrootsoillayer(l)
  {
    input_fast=input_slow=0;
    for(p=0;p<ntotpft;p++)
    {
      input_fast+=param.fastfrac*soil->decomp_litter_pft[p].carbon*soil->c_shift[l][p].fast;
      input_slow+=(1-param.fastfrac)*soil->decomp_litter_pft[p].carbon*soil->c_shift[l][p].slow;
    }
    update_pool(&soil->pool[l].fast.carbon,input_fast,soil->decay_rate[l].fast,relaxation);
    update_pool(&soil->pool[l].slow.carbon,input_slow,soil->decay_rate[l].slow,relaxation);
    /* Local N inputs include immobilization without carbon-weight redistribution.
     * New c_shift weights require remeasurement in the following window. */
    update_n_pool(&soil->pool[l].fast.nitrogen,soil->som_n_litter[l].fast,
                  soil->som_n_immo[l].fast,soil->som_n_loss[l].fast,
                  soil->som_n_exposure[l].fast,soil->count,relaxation);
    update_n_pool(&soil->pool[l].slow.nitrogen,soil->som_n_litter[l].slow,
                  soil->som_n_immo[l].slow,soil->som_n_loss[l].slow,
                  soil->som_n_exposure[l].slow,soil->count,relaxation);
  }

  if(nremove)
    forrootsoillayer(l)
      soil->NH4[l]=soil->NO3[l]=0.0;

}
