/**************************************************************************************/
/**                                                                                \n**/
/**              g  e  t  v  a  r  _  n  e  t  c  d  f  .  c                       \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function gets variable and units in NetCDF file                            \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

#ifdef USE_NETCDF
#include <netcdf.h>
#ifdef USE_UDUNITS
#include <udunits2.h>
#endif
#endif

Bool getvar_netcdf(Climatefile *file,    /**< climate data file */
                   const char *filename, /**< filename */
                   const char *var,      /**< variable name or NULL */
                   const char *var_units,/**< unit of variable or NULL */
                   const char *units,    /**< units or NULL*/
                   const Config *config  /**< LPJ configuration */
                  )                      /** \return TRUE on error */
{
#ifdef USE_NETCDF
  int i,nvars,rc,ndims;
  char name[NC_MAX_NAME+1];
  nc_type type;
#ifdef USE_UDUNITS
  char *fromstr,*newstr;
  size_t len;
  ut_system* system;
  ut_unit *from,*to;
  cv_converter *conv;
  Bool isprec;
#endif
  float f;
  double d;
  if(var==NULL)
  {
    nc_inq_nvars(file->ncid,&nvars);
    for(i=0;i<nvars;i++)
    {
      nc_inq_varname(file->ncid,i,name);
      if(strcmp(name,config->netcdf.lon_bnds.name) && strcmp(name,config->netcdf.lon.standard_name) && strcmp(name,config->netcdf.lat_bnds.name) && strcmp(name,config->netcdf.lat.standard_name) && strcmp(name,config->netcdf.time.name) && strcmp(name,config->netcdf.pft_name.name) && strcmp(name,config->netcdf.depth_bnds.name) && strcmp(name,config->netcdf.time_bnds.name) && strcmp(name,config->netcdf.depth.name) && strcmp(name,config->netcdf.stand_name.name))
      {
        nc_inq_varndims(file->ncid,i,&ndims);
        if(ndims>1)
        {
          file->varid=i;
          break;
        }
      }
    }
    if(i==nvars)
    {
      if(isroot(*config))
        fprintf(stderr,"ERROR405: No variable found in '%s'.\n",filename);
      return TRUE;
    }
  }
  else if(nc_inq_varid(file->ncid,var,&file->varid))
  {
    if(isroot(*config))
      fprintf(stderr,"ERROR406: Cannot find variable '%s' in '%s'.\n",var,filename);
    return TRUE;
  }
#ifdef USE_UDUNITS
  if(units==NULL || (nc_inq_attlen(file->ncid,file->varid,"units",&len) && var_units==NULL))
  {
    file->slope=1;
    file->intercept=0;
  }
  else
  {
    ut_error_message_handler old_handler;
    /* supress warning message from udunits */
    old_handler = ut_set_error_message_handler(ut_ignore);
    system=ut_read_xml(NULL);
    /* Restore previous handler */
    ut_set_error_message_handler(old_handler);
    if(system==NULL)
    {
      file->slope=1;
      file->intercept=0;
      if(isroot(*config))
        fputs("ERROR430: Cannot initialize udunits.\n",stderr);
    }
    else
    {
      if(var_units!=NULL)
      {
        fromstr=strdup(var_units);
        if(fromstr==NULL)
        {
          ut_free_system(system);
          printallocerr("fromstr");
          return TRUE;
        }
        if(isroot(*config) && !nc_inq_attlen(file->ncid,file->varid,"units",&len))
        {
          newstr=malloc(len+1);
          if(newstr==NULL)
          {
            free(fromstr);
            ut_free_system(system);
            printallocerr("fromstr");
            return TRUE;
          }
          nc_get_att_text(file->ncid,file->varid,"units",newstr);
          if(strcmp(newstr,fromstr))
            fprintf(stderr,"WARNING408: Unit '%s' in '%s' differs from unit '%s' in configuration file.\n",
                    newstr,filename,fromstr);
          free(newstr);
        }
      }
      else
      {
        fromstr=malloc(len+1);
        if(fromstr==NULL)
        {
          ut_free_system(system);
          printallocerr("fromstr");
          return TRUE;
        }
        nc_get_att_text(file->ncid,file->varid,"units",fromstr);
        fromstr[len]='\0';
      }
      /* if unit for precipitation is mm convert it to kg/m2/day */
      if(!strcmp(units,"kg/m2/day"))
      {
        isprec=TRUE;
        if(!isdaily(*file))
          units="kg/m2/month";
      }
      else
        isprec=FALSE;
      if(!strcmp(fromstr,"mm")|| !strcmp(fromstr,"mm/day"))
      {
         free(fromstr);
         fromstr=strdup("kg/m2/day");
         if(fromstr==NULL)
         {
           printallocerr("fromstr");
           ut_free_system(system);
           return TRUE;
         }
      }
      if(!strcmp(fromstr,"-") || !strcmp(fromstr,units))
      {
        file->slope=1;
        file->intercept=0;
      }
      else
      {
        from = ut_parse(system, fromstr, UT_ASCII);
        if(from==NULL)
        {
          if(isroot(*config))
            fprintf(stderr,"WARNING404: Invalid unit %s for variable %s in '%s', assume none.\n",fromstr,(var==NULL) ? name : var,filename);
          file->slope=1;
          file->intercept=0;
        }
        else
        {
          if(isprec && strstr(units,"day")!=NULL && !isdaily(*file))
          {
            newstr=malloc(strlen(units)+3);
            if(newstr==NULL)
            {
              ut_free_system(system);
              printallocerr("newstr");
              return TRUE;
            }
            strncpy(newstr,units,strlen(units)-3);
            newstr[strlen(units)-3]='\0';
            strcat(newstr,"month");
            to = ut_parse(system, newstr, UT_ASCII);
            free(newstr);
          }
          else
            to = ut_parse(system, units, UT_ASCII);
          conv = ut_get_converter(from, to);
          if(conv==NULL)
          {
            if(isroot(*config))
              fprintf(stderr,"WARNING401: Invalid conversion for %s from %s to %s in '%s', assume none.\n",
                      (var==NULL) ? name : var,fromstr,units,filename);
            file->slope=1;
            file->intercept=0;
          }
          else
          {
            file->intercept = cv_convert_double(conv, 0.0);
            file->slope = cv_convert_double(conv, 1.0) - file->intercept;
          }
          cv_free(conv);
          ut_free(from);
          ut_free(to);
        }
#ifdef DEBUG
        printf("%s -> %s= %g %g\n",fromstr,units,file->slope,file->intercept);
#endif
      }
      free(fromstr);
      ut_free_system(system);
    }
  }
#else
  file->slope=1;
  file->intercept=0;
#endif
  nc_inq_vartype(file->ncid,file->varid,&type);
  switch(type)
  {
    case NC_INT:
      rc=nc_get_att_int(file->ncid,file->varid,"missing_value",&file->missing_value.i);
      if(rc)
      {
        rc=nc_get_att_int(file->ncid,file->varid,"_FillValue",&file->missing_value.i);
        if(rc)
        {
          fprintf(stderr,"WARNING402: Cannot read missing or fill value for %s in '%s', set to %d.\n",
                  (var==NULL) ? name : var,filename,config->netcdf.missing_value.i);
          file->missing_value.i=config->netcdf.missing_value.i;
        }
      }
      file->datatype=LPJ_INT;
      break;
    case NC_FLOAT:
      rc=nc_get_att_float(file->ncid,file->varid,"missing_value",&file->missing_value.f);
      if(rc)
      {
        rc=nc_get_att_float(file->ncid,file->varid,"_FillValue",&file->missing_value.f);
        if(rc)
        {
          fprintf(stderr,"WARNING402: Cannot read missing or fill value for %s in '%s', set to %g.\n",
                  (var==NULL) ? name : var,filename,config->netcdf.missing_value.f);
          file->missing_value.f=config->netcdf.missing_value.f;
        }
      }
      file->datatype=LPJ_FLOAT;
      break;
    case NC_SHORT:
      rc=nc_get_att_short(file->ncid,file->varid,"missing_value",&file->missing_value.s);
      if(rc)
      {
        rc=nc_get_att_short(file->ncid,file->varid,"_FillValue",&file->missing_value.s);
        if(rc)
        {
          fprintf(stderr,"WARNING402: Cannot read missing or fill value for %s in '%s', set to %d.\n",
                  (var==NULL) ? name : var,filename,config->netcdf.missing_value.s);
          file->missing_value.s=config->netcdf.missing_value.s;
        }
      }
      file->datatype=LPJ_SHORT;
      break;
    case NC_DOUBLE:
      rc=nc_get_att_double(file->ncid,file->varid,"missing_value",&file->missing_value.d);
      if(rc)
      {
        rc=nc_get_att_double(file->ncid,file->varid,"_FillValue",&file->missing_value.d);
        if(rc)
        {
          fprintf(stderr,"WARNING402: Cannot read missing or fill value for %s in '%s', set to %g.\n",
                  (var==NULL) ? name : var,filename,config->netcdf.missing_value.f);
          file->missing_value.d=config->netcdf.missing_value.f;
        }
      }
      file->datatype=LPJ_DOUBLE;
      break;
    default:
      if(isroot(*config))
        fprintf(stderr,"ERROR428: Invalid data type of %s in NetCDF file '%s'.\n",
                (var==NULL) ? name : var,filename);
      return TRUE;
  }
  if(!nc_inq_atttype(file->ncid,file->varid,"add_offset",&type))
  {
    switch(type)
    {
      case NC_FLOAT:
        nc_get_att_float(file->ncid,file->varid,"add_offset",&f);
        file->intercept+=file->slope*f;
        break;
      case NC_DOUBLE:
        nc_get_att_double(file->ncid,file->varid,"add_offset",&d);
        file->intercept+=file->slope*d;
        break;
    }
  }
  if(!nc_inq_atttype(file->ncid,file->varid,"scale_factor",&type))
  {
    switch(type)
    {
      case NC_FLOAT:
        nc_get_att_float(file->ncid,file->varid,"scale_factor",&f);
        file->slope*=f;
        break;
      case NC_DOUBLE:
        nc_get_att_double(file->ncid,file->varid,"scale_factor",&d);
        file->slope*=d;
        break;
    }
  }
  return FALSE;
#else
  return TRUE;
#endif
} /* of 'getvar_netcdf' */
