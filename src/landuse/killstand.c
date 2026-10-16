/**************************************************************************************/
/**                                                                                \n**/
/**             k  i  l  l  s  t  a  n  d  .  c                                    \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function checks for killed stands                                          \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "agriculture.h"

void killstand(Cell *cell,          /**< cell pointer */
               int npft,            /**< number of natural PFTs */
               int ncft,            /**< number of crop PFTs */
               Bool with_tillage,   /**< tillage possible */
               Bool intercrop,      /**< intercropping possible */
               int year,            /**< simulation year (AD) */
               const Config *config /**< LPJmL configuration */
              )
{
  Stand *stand;
  int s;
  Irrigation *data;
  Bool irrig;
  foreachstand(stand,s,cell->standlist)
  {
    if(stand->frac==0)
    {
      cutpfts(stand,config);
      stand->type=&kill_stand;
    }
    if(stand->type->landusetype==KILL)
    {
      /* Surface-routing storage; daily runoff has already been booked here. */
      cell->discharge.dmass_lake+=pond_runoff(stand,stand->soil.pond_water,config)*stand->frac*cell->coord.area;
      if(stand->data!=NULL)
      {
        data=stand->data;
        irrig=data->irrigation;
      }
      else
        irrig=FALSE;
      if(stand->frac>0)
        check_stand_fracs(cell,cell->lakefrac+cell->ml.reservoirfrac,TRUE);
      if(setaside(cell,stand,with_tillage,intercrop,npft,ncft,irrig,stand->soil.iswetland,year,config))
      {
        delstand(cell->standlist,s);
        s--; /* stand has been killed, adjust stand index */
      }
    }
  }
  check_stand_fracs(cell,cell->lakefrac+cell->ml.reservoirfrac,TRUE);
} /* of 'killstand' */
