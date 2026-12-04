/**************************************************************************************/
/**                                                                                \n**/
/**                m  o  r  t  a  l  i  t  y  _  t  r  e  e  .  c                  \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "tree.h"

#define inun_mort 0.9

#define ramp_gddtw 400.0 /* ramp for heat damage function. Above 200      */
                         /* growing degree days above the upper limit tw, */
                         /* establishment is zero and mortality 100%      */

/*
 *
 *     Function mortality
 *
 *     Tree background and stress mortality
 *
 */

Bool mortality_tree(Litter *litter,   /**< Litter                              */
                    Pft *pft,         /**< Pointer to pft                      */
                    Real turnover_ind,/**< indivudual turnover                 */
                    Real mtemp_max,   /**< maximum temperature of month (deg C)*/
                    Real natfrac,     /**< natural and wetland fraction        */
                    Bool isdaily,     /**< daily temperature data (TRUE/FALSE) */
                    const Config *config /**< LPJmL configuration              */
                   )                  /** \return TRUE on death                */
{
  Real mort,mort_bg,bm_delta,heatstress,nind_kill,mort_max;
  Pfttree *tree;
  tree=pft->data;
  bm_delta=0;
  mort_bg=0;
  if(pft->nind>0)
  {
    bm_delta=pft->bm_inc.carbon/pft->nind-turnover_ind;
    if(bm_delta<0)
      bm_delta=0;
    if (pft->par->cultivation_type==BIOMASS)
      mort_max=0.005;
    else
      mort_max=pft->par->mort_max;

    /* switch off background mortality in case of prescribed land cover */
    if (pft->stand->prescribe_landcover==LANDCOVERFPC && isnatural(pft->stand))
      mort = 0.0;
    else if(tree->ind.leaf.carbon>0)
      mort=mort_max/(1+param.k_mort*bm_delta/tree->ind.leaf.carbon/pft->par->sla);
    else
      mort=0.0;
    mort_bg=mort; /* background (growth-efficiency) mortality, before heat/inundation stress */
    if(mtemp_max>((isdaily) ? pft->par->twmax_daily : pft->par->twmax))
    {
      heatstress=tree->gddtw/ramp_gddtw;
      if(heatstress>1)
        heatstress=1;
      mort+=heatstress;
    }
    else
      heatstress=0;

//  inundation stress

    mort+=mort_max*max(0,(1-pow(inun_mort,pft->inun_stress)));
    nind_kill=(mort>1) ? pft->nind : pft->nind*mort;
    /* bm_inc.carbon was already allocated to the tissue pools, so it must not enter the litter */
    pft->bm_inc.carbon=0;
    litter_update_tree(litter,pft,nind_kill,config);
    if(pft->nind>0)
      pft->bm_inc.nitrogen*=(pft->nind-nind_kill)/pft->nind;
    pft->nind-=nind_kill;
    fpc_tree(pft);
    if(isnatural(pft->stand))
    {
      getoutputindex(&pft->stand->cell->output,PFT_MORT,pft->par->id,config)+=min(mort,1)*pft->stand->frac/natfrac;
      getoutputindex(&pft->stand->cell->output,PFT_MORT_BACKGROUND,pft->par->id,config)+=min(mort_bg,1)*pft->stand->frac/natfrac;
    }
  }
  return isneg_tree(pft);
} /* of 'mortality_tree' */
