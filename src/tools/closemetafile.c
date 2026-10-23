/**************************************************************************************/
/**                                                                                \n**/
/**                   c  l  o  s  e  m  e  t  a  f  i  l  e  .  c                  \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function closes a JSON meta file                                           \n**/
/**     The read-marking table in json_read belongs to the configuration           \n**/
/**     file. Metafile reads are tracked in a separate scope that is               \n**/
/**     discarded here                                                             \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include <json-c/json.h>
#include "lpj.h"

void closemetafile(LPJfile *file)
{
  json_read_scope_close();
  json_object_put(file);
} /* of 'closemetafile' */
