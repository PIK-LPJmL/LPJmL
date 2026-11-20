/**************************************************************************************/
/**                                                                                \n**/
/**             r  i  c  e  _  i  s  d  r  a  i  n  a  g  e  .  c                  \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function checks whether rice drainage is enabled                           \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "crop.h"

/* Non-rice stands always retain normal drainage and irrigation rules. */
Bool rice_isdrainage(const Stand *stand,  /**< pointer to stand data */
                     const Config *config /**< LPJmL configuration */
                    )                     /** \return TRUE if drainage is enabled or rice is absent */
{
  const Pft *pft;
  int p;
  foreachpft(pft,p,&stand->pftlist)
    if(pft->par->id==config->rice_pft)
      return ((const Pftcrop *)pft->data)->isdrainage;
  return TRUE;
} /* of 'rice_isdrainage' */
