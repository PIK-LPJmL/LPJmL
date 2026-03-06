/**************************************************************************************/
/**                                                                                \n**/
/**        t u r n o v e r _ d a i l y _ t r e e . c                               \n**/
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

static void f_turnover_tree(Pft *pft,       /**< pointer to tree PFT */
                            int day,        /**< day (1..365) */
                            const Config *config, /**< LPJmL configuration */
                            Real factor
                          )
{
  Pfttree *tree;
  Pfttreepar *treepar;
  tree=pft->data;
  treepar=pft->par->data;

  tree->turn.leaf.carbon+=tree->ind.leaf.carbon*treepar->turnover.leaf*factor;
  tree->turn.leaf.nitrogen+=tree->ind.leaf.nitrogen*treepar->turnover.leaf*factor;
  tree->turn_litt.leaf.carbon+=tree->ind.leaf.carbon*treepar->turnover.leaf*factor*pft->nind;
  tree->turn_litt.leaf.nitrogen+=tree->ind.leaf.nitrogen*treepar->turnover.leaf*factor*pft->nind;
  pft->stand->soil.litter.item[pft->litter].agtop.leaf.carbon+=tree->ind.leaf.carbon*treepar->turnover.leaf*factor*pft->nind;
  getoutput(&pft->stand->cell->output,LITFALLC,config)+=tree->ind.leaf.carbon*treepar->turnover.leaf*factor*pft->nind*pft->stand->frac;
  pft->stand->soil.litter.item[pft->litter].agtop.leaf.nitrogen+=tree->ind.leaf.nitrogen*treepar->turnover.leaf*factor*pft->nind*pft->par->fn_turnover;
  getoutput(&pft->stand->cell->output,LITFALLN,config)+=tree->ind.leaf.nitrogen*treepar->turnover.leaf*factor*pft->nind*pft->stand->frac*pft->par->fn_turnover;
  pft->bm_inc.nitrogen+=tree->ind.leaf.nitrogen*treepar->turnover.leaf*factor*pft->nind*(1-pft->par->fn_turnover);
  update_fbd_tree(&pft->stand->soil.litter,pft->par->fuelbulkdensity,tree->ind.leaf.carbon*treepar->turnover.leaf*factor*pft->nind,0);
} /* of 'f_turnover_tree' */

void turnover_daily_tree(Litter *litter, /**< pointer to litter data */
                         Pft *pft,       /**< pointer to tree PFT */
                         Real temp,      /**< air temperature (deg C) */
                         int day,        /**< day (1..365) */
                         Bool isdaily,   /**< daily temperature data? */
                         const Config *config /**< LPJmL configuration */
                        )
{
  Pfttree *tree;
  Pfttreepar *treepar;
  tree=pft->data;
  treepar=pft->par->data;
  Real gddtw;
  gddtw=temp-((isdaily) ? getpftpar(pft,twmax_daily) : getpftpar(pft,twmax));
  tree->gddtw+=(gddtw>0.0) ? gddtw : 0.0;

  switch(getpftpar(pft,phenology))
  {
    case SUMMERGREEN:
      if(!tree->isphen)
      {
        if(pft->aphen>treepar->aphen_max || (pft->stand->cell->coord.lat>=0.0 && day==COLDEST_DAY_NHEMISPHERE-1) ||
           (pft->stand->cell->coord.lat<0.0 && day==COLDEST_DAY_SHEMISPHERE-1))
        {
          f_turnover_tree(pft,day,config,1.0);
          pft->phen=0.0;
          tree->isphen=TRUE;
        }
        else if(pft->phen<=0.1 && pft->aphen>treepar->aphen_min)
        {
          f_turnover_tree(pft,day,config,1.0);
          pft->phen=0.0;
          tree->isphen=TRUE;
        }
      }
      break;
    case RAINGREEN:
      if(!tree->isphen)
      {
        if(pft->aphen>treepar->aphen_max || day==pft->stand->cell->climbuf.startday_rainyseason-1)
        {
          f_turnover_tree(pft,day,config,1.0);
          pft->phen=0.0;
          tree->isphen=TRUE;
        }
        else if(pft->phen<=0.1 && pft->aphen>treepar->aphen_min)
        {
          f_turnover_tree(pft,day,config,1.0);
          pft->phen=0.0;
          tree->isphen=TRUE;
        }
      }
      break;
    default:
      f_turnover_tree(pft,day,config,1.0/NDAYYEAR);
      break;
  } /*switch*/
} /* of 'turnover_daily_tree' */
