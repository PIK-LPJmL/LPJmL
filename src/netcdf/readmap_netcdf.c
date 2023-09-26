/**************************************************************************************/
/**                                                                                \n**/
/**              r  e  a  d  m  a  p  _  n  e  t  c  d   f  .  c                   \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function reads string array from NetCDF file                               \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

#if defined(USE_NETCDF) || defined(USE_NETCDF4)

#include <netcdf.h>

List *readmap_netcdf(int ncid,        /**< id of NetcDF file */
                     const char *name /**< name of map to read */
                    )                 /** \return Map array or NULL */
{
  List *map=NULL;
  size_t len,offset[2],count[2];
  char *s;
  nc_type type;
  int i,rc,var_id,ndims,*dimids;
  rc=nc_inq_varid(ncid,name,&var_id);
  if(!rc)
  {
    nc_inq_vartype(ncid,var_id,&type);
    if(type==NC_CHAR)
    {
      nc_inq_varndims(ncid,var_id,&ndims);
      dimids=newvec(int,ndims);
      if(dimids==NULL)
      {
        printallocerr("dimids");
        return NULL;
      }
      nc_inq_vardimid(ncid,var_id,dimids);
      nc_inq_dimlen(ncid,dimids[0],&len);
      map=newlist(len);
      if(map==NULL)
      {
        printallocerr(name);
        return NULL;
      }
      nc_inq_dimlen(ncid,dimids[1],&len);
      s=malloc(len);
      if(s==NULL)
      {
        printallocerr("s");
        return NULL;
      }
      offset[1]=0;
      count[0]=1;
      count[1]=len;
      for(i=0;i<getlistlen(map);i++)
      {
        offset[0]=i;
        rc=nc_get_vara_text(ncid,var_id,offset,count,s);
        if(!strcmp(s,NULL_NAME) || strlen(s)==0)
          getlistitem(map,i)=NULL;
        else
        {
          getlistitem(map,i)=strdup(s);
          if(getlistitem(map,i)==NULL)
            printallocerr("name");
        }
      }
      free(s);
      free(dimids);
    }
  }
  return map;
} /* of 'readmap_netcdf' */

#endif
