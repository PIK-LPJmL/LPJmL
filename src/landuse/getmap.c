/**************************************************************************************/
/**                                                                                \n**/
/**                       g  e  t  m  a  p  .  c                                   \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function gets landuse mapping from string array                            \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

void getmap(List *map,            /**< string array */
            const char *filename, /**< filename of landuse file */
            const char *name,
            Bool cftonly,
            Bool isfallow,        /**< include fallow */
            int **cftmap,
            int *cftmapsize,
            int npft,      /**< number of natural PFTs */
            int ncft,      /**< number of crop PFTs */
            Config *config /**< LPJmL configuration */
           )
{
  int *landusemap;
  if(map!=NULL)
  {
    landusemap=getcftmap(map,filename,cftonly,isfallow,npft,ncft,config);
    if(landusemap!=NULL)
    {
      if(*cftmap==NULL)
      {
        *cftmap=landusemap;
        *cftmapsize=getlistlen(map);
      }
      else
      {
        if(isroot(*config))
          cmplandusemap(filename,landusemap,getlistlen(map),
                        name,*cftmap,*cftmapsize,npft,ncft,config);
        free(landusemap);
      }
    }
    freemap(map);
  }
} /* of 'getmap' */
