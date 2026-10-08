/**************************************************************************************/
/**                                                                                \n**/
/**                     e  q  u  i  l  s  o  m  . c                                \n**/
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
#include "wetland.h"

/**
 *  DESCRIPTION
 *
 *  Analytically solves differential flux equations for fast and slow SOM 
 *  pools assuming annual litter inputs close to long term equilibrium
 *
 */

void equilsom(Cell *cell,           /**< pointer to cell */
              int ntotpft,          /**< total number of PFTs */
              const Pftpar pftpar[], /**< PFT parameter array */
              Bool nremove,         /**< remove mineral N */
              int year,             /**< simulation year */
              const Config *config  /**< LPJmL configuration */
             )
{
  int s;
  Stand *stand;
  foreachstand(stand,s,cell->standlist)
  {
    equilsoil(&stand->soil,ntotpft,pftpar,stand->type->landusetype == WETLAND,
              nremove,config->equilsoil_relaxation);
    if(config->soilpar_option==NO_FIXED_SOILPAR ||
       (config->soilpar_option==FIXED_SOILPAR &&
        year<config->soilpar_fixyear))
      pedotransfer(stand,NULL,NULL,stand->frac,
                   config->fail_on_balance);
  }
} /* of 'equilsom' */
