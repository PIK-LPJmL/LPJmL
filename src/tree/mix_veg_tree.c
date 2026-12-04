/**************************************************************************************/
/**                                                                                \n**/
/**     m  i  x  _  v  e  g  _  t  r  e  e  .  c                                   \n**/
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

void mix_veg_tree(Pft *pft,Real scaler)
{
  Pfttree *tree;
  tree=pft->data;
  pft->nind*=scaler;
  pft->bm_inc.nitrogen*=scaler;
  pft->bm_inc.carbon*=scaler; /*not necessary as Carbon should always be zero when this function is called?*/
  pft->establish.carbon*=scaler;
  pft->establish.nitrogen*=scaler;

  tree->fruit.carbon*=scaler;
  tree->fruit.nitrogen*=scaler;

  tree->turn_litt.leaf.carbon*=scaler;
  tree->turn_litt.leaf.nitrogen*=scaler;
  tree->turn_litt.root.carbon*=scaler;
  tree->turn_litt.root.nitrogen*=scaler;
} /* of 'mix_veg_tree' */

/* Convert only the transferred vegetation; the original PFT remains intact. */
static void litter_mix_tree(Pft *receiver,const Pft *source,Real weight,
                            const Config *config)
{
  Pft copy=*source;
  Pfttree tree=*(const Pfttree *)source->data;
  if(weight<=0)
    return;
  copy.data=&tree;
  copy.stand=receiver->stand;
  copy.litter=receiver->litter;
  mix_veg_tree(&copy,weight);
  if(copy.nind==0)
  {
    /* Area-based increments and fruit can outlive the last individual. */
    memset(&tree.ind,0,sizeof(tree.ind));
    memset(&tree.turn,0,sizeof(tree.turn));
    tree.excess_carbon=0;
    copy.nind=1;
  }
  /* The litter routine handles vegetation pools, not unallocated carbon. */
  receiver->stand->soil.litter.item[copy.litter].agtop.leaf.carbon+=copy.bm_inc.carbon;
  getoutput(&receiver->stand->cell->output,LITFALLC,config)+=copy.bm_inc.carbon*receiver->stand->frac;
  copy.bm_inc.carbon=0;
  litter_update_tree(&receiver->stand->soil.litter,&copy,copy.nind,config);
}

Bool mix_veg_stock_tree(Pft *pft1,Pft *pft2,Real frac1, Real frac2,const Config *config)
{
  Pfttree *tree1;
  Pfttree *tree2;
  Bool isdead=FALSE;
  Real nind,test;
  tree1=pft1->data;
  tree2=pft2->data;
  nind=(pft1->nind*frac1+pft2->nind*frac2)/(frac1+frac2);
  test=pft1->nind*frac1+pft2->nind*frac2;
  if (test>epsilon)
  {
    tree1->ind.leaf.carbon=(pft1->nind*frac1*tree1->ind.leaf.carbon+pft2->nind*frac2*tree2->ind.leaf.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->excess_carbon=(pft1->nind*frac1*tree1->excess_carbon+pft2->nind*frac2*tree2->excess_carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.root.carbon=(pft1->nind*frac1*tree1->ind.root.carbon+pft2->nind*frac2*tree2->ind.root.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.sapwood.carbon=(pft1->nind*frac1*tree1->ind.sapwood.carbon+pft2->nind*frac2*tree2->ind.sapwood.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.heartwood.carbon=(pft1->nind*frac1*tree1->ind.heartwood.carbon+pft2->nind*frac2*tree2->ind.heartwood.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.debt.carbon=(pft1->nind*frac1*tree1->ind.debt.carbon+pft2->nind*frac2*tree2->ind.debt.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.leaf.nitrogen=(pft1->nind*frac1*tree1->ind.leaf.nitrogen+pft2->nind*frac2*tree2->ind.leaf.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.root.nitrogen=(pft1->nind*frac1*tree1->ind.root.nitrogen+pft2->nind*frac2*tree2->ind.root.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.sapwood.nitrogen=(pft1->nind*frac1*tree1->ind.sapwood.nitrogen+pft2->nind*frac2*tree2->ind.sapwood.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.heartwood.nitrogen=(pft1->nind*frac1*tree1->ind.heartwood.nitrogen+pft2->nind*frac2*tree2->ind.heartwood.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->ind.debt.nitrogen=(pft1->nind*frac1*tree1->ind.debt.nitrogen+pft2->nind*frac2*tree2->ind.debt.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->turn.leaf.carbon=(pft1->nind*frac1*tree1->turn.leaf.carbon+pft2->nind*frac2*tree2->turn.leaf.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->turn.root.carbon=(pft1->nind*frac1*tree1->turn.root.carbon+pft2->nind*frac2*tree2->turn.root.carbon)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->turn.leaf.nitrogen=(pft1->nind*frac1*tree1->turn.leaf.nitrogen+pft2->nind*frac2*tree2->turn.leaf.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->turn.root.nitrogen=(pft1->nind*frac1*tree1->turn.root.nitrogen+pft2->nind*frac2*tree2->turn.root.nitrogen)/(pft1->nind*frac1+pft2->nind*frac2);
    tree1->turn_litt.leaf.carbon=(tree1->turn_litt.leaf.carbon*frac1+tree2->turn_litt.leaf.carbon*frac2)/(frac1+frac2);
    tree1->turn_litt.root.carbon=(tree1->turn_litt.root.carbon*frac1+tree2->turn_litt.root.carbon*frac2)/(frac1+frac2);
    tree1->turn_litt.leaf.nitrogen=(tree1->turn_litt.leaf.nitrogen*frac1+tree2->turn_litt.leaf.nitrogen*frac2)/(frac1+frac2);
    tree1->turn_litt.root.nitrogen=(tree1->turn_litt.root.nitrogen*frac1+tree2->turn_litt.root.nitrogen*frac2)/(frac1+frac2);
    pft1->nind=nind;
    pft1->bm_inc.nitrogen=(frac1*pft1->bm_inc.nitrogen+frac2*pft2->bm_inc.nitrogen)/(frac1+frac2);
    pft1->bm_inc.carbon=(frac1*pft1->bm_inc.carbon+frac2*pft2->bm_inc.carbon)/(frac1+frac2);
    pft1->establish.carbon=(pft1->establish.carbon*frac1+pft2->establish.carbon*frac2)/(frac1+frac2);
    pft1->establish.nitrogen=(pft1->establish.nitrogen*frac1+pft2->establish.nitrogen*frac2)/(frac1+frac2);
    tree1->fruit.carbon=(frac1*tree1->fruit.carbon+frac2*tree2->fruit.carbon)/(frac1+frac2);
    tree1->fruit.nitrogen=(frac1*tree1->fruit.nitrogen+frac2*tree2->fruit.nitrogen)/(frac1+frac2);
  }
  else
  {
    Real standfrac=pft1->stand->frac;
    /* Litter densities refer to the merged area, as do the recorded fluxes. */
    pft1->stand->frac=frac1+frac2;
    litter_mix_tree(pft1,pft1,frac1/(frac1+frac2),config);
    litter_mix_tree(pft1,pft2,frac2/(frac1+frac2),config);
    pft1->stand->frac=standfrac;
    isdead=TRUE;
  }
  return isdead;
} /* of 'mix_veg_stock_tree' */
