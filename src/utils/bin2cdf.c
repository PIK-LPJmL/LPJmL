/**************************************************************************************/
/**                                                                                \n**/
/**                b  i  n  2  c  d  f  .  c                                       \n**/
/**                                                                                \n**/
/**     Converts binary output file into NetCDF data file                          \n**/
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
#include <time.h>

#define error(rc) if(rc) {free(lon);free(lon_bnds);free(lat);free(lat_bnds);free(year);free(time_bnds);fprintf(stderr,"ERROR427: Cannot write '%s': %s.\n",filename,nc_strerror(rc)); nc_close(cdf->ncid); free(cdf);return NULL;}
#define checkptr(ptr) if(ptr==NULL) { printallocerr(#ptr); free(lon);free(lon_bnds);free(lat);free(lat_bnds);free(year);free(time_bnds); free(layer); free(midlayer); free(bnds); nc_close(cdf->ncid); free(cdf);return NULL;}
#define put_att_text(ncid,var,name,s) if(s!=NULL && strlen(s)) {rc=nc_put_att_text(ncid,var,name,strlen(s),s); error(rc);}

#define USAGE "Usage: %s [-h] [-v] [-clm] [-floatgrid] [-doublegrid] [-revlat] [-days]\n       [-absyear] [-firstyear y] [-baseyear y] [-nbands n] [-nstep n] [-timestep t] \n       [-cellsize size] [-swap] [[-attr name=value]..] [-global] [-short]\n       [-compress level] [-units u] [-nounit u] [-descr d] [-missing_value val] [-scale s] [-notime] [-metafile]\n       [-map name] [-config file] [-netcdf4] [varname gridfile] binfile netcdffile\n"
#define ERR_USAGE USAGE "\nTry \"%s --help\" for more information.\n"

typedef struct
{
  Coord_array *index;
  int ncid;
  int varid;
} Cdf;

static Cdf *create_cdf(const char *filename,
                       Map *map,
                       const char *map_name,
                       const char *cmdline,
                       const char *source,
                       const char *history,
                       const char *name,
                       const char *units,
                       const char *standard_name,
                       const char *long_name,
                       Netcdf_config *netcdf_config,
                       const Attr *global_attrs,
                       int n_global,
                       Type type,
                       Header header,
                       int baseyear,
                       Bool ispft,
                       int compress,
                       Coord_array *array,
                       Bool with_days,
                       Bool absyear,
                       Bool notime,
                       Bool isnetcdf4)
{
  Cdf *cdf;
  double *lon,*lat,*lon_bnds,*lat_bnds;
  double *layer=NULL,*bnds=NULL,*midlayer=NULL,*time_bnds=NULL;
  double *year=NULL;
  int i,rc,dim[4],dim2[2],dimids[2],start;
  size_t chunk[4],offset[2],count[2];
  char *s;
  const char *ptr;
  int len_dim_id;
  time_t t;
  int time_var_id,lat_var_id,lon_var_id,time_dim_id,lat_dim_id,lon_dim_id,map_dim_id,bnds_var_id,bnds_dim_id,pft_var_id;
  int time_bnds_var_id;
  int lon_bnds_var_id,lat_bnds_var_id;
  int pft_dim_id,varid;
  int len,*pft;
  cdf=new(Cdf);
  /* set lon/lat vectors */
  if(setlatlon(&lat,&lon,&lat_bnds,&lon_bnds,array))
  {
    free(cdf);
    return NULL;
  }
  if(!notime)
  {
    /* set time vectors */
    if(settimeaxis(&year,&time_bnds,header.nyear*header.timestep,header.nstep,header.timestep,
                   header.firstyear,baseyear,FALSE,with_days,absyear,filename))
    {
      free(lat);
      free(lat_bnds);
      free(lon);
      free(lon_bnds);
      free(cdf);
      return NULL;
    }
  }
  cdf->index=array;
  rc=nc_create(filename,(isnetcdf4) ? NC_CLOBBER|NC_NETCDF4 : NC_CLOBBER,&cdf->ncid);
  if(rc)
  {
    fprintf(stderr,"ERROR426: Cannot create file '%s': %s.\n",
            filename,nc_strerror(rc));
    free(year);
    free(time_bnds);
    free(lon);
    free(lat);
    free(lon_bnds);
    free(lat_bnds);
    free(cdf);
    return NULL;
  }
  rc=nc_def_dim(cdf->ncid,netcdf_config->bnds_name,2,&bnds_dim_id);
  error(rc);
  if(!notime)
  {
    rc=nc_def_dim(cdf->ncid,netcdf_config->time.dim,header.nyear*header.nstep,&time_dim_id);
    error(rc);
    dimids[0]=time_dim_id;
    dimids[1]=bnds_dim_id;
    rc=nc_def_var(cdf->ncid,netcdf_config->time_bnds.name,NC_DOUBLE,2,dimids,&time_bnds_var_id);
    error(rc);
    rc=nc_def_var(cdf->ncid,netcdf_config->time.name,NC_DOUBLE,1,&time_dim_id,&time_var_id);
    error(rc);
  }
  rc=nc_def_dim(cdf->ncid,netcdf_config->lat.dim,array->nlat,&lat_dim_id);
  error(rc);
  rc=nc_def_dim(cdf->ncid,netcdf_config->lon.dim,array->nlon,&lon_dim_id);
  error(rc);
  if(source!=NULL)
  {
    rc=nc_put_att_text(cdf->ncid,NC_GLOBAL,"source",strlen(source),source);
    error(rc);
  }
  time(&t);
  if(history!=NULL)
  {
    s=getsprintf("%s\n%s: %s",history,strdate(&t),cmdline);
  }
  else
  {
    s=getsprintf("%s: %s",strdate(&t),cmdline);
  }
  check(s);
  rc=nc_put_att_text(cdf->ncid,NC_GLOBAL,"history",strlen(s),s);
  free(s);
  for(i=0;i<n_global;i++)
  {
    rc=nc_put_att_text(cdf->ncid,NC_GLOBAL,global_attrs[i].name,strlen(global_attrs[i].value),global_attrs[i].value);
    error(rc);
  }
  rc=nc_def_var(cdf->ncid,netcdf_config->lat.name,NC_DOUBLE,1,&lat_dim_id,&lat_var_id);
  error(rc);
  dimids[0]=lat_dim_id;
  dimids[1]=bnds_dim_id;
  rc=nc_def_var(cdf->ncid,netcdf_config->lat_bnds.name,NC_DOUBLE,2,dimids,&lat_bnds_var_id);
  error(rc);
  rc=nc_def_var(cdf->ncid,netcdf_config->lon.name,NC_DOUBLE,1,&lon_dim_id,&lon_var_id);
  error(rc);
  dimids[0]=lon_dim_id;
  dimids[1]=bnds_dim_id;
  rc=nc_def_var(cdf->ncid,netcdf_config->lon_bnds.name,NC_DOUBLE,2,dimids,&lon_bnds_var_id);
  error(rc);
  if(!notime)
  {
    switch(header.nstep)
    {
      case 1:
        if(with_days)
        {
          s=getsprintf("days since %d-1-1 0:0:0",baseyear);
        }
        else
        {
          if(absyear)
            s=strdup(netcdf_config->years_name);
          else
          {
            s=getsprintf("years since %d-1-1 0:0:0",baseyear);
          }
        }
        break;
      case NMONTH:
        s=getsprintf("%s since %d-1-1 0:0:0",(with_days) ? "days" : "months",baseyear);
        break;
      case NDAYYEAR:
        s=getsprintf("days since %d-1-1 0:0:0",baseyear);
        break;
      default:
        fprintf(stderr,"Invalid time step %d in '%s'.\n",header.nstep,filename);
        free(year);
        free(time_bnds);
        free(lon);
        free(lat);
        free(lon_bnds);
        free(lat_bnds);
        nc_close(cdf->ncid);
        free(cdf);
        return NULL;
    } /* of switch(header.step) */
    check(s);
    rc=nc_put_att_text(cdf->ncid,time_var_id,"units",strlen(s),s);
    free(s);
    error(rc);
    put_att_text(cdf->ncid,time_var_id,"calendar",netcdf_config->calendar);
    put_att_text(cdf->ncid, time_var_id,"standard_name",netcdf_config->time.standard_name);
    put_att_text(cdf->ncid, time_var_id,"long_name",netcdf_config->time.long_name);
    put_att_text(cdf->ncid, time_var_id,"comment",netcdf_config->time.comment);
    put_att_text(cdf->ncid, time_var_id,"bounds",netcdf_config->time_bnds.name);
    put_att_text(cdf->ncid, time_bnds_var_id,"long_name",netcdf_config->time_bnds.long_name);
    put_att_text(cdf->ncid, time_bnds_var_id,"comment",netcdf_config->time_bnds.comment);
    put_att_text(cdf->ncid, time_var_id,"axis","T");
  }
  put_att_text(cdf->ncid,lon_var_id,"units",netcdf_config->lon.unit);
  put_att_text(cdf->ncid, lon_var_id,"standard_name",netcdf_config->lon.standard_name);
  put_att_text(cdf->ncid, lon_bnds_var_id,"standard_name",netcdf_config->lon_bnds.standard_name);
  put_att_text(cdf->ncid, lon_var_id,"long_name",netcdf_config->lon.long_name);
  put_att_text(cdf->ncid, lon_var_id,"comment",netcdf_config->lon.comment);
  put_att_text(cdf->ncid, lon_bnds_var_id,"long_name",netcdf_config->lon_bnds.long_name);
  put_att_text(cdf->ncid, lon_bnds_var_id,"comment",netcdf_config->lon_bnds.comment);
  put_att_text(cdf->ncid,lon_bnds_var_id,"units", netcdf_config->lon_bnds.unit);
  put_att_text(cdf->ncid, lon_var_id,"bounds",netcdf_config->lon_bnds.name);
  put_att_text(cdf->ncid, lon_var_id,"axis","X");
  put_att_text(cdf->ncid,lat_var_id,"units",netcdf_config->lat.unit);
  put_att_text(cdf->ncid, lat_var_id,"long_name", netcdf_config->lat.long_name);
  put_att_text(cdf->ncid, lat_var_id,"comment", netcdf_config->lat.comment);
  put_att_text(cdf->ncid, lat_bnds_var_id,"long_name",netcdf_config->lat_bnds.long_name);
  put_att_text(cdf->ncid, lat_bnds_var_id,"comment",netcdf_config->lat_bnds.comment);
  put_att_text(cdf->ncid,lat_bnds_var_id,"units",netcdf_config->lat_bnds.unit);
  put_att_text(cdf->ncid, lat_var_id,"standard_name",netcdf_config->lat.standard_name);
  put_att_text(cdf->ncid, lat_bnds_var_id,"standard_name",netcdf_config->lat_bnds.standard_name);
  put_att_text(cdf->ncid, lat_var_id,"bounds",netcdf_config->lat_bnds.name);
  put_att_text(cdf->ncid, lat_var_id,"axis","Y");
  if(map!=NULL)
  {
    if(ispft)
    {
      rc=nc_def_dim(cdf->ncid,(map->isfloat) ? netcdf_config->depth.dim : netcdf_config->pft.dim,header.nbands,&pft_dim_id);
      error(rc);
    }
    if(getmapsize(map)==header.nbands)
      dim2[0]=pft_dim_id;
    else
    {
      rc=nc_def_dim(cdf->ncid,map_name,getmapsize(map),&map_dim_id);
      error(rc);
      dim2[0]=map_dim_id;
    }
    if(map->isfloat)
    {
      rc=nc_def_var(cdf->ncid,netcdf_config->depth.name,NC_DOUBLE,1,dim2,&varid);
      error(rc);
      put_att_text(cdf->ncid,varid,"units",netcdf_config->depth.unit);
      put_att_text(cdf->ncid,varid,"standard_name",netcdf_config->depth.standard_name);
      put_att_text(cdf->ncid,varid,"long_name",netcdf_config->depth.long_name);
      rc=nc_put_att_text(cdf->ncid,varid,"bounds",
                         strlen(netcdf_config->depth_bnds.name),
                         netcdf_config->depth_bnds.name);
      error(rc);
      rc=nc_put_att_text(cdf->ncid,varid,"positive",strlen("down"),"down");
      error(rc);
      rc=nc_put_att_text(cdf->ncid,varid,"axis",strlen("Z"),"Z");
      error(rc);
      dimids[0]=dim2[0];
      dimids[1]=bnds_dim_id;
      rc=nc_def_var(cdf->ncid,netcdf_config->depth_bnds.name,NC_DOUBLE,2,dimids,&bnds_var_id);
      error(rc);
      put_att_text(cdf->ncid,bnds_var_id,"units",netcdf_config->depth_bnds.unit);
      put_att_text(cdf->ncid,bnds_var_id,"standard_name",netcdf_config->depth_bnds.standard_name);
      put_att_text(cdf->ncid,bnds_var_id,"long_name",netcdf_config->depth_bnds.long_name);
      put_att_text(cdf->ncid,bnds_var_id,"comment",netcdf_config->depth_bnds.comment);
    }
    else
    {
      if(isnetcdf4)
        rc=nc_def_var(cdf->ncid,getmapsize(map)==header.nbands ? netcdf_config->pft_name.name : MAP_NAME,NC_STRING,1,&pft_dim_id,&varid);
      else
      {
        len=0;
        for(i=0;i<getmapsize(map);i++)
          if(getmapitem(map,i)==NULL)
            len=max(len,strlen(NULL_NAME));
          else
            len=max(len,strlen(getmapitem(map,i)));
        rc=nc_def_dim(cdf->ncid,netcdf_config->pft_name.dim,len+1,&len_dim_id);
        error(rc);
        dim2[1]=len_dim_id;
        rc=nc_def_var(cdf->ncid,getmapsize(map)==header.nbands ? netcdf_config->pft_name.name : MAP_NAME,NC_CHAR,2,dim2,&varid);
      }
      error(rc);
      if(getmapsize(map)==header.nbands)
      {
        put_att_text(cdf->ncid,varid,"long_name",netcdf_config->pft_name.long_name);
        rc=nc_def_var(cdf->ncid,netcdf_config->pft.name,NC_INT,1,&pft_dim_id,&pft_var_id);
        error(rc);
        put_att_text(cdf->ncid,pft_var_id,"long_name",netcdf_config->pft.long_name);
        put_att_text(cdf->ncid,pft_var_id,"comment",netcdf_config->pft.comment);
      }

    }
  }
  else if(ispft)
  {
    rc=nc_def_dim(cdf->ncid,netcdf_config->pft.dim,header.nbands,&pft_dim_id);
    error(rc);
  }
  if(!notime)
  {
    dim[0]=time_dim_id;
    chunk[0]=1;
    start=1;
  }
  else
    start=0;
  if(ispft)
  {
    dim[start]=pft_dim_id;
    dim[start+1]=lat_dim_id;
    dim[start+2]=lon_dim_id;
    chunk[start]=1;
    chunk[start+1]=array->nlat;
    chunk[start+2]=array->nlon;
  }
  else
  {
    dim[start]=lat_dim_id;
    dim[start+1]=lon_dim_id;
    chunk[start]=array->nlat;
    chunk[start+1]=array->nlon;
  }
  switch(type)
  {
    case LPJ_FLOAT:
      rc=nc_def_var(cdf->ncid,name,NC_FLOAT,(ispft) ? 3+start : 2+start,dim,&cdf->varid);
      break;
    case LPJ_SHORT:
      rc=nc_def_var(cdf->ncid,name,NC_SHORT,(ispft) ? 3+start : 2+start,dim,&cdf->varid);
      break;
    default:
      fprintf(stderr,"Invalid datatype %d.\n",(int)type);
      free(year);
      free(time_bnds);
      free(lon);
      free(lat);
      free(lon_bnds);
      free(lat_bnds);
      nc_close(cdf->ncid);
      free(cdf);
      return NULL;
  }
  error(rc);
  if(isnetcdf4)
  {
    rc=nc_def_var_chunking(cdf->ncid, cdf->varid, NC_CHUNKED,chunk);
    error(rc);
    if(compress)
    {
      rc=nc_def_var_deflate(cdf->ncid, cdf->varid, 0, 1,compress);
      error(rc);
    }
  }
  if(units!=NULL && strlen(units))
  {
    rc=nc_put_att_text(cdf->ncid, cdf->varid,"units",strlen(units),units);
    error(rc);
  }
  if(standard_name==NULL)
    rc=nc_put_att_text(cdf->ncid, cdf->varid,"standard_name",strlen(name),name);
  else
    rc=nc_put_att_text(cdf->ncid, cdf->varid,"standard_name",strlen(standard_name),standard_name);
  error(rc);
  if(long_name!=NULL)
  {
    rc=nc_put_att_text(cdf->ncid, cdf->varid,"long_name",strlen(long_name),long_name);
    error(rc);
  }
  switch(type)
  {
    case LPJ_FLOAT:
      nc_put_att_float(cdf->ncid, cdf->varid,"missing_value",NC_FLOAT,1,&netcdf_config->missing_value.f);
      rc=nc_put_att_float(cdf->ncid, cdf->varid,"_FillValue",NC_FLOAT,1,&netcdf_config->missing_value.f);
      break;
    case LPJ_SHORT:
      nc_put_att_short(cdf->ncid, cdf->varid,"missing_value",NC_SHORT,1,&netcdf_config->missing_value.s);
      rc=nc_put_att_short(cdf->ncid, cdf->varid,"_FillValue",NC_SHORT,1,&netcdf_config->missing_value.s);
      break;
    default:
      break;
  }
  error(rc);
  rc=nc_enddef(cdf->ncid);
  error(rc);
  if(!notime)
  {
    rc=nc_put_var_double(cdf->ncid,time_var_id,year);
    error(rc);
    rc=nc_put_var_double(cdf->ncid,time_bnds_var_id,time_bnds);
    error(rc);
  }
  rc=nc_put_var_double(cdf->ncid,lat_var_id,lat);
  error(rc);
  rc=nc_put_var_double(cdf->ncid,lat_bnds_var_id,lat_bnds);
  error(rc);
  rc=nc_put_var_double(cdf->ncid,lon_var_id,lon);
  error(rc);
  rc=nc_put_var_double(cdf->ncid,lon_bnds_var_id,lon_bnds);
  error(rc);
  if(map!=NULL)
  {
    if(map->isfloat)
    {
      layer=newvec(double,getmapsize(map));
      checkptr(layer);
      midlayer=newvec(double,getmapsize(map));
      checkptr(midlayer);
      bnds=newvec(double,2*getmapsize(map));
      checkptr(bnds);
      for(i=0;i<getmapsize(map);i++)
        layer[i]=*((double *)getmapitem(map,i))*netcdf_config->depth.scale;
      bnds[0]=0;
      bnds[1]=layer[0];
      midlayer[0]=0.5*layer[0];
      for(i=1;i<getmapsize(map);i++)
      {
        bnds[2*i]=layer[i-1];
        bnds[2*i+1]=layer[i];
        midlayer[i]=0.5*(layer[i-1]+layer[i]);
      }
      free(layer);
      rc=nc_put_var_double(cdf->ncid,varid,midlayer);
      free(midlayer);
      error(rc);
      rc=nc_put_var_double(cdf->ncid,bnds_var_id,bnds);
      free(bnds);
      error(rc);
    }
    else
    {
      if(getmapsize(map)==header.nbands)
      {
        pft=newvec(int,header.nbands);
        check(pft);
        for(i=0;i<header.nbands;i++)
          pft[i]=i+1;
        rc=nc_put_var_int(cdf->ncid,pft_var_id,pft);
        error(rc);
        free(pft);
      }
      count[0]=1;
      offset[1]=0;
      for(i=0;i<getmapsize(map);i++)
      {
        offset[0]=i;
        if(getmapitem(map,i)==NULL)
        {
          if(isnetcdf4)
          {
            ptr=NULL_NAME;
            rc=nc_put_vara_string(cdf->ncid,varid,offset,count,&ptr);
          }
          else
          {
            count[1]=strlen(NULL_NAME)+1;
            rc=nc_put_vara_text(cdf->ncid,varid,offset,count,NULL_NAME);
          }
        }
        else
        {
          if(isnetcdf4)
          {
            ptr=getmapitem(map,i);
            rc=nc_put_vara_string(cdf->ncid,varid,offset,count,&ptr);
          }
          else
          {
            count[1]=strlen(getmapitem(map,i))+1;
            rc=nc_put_vara_text(cdf->ncid,varid,offset,count,getmapitem(map,i));
          }
        }
        error(rc);
      }
    }
  }
  free(lat);
  free(lat_bnds);
  free(lon_bnds);
  free(lon);
  free(year);
  free(time_bnds);
  return cdf;
} /* of 'create_cdf' */

static Bool write_float_cdf(const Cdf *cdf,const float vec[],int year,
                            int size,Bool ispft,int nband,float miss)
{
  int i,rc,start;
  size_t offsets[4],counts[4];
  float *grid;
  grid=newvec(float,cdf->index->nlon*cdf->index->nlat);
  if(grid==NULL)
  {
    printallocerr("grid");
    return TRUE;
  }
  for(i=0;i<cdf->index->nlon*cdf->index->nlat;i++)
    grid[i]=miss;
  for(i=0;i<size;i++)
    grid[cdf->index->index[i]]=vec[i];
  if(year==NO_TIME)
    start=0;
  else
  {
    offsets[0]=year;
    counts[0]=1;
    start=1;
  }
  if(ispft)
  {
    counts[start]=1;
    counts[start+1]=cdf->index->nlat;
    counts[start+2]=cdf->index->nlon;
    offsets[start]=nband;
    offsets[start+1]=offsets[start+2]=0;
  }
  else
  {
    counts[start]=cdf->index->nlat;
    counts[start+1]=cdf->index->nlon;
    offsets[start]=offsets[start+1]=0;
  }
  rc=nc_put_vara_float(cdf->ncid,cdf->varid,offsets,counts,grid);
  free(grid);
  if(rc!=NC_NOERR)
  {
    fprintf(stderr,"ERROR431: Cannot write output data: %s.\n",
            nc_strerror(rc));
    return TRUE;
  }
  return FALSE;
} /* of 'write_float_cdf' */

static Bool write_short_cdf(const Cdf *cdf,const short vec[],int year,
                            int size,Bool ispft,int nband,short miss)
{
  int i,rc,start;
  size_t offsets[4],counts[4];
  short *grid;
  grid=newvec(short,cdf->index->nlon*cdf->index->nlat);
  if(grid==NULL)
  {
    printallocerr("grid");
    return TRUE;
  }
  for(i=0;i<cdf->index->nlon*cdf->index->nlat;i++)
    grid[i]=miss;
  for(i=0;i<size;i++)
    grid[cdf->index->index[i]]=vec[i];
  if(year==NO_TIME)
    start=0;
  else
  {
    offsets[0]=year;
    counts[0]=1;
    start=1;
  }
  if(ispft)
  {
    counts[start]=1;
    counts[start+1]=cdf->index->nlat;
    counts[start+2]=cdf->index->nlon;
    offsets[start]=nband;
    offsets[start+1]=offsets[start+2]=0;
  }
  else
  {
    counts[start]=cdf->index->nlat;
    counts[start+1]=cdf->index->nlon;
    offsets[start]=offsets[start+1]=0;
  }
  rc=nc_put_vara_short(cdf->ncid,cdf->varid,offsets,counts,grid);
  free(grid);
  if(rc!=NC_NOERR)
  {
    fprintf(stderr,"ERROR431: Cannot write output data: %s.\n",
            nc_strerror(rc));
    return TRUE;
  }
  return FALSE;
} /* of 'write_short_cdf' */


static void close_cdf(Cdf *cdf)
{
  freecoordarray(cdf->index);
  nc_close(cdf->ncid);
  free(cdf);
} /* of 'close_cdf' */

#endif

int main(int argc,char **argv)
{
#ifdef USE_NETCDF
  FILE *file,*gridfile;
  Intcoord intcoord;
  Coord_array *index;
  Coord *grid,res;
  Cdf *cdf;
  Header header;
  Metadata metadata;
  float *data=NULL;
  short *data_short=NULL;
  const char *progname;
  int i,j,k,ngrid,iarg,compress,version,n_global,baseyear,cell;
  Bool swap,ispft,isshort,isglobal,isclm,ismeta,isbaseyear,revlat,withdays,absyear,isnetcdf4,notime;
  Type gridtype;
  float cellsize,fcoord[2];
  double dcoord[2];
  char *units,*long_name,*endptr,*cmdline,*pos,*outname,*missing_value,*nounit=NULL;
  Filename coord_filename;
  float cellsize_lon,cellsize_lat,scalar;
  Netcdf_config netcdf_config;
  Coordfile coordfile;
  Attr *global_attrs=NULL;
  size_t offset;
  char *filename;
  Filename grid_name;
  char *variable,*grid_filename=NULL,*config_filename=NULL;
  grid_name.fmt=RAW;
  grid_name.name=NULL;
  units=long_name=NULL;
  compress=0;
  swap=isglobal=absyear=isnetcdf4=FALSE;
  res.lon=res.lat=header.cellsize_lon=header.cellsize_lat=0.5;
  header.firstyear=1901;
  header.nbands=1;
  header.nstep=1;
  header.timestep=1;
  header.scalar=1;
  header.datatype=LPJ_FLOAT;
  ispft=FALSE;
  isshort=FALSE;
  gridtype=LPJ_SHORT;
  isclm=FALSE;
  ismeta=FALSE;
  isbaseyear=FALSE;
  revlat=FALSE;
  withdays=FALSE;
  isnetcdf4=FALSE;
  scalar=0;
  n_global=0;
  missing_value=NULL;
  notime=FALSE;
  progname=strippath(argv[0]);
  initsetting_netcdf(&netcdf_config);
  initmetadata(&metadata,BAND_NAMES);
  for(iarg=1;iarg<argc;iarg++)
    if(argv[iarg][0]=='-')
    {
      if(!strcmp(argv[iarg],"-h") || !strcmp(argv[iarg],"--help"))
      {
        printf("   bin2cdf (" __DATE__ ") Help\n"
               "   ==========================\n\n"
               "Convert binary output into NetCDF files for LPJmL version %s\n",getversion());
        printf(USAGE
               "\nArguments:\n"
               "-h,--help        print this help text\n"
               "-v,--version     print LPJmL version\n"
               "-clm             file is in CLM format, default is raw\n"
               "-floatgrid       set data type of grid file to float, default is short\n"
               "-doublegrid      set data type of grid file to double, default is short\n"
               "-revlat          reverse order of latitudes in NetCDF file\n"
               "-days            use days as units for time axis in output\n"
               "-absyear         absolute year instead of relative to base year\n"
               "-netcdf4         file written is in NetCDF4 format\n"
               "-cellsize s      set cell size, default is %g\n"
               "-compress l      set compression level for NetCDF4 files\n"
               "-attr name=value set global attribute name to value in NetCDF file\n"
               "-descr d         set long name in NetCDF file\n"
               "-units u         set units in NetCDF file\n"
               "-nounit u        set unit to u if unit is empty string\n"
               "-missing_value v set missing value to v\n"
               "-global          use global grid for NetCDF file\n"
               "-swap            change byte order in binary file\n"
               "-short           data type of NetCDF data is short, default is float\n"
               "-nbands n        number of bands, default is 1\n"
               "-nstep n         number of steps per year, default is 1\n"
               "-timestep t      number of years between time steps, default is 1\n"
               "-ispft           output is PFT-specific\n"
               "-firstyear f     first year, default is %d\n"
               "-baseyear y      base year of annual time axis, default is firstyear\n"
               "-scale s         scale output with factor s, default is 1\n"
               "-notime          omit time axis\n"
               "-metafile        set the input format to JSON metafile instead of raw\n"
               "-map name        name of map in JSON metafile, default is \"%s\"\n"
               "-config file     read NetCDF setting from JSON file\n"
               "varname          variable name in NetCDF file\n"
               "gridfile         filename of grid data file\n"
               "binfile          filename of binary data file\n"
               "netcdffile       filename of NetCDF file created\n\n"
               "(C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file\n",
               progname,header.cellsize_lon,header.firstyear,metadata.map_name);
        return EXIT_SUCCESS;
      }
      else if(!strcmp(argv[iarg],"-v") || !strcmp(argv[iarg],"--version"))
      {
        puts(getversion());
        return EXIT_SUCCESS;
      }
      else if(!strcmp(argv[iarg],"-units"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-units'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        units=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-nounit"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-nounit'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        nounit=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-floatgrid"))
        gridtype=LPJ_FLOAT;
      else if(!strcmp(argv[iarg],"-doublegrid"))
        gridtype=LPJ_DOUBLE;
      else if(!strcmp(argv[iarg],"-ispft"))
        ispft=TRUE;
      else if(!strcmp(argv[iarg],"-notime"))
        notime=TRUE;
      else if(!strcmp(argv[iarg],"-clm"))
        isclm=TRUE;
      else if(!strcmp(argv[iarg],"-metafile"))
        ismeta=TRUE;
      else if(!strcmp(argv[iarg],"-short"))
      {
        header.datatype=LPJ_SHORT;
        isshort=TRUE;
      }
      else if(!strcmp(argv[iarg],"-global"))
        isglobal=TRUE;
      else if(!strcmp(argv[iarg],"-swap"))
        swap=TRUE;
      else if(!strcmp(argv[iarg],"-revlat"))
        revlat=TRUE;
      else if(!strcmp(argv[iarg],"-days"))
        withdays=TRUE;
      else if(!strcmp(argv[iarg],"-absyear"))
        absyear=TRUE;
      else if(!strcmp(argv[iarg],"-netcdf4"))
        isnetcdf4=TRUE;
      else if(!strcmp(argv[iarg],"-descr"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-descr'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        long_name=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-missing_value"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-missing_value'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        missing_value=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-attr"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,
                  "Error: Argument missing for '-attr' option.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        pos=strchr(argv[++iarg],'=');
        if(pos==NULL)
        {
          fprintf(stderr,
                  "Error: Missing '=' for '-attr' option.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        *pos='\0';
        global_attrs=realloc(global_attrs,(n_global+1)*sizeof(Attr));
        check(global_attrs);
        global_attrs[n_global].name=strdup(argv[iarg]);
        check(global_attrs[n_global].name);
        global_attrs[n_global].value=strdup(pos+1);
        check(global_attrs[n_global].value);
        n_global++;
      }
      else if(!strcmp(argv[iarg],"-map"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-map'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        metadata.map_name=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-config"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-config'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        config_filename=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-nbands"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-nbands'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        header.nbands=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-nbands'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(header.nbands<=0)
        {
          fputs("Error: Number of bands must be greater than zero.\n",stderr);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-scale"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-scale'.\n"
                  USAGE,argv[0]);
          return EXIT_FAILURE;
        }
        scalar=strtod(argv[++iarg],&endptr);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-scale'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(scalar==0)
        {
          fputs("Error: Scaling factor must not be zero.\n",stderr);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-nstep"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-nstep'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        header.nstep=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-nstep'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(header.nstep!=1 && header.nstep!=NMONTH && header.nstep!=NDAYYEAR)
        {
          fprintf(stderr,"Error: Number of steps=%d must be 1, 12, or 365.\n",header.nstep);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-timestep"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-timestep'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        header.timestep=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-timestep'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(header.timestep<1)
        {
          fprintf(stderr,"Error: Number of time steps=%d must >0.\n",header.timestep);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-firstyear"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-firstyear'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        header.firstyear=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-firstyear'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-baseyear"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-baseyear'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        baseyear=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-baseyear'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        isbaseyear=TRUE;
      }
      else if(!strcmp(argv[iarg],"-cellsize"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-cellsize'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        cellsize=(float)strtod(argv[++iarg],&endptr);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-cellsize'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(cellsize<=0)
        {
          fprintf(stderr,"Cell size=%g must be greater than zero.\n",cellsize);
          return EXIT_FAILURE;
        }
        res.lon=res.lat=header.cellsize_lon=header.cellsize_lat=cellsize;
      }
      else if(!strcmp(argv[iarg],"-compress"))
      {
        if(iarg==argc-1)
        {
          fprintf(stderr,"Error: Missing argument after option '-compress'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        compress=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Error: Invalid number '%s' for option '-compress'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(compress<0 || compress>9)
        {
          fprintf(stderr,"Error: Invalid compression value %d, must be in [0,9].\n",
                  compress);
          return EXIT_FAILURE;
        }
      }
      else
      {
        fprintf(stderr,"Error: Invalid option '%s'.\n"
                  ERR_USAGE,argv[iarg],progname,progname);
        return EXIT_FAILURE;
      }
    }
    else
      break;
  if(ismeta && argc==iarg+2)
  {
    filename=argv[iarg];
    outname=argv[iarg+1];
  }
  else if(argc<iarg+4)
  {
    fprintf(stderr,"Error: Missing argument(s).\n"
            ERR_USAGE,progname,progname);
    freeattrs(global_attrs,n_global);
    return EXIT_FAILURE;
  }
  else
  {
    filename=argv[iarg+2];
    outname=argv[iarg+3];
  }
  if(config_filename!=NULL)
  {
    if(parse_config_netcdf(&netcdf_config,config_filename))
    {
      fprintf(stderr,"Error reading NetCDF configuration file `%s`.\n",config_filename);
      freeattrs(global_attrs,n_global);
      return EXIT_FAILURE;
    }
  }
  if(ismeta)
  {
    file=openmetafile(&header,&metadata,&grid_name,&gridtype,NULL,&swap,&offset,filename,TRUE);
    if(file==NULL)
    {
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      return EXIT_FAILURE;
    }
    if(header.datatype!=LPJ_SHORT && header.datatype!=LPJ_FLOAT)
    {
      fprintf(stderr,"Error: Datatype %s in '%s' must be float or short.\n",
              typenames[header.datatype],argv[iarg+2]);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      free(grid_name.name);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    isshort=header.datatype==LPJ_SHORT;
    if(units==NULL && metadata.unit!=NULL)
      units=metadata.unit;
    if(long_name==NULL && metadata.long_name!=NULL)
      long_name=metadata.long_name;
    if(metadata.attrs!=NULL)
    {
      mergeattrs(&global_attrs,&n_global,metadata.attrs,metadata.n_attr,FALSE);
    }
  }
  else
  {
    file=fopen(argv[iarg+2],"rb");
    if(file==NULL)
    {
      fprintf(stderr,"Error opening '%s': %s.\n",argv[iarg+2],strerror(errno));
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      return EXIT_FAILURE;
    }
  }
  if(header.timestep>1 && header.nstep>1)
  {
    fprintf(stderr,"Error: Number of time steps=%d within a year must be 1 if years between time steps=%d is greater than 1.\n",
            header.nstep,header.timestep);
    freemetadata(&metadata);
    freeattrs(global_attrs,n_global);
    free(grid_name.name);
    if(config_filename!=NULL)
      freeconfig_netcdf(&netcdf_config);
    fclose(file);
    return EXIT_FAILURE;
  }
  if(argc!=iarg+2)
  {
    variable=argv[iarg];
    free(grid_name.name);
    grid_filename=strdup(argv[iarg+1]);
    if(grid_filename==NULL)
    {
      printallocerr("name");
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
  }
  else
  {
    if(metadata.variable==NULL)
    {
      fprintf(stderr,"Error: variable name must be specified in '%s' metafile.\n",filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      free(grid_name.name);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    if(grid_name.name==NULL)
    {
      fprintf(stderr,"Error: grid filename must be specified in '%s' metafile.\n",filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      fclose(file);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      return EXIT_FAILURE;
    }
    variable=metadata.variable;
    grid_filename=grid_name.name;
  }
  if(isclm || grid_name.fmt==CLM || grid_name.fmt==META)
  {
    coord_filename.name=grid_filename;
    coord_filename.fmt=(isclm) ? CLM : grid_name.fmt;
    coordfile=opencoord(&coord_filename,TRUE);
    if(coordfile==NULL)
    {
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      fclose(file);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      return EXIT_FAILURE;
    }
    grid=newvec(Coord,numcoord(coordfile));
    if(grid==NULL)
    {
      printallocerr("grid");
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      closecoord(coordfile);
      fclose(file);
      return EXIT_FAILURE;
    }
    ngrid=numcoord(coordfile);
    if(ngrid==0)
    {
      fprintf(stderr,"Number of cells is zero in '%s'.\n",grid_filename);
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      closecoord(coordfile);
      fclose(file);
      return EXIT_FAILURE;
    }
    getcellsizecoord(&cellsize_lon,&cellsize_lat,coordfile);
    res.lat=cellsize_lat;
    res.lon=cellsize_lon;
    for(j=0;j<numcoord(coordfile);j++)
      readcoord(coordfile,grid+j,&res);
    closecoord(coordfile);
  }
  else
  {
    gridfile=fopen(grid_filename,"rb");
    if(gridfile==NULL)
    {
      fprintf(stderr,"Error opening grid file '%s': %s.\n",grid_filename,
              strerror(errno));
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    switch(gridtype)
    {
      case LPJ_SHORT:
        ngrid=getfilesizep(gridfile)/sizeof(short)/2;
        if(getfilesizep(gridfile) % (sizeof(short)/2))
          fprintf(stderr,"Size of grid file '%s' is non multiple of coord size.\n",grid_filename);
        break;
      case LPJ_FLOAT:
        ngrid=getfilesizep(gridfile)/sizeof(float)/2;
        if(getfilesizep(gridfile) % (sizeof(float)/2))
          fprintf(stderr,"Size of grid file '%s' is non multiple of coord size.\n",grid_filename);
        break;
      case LPJ_DOUBLE:
        ngrid=getfilesizep(gridfile)/sizeof(double)/2;
        if(getfilesizep(gridfile) % (sizeof(double)/2))
          fprintf(stderr,"Size of grid file '%s' is non multiple of coord size.\n",grid_filename);
        break;
      default:
        fprintf(stderr,"Invalid datatype %d in '%s'.\n",gridtype,grid_filename);
        free(grid_filename);
        freemetadata(&metadata);
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
    }
    if(ngrid==0)
    {
      fprintf(stderr,"Error: Number of grid cells in '%s' is zero.\n",grid_filename);
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    grid=newvec(Coord,ngrid);
    if(grid==NULL)
    {
      printallocerr("grid");
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    switch(gridtype)
    {
      case LPJ_FLOAT:
        for(i=0;i<ngrid;i++)
        {
          freadfloat(fcoord,2,swap,gridfile);
          grid[i].lon=fcoord[0];
          grid[i].lat=fcoord[1];
        }
        break;
      case LPJ_DOUBLE:
        for(i=0;i<ngrid;i++)
        {
          freaddouble(dcoord,2,swap,gridfile);
          grid[i].lon=dcoord[0];
          grid[i].lat=dcoord[1];
        }
        break;
      case LPJ_SHORT:
        for(i=0;i<ngrid;i++)
        {
          readintcoord(gridfile,&intcoord,swap);
          grid[i].lat=intcoord.lat*0.01;
          grid[i].lon=intcoord.lon*0.01;
        }
        break;
      default:
        break;
    }
    fclose(gridfile);
  }
  if(ismeta)
  {
    if(fseek(file,offset,SEEK_CUR))
    {
      fprintf(stderr,"Error seeking in '%s' to offset %lu.\n",filename,offset);
      free(grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    if(header.ncell!=ngrid)
    {
      fprintf(stderr,"Number of cells=%d in '%s' does not match %d in grid file '%s'.\n",header.ncell,filename,ngrid,grid_filename);
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
    if(header.nbands>1)
      ispft=TRUE;
    if(header.order!=CELLSEQ)
    {
      fprintf(stderr,"Error: Order in '%s' must be cellseq, order ",filename);
      if(header.order>0 || header.order<=CELLSEQ)
        fprintf(stderr,"%s",ordernames[header.order-1]);
      else
        fprintf(stderr,"%d",header.order);
      fprintf(stderr," is not supported.\n.");
      freemetadata(&metadata);
      freeattrs(global_attrs,n_global);
      if(config_filename!=NULL)
        freeconfig_netcdf(&netcdf_config);
      fclose(file);
      return EXIT_FAILURE;
    }
  }
  else
  {
    if(isclm)
    {
      version=READ_VERSION;
      if(freadheader(file,&header,&swap,LPJOUTPUT_HEADER,&version,TRUE))
      {
        fprintf(stderr,"Error opening '%s': %s.\n",argv[iarg+2],strerror(errno));
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
      if(header.ncell!=ngrid)
      {
        fprintf(stderr,"Number of cells=%d in '%s' does not match %d in grid file.\n",header.ncell,argv[iarg+2],ngrid);
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
      if(version<4)
      {
        if(!ispft)
        {
          header.nstep=header.nbands;
          header.nbands=1;
        }
      }
      if(version>=3)
      {
        if(header.datatype!=LPJ_SHORT && header.datatype!=LPJ_FLOAT)
        {
          fprintf(stderr,"Error: Datatype %s in '%s' must be float or short.\n",
                  typenames[header.datatype],argv[iarg+2]);
          freeattrs(global_attrs,n_global);
          if(config_filename!=NULL)
            freeconfig_netcdf(&netcdf_config);
          fclose(file);
          return EXIT_FAILURE;
        }
        isshort=header.datatype==LPJ_SHORT;
      }
      if(header.nbands>1)
        ispft=TRUE;
      if(version>CLM_MAX_VERSION)
      {
        fprintf(stderr,"Error: Unsupported version %d in '%s', must be less than %d.\n",
                version,argv[iarg+2],CLM_MAX_VERSION+1);
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
      if(header.cellsize_lat!=res.lat || header.cellsize_lon!=res.lon)
      {
        fprintf(stderr,"Resolution (%g,%g) in '%s' does not match (%g,%g) in grid file.\n",
                header.cellsize_lon,header.cellsize_lat,argv[iarg+2],res.lon,res.lat);
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
      if(header.order!=CELLSEQ)
      {
        fprintf(stderr,"Error: Order in '%s' must be cellseq, order ",argv[iarg+2]);
        if(header.order>0 || header.order<=CELLSEQ)
          fprintf(stderr,"%s",ordernames[header.order-1]);
        else
          fprintf(stderr,"%d",header.order);
        fprintf(stderr," is not supported.\n.");
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
    }
    else
    {
      if(header.nbands>1)
        ispft=TRUE;
      if(getfilesizep(file)==0)
      {
        fprintf(stderr,"Error: File '%s' is empty.\n",argv[iarg+2]);
        freeattrs(global_attrs,n_global);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
      if(isshort)
      {
        header.nyear=getfilesizep(file)/sizeof(short)/ngrid/header.nbands/header.nstep;
        if(getfilesizep(file) % (sizeof(short)*ngrid*header.nbands*header.nstep))
          fprintf(stderr,"Warning: file size of '%s' is not multiple of bands %d, steps %d and number of cells %d.\n",argv[iarg+2],header.nbands,header.nstep,ngrid);
      }
      else
      {
        header.nyear=getfilesizep(file)/sizeof(float)/ngrid/header.nbands/header.nstep;
        if(getfilesizep(file) % (sizeof(float)*ngrid*header.nbands*header.nstep))
          fprintf(stderr,"Warning: file size of '%s' is not multiple of bands %d, steps %d  and number of cells %d.\n",argv[iarg+2],header.nbands,header.nstep,ngrid);
      }
    }
  }
  if(scalar!=0)
    header.scalar=scalar;
  if(isshort && header.scalar!=1)
    fprintf(stderr,"Scaling factor %g not equal 1 set for short output datatype, set to 1.\n",header.scalar);
  if(notime && (header.nstep>1 || header.nyear>1))
  {
    fprintf(stderr,"Setting `-notime` axis option not allowed for more than one time step.\n");
    freemetadata(&metadata);
    freeattrs(global_attrs,n_global);
    if(config_filename!=NULL)
      freeconfig_netcdf(&netcdf_config);
    fclose(file);
    return EXIT_FAILURE;
  }
  if(!isbaseyear)
    baseyear=header.firstyear;
  index=createindex(grid,ngrid,res,isglobal,revlat);
  if(index==NULL)
  {
    freemetadata(&metadata);
    freeattrs(global_attrs,n_global);
    if(config_filename!=NULL)
      freeconfig_netcdf(&netcdf_config);
    fclose(file);
    return EXIT_FAILURE;
  }
  free(grid);
  cmdline=catstrvec(argv,argc);
  if(missing_value!=NULL)
  {
    if(isshort)
    {
      netcdf_config.missing_value.s=strtol(missing_value,&endptr,10);
      if(*endptr!='\0')
      {
        fprintf(stderr,"Invalid number '%s' for missing value.\n",missing_value);
        free(cmdline);
        freemetadata(&metadata);
        freeattrs(global_attrs,n_global);
        freecoordarray(index);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
    }
    else
    {
      netcdf_config.missing_value.f=(float)strtod(missing_value,&endptr);
      if(*endptr!='\0')
      {
        free(cmdline);
        freemetadata(&metadata);
        freeattrs(global_attrs,n_global);
        fprintf(stderr,"Invalid number '%s' for missing value.\n",missing_value);
        freecoordarray(index);
        if(config_filename!=NULL)
          freeconfig_netcdf(&netcdf_config);
        fclose(file);
        return EXIT_FAILURE;
      }
    }
  }
  if(units==NULL || strlen(units)==0)
    units=nounit;
  cdf=create_cdf(outname,metadata.map,metadata.map_name,cmdline,metadata.source,metadata.history,variable,units,metadata.standard_name,long_name,&netcdf_config,global_attrs,n_global,(isshort) ? LPJ_SHORT : LPJ_FLOAT,header,baseyear,ispft,compress,index,withdays,absyear,notime,isnetcdf4);
  free(cmdline);
  freemetadata(&metadata);
  freeattrs(global_attrs,n_global);
  if(config_filename!=NULL)
    freeconfig_netcdf(&netcdf_config);
  if(cdf==NULL)
  {
    free(grid_filename);
    freecoordarray(index);
    fclose(file);
    return EXIT_FAILURE;
  }
  if(isshort)
  {
    data_short=newvec(short,ngrid);
    if(data_short==NULL)
    {
      printallocerr("data");
      free(grid_filename);
      fclose(file);
      close_cdf(cdf);
      return EXIT_FAILURE;
    }
  }
  else
  {
    data=newvec(float,ngrid);
    if(data==NULL)
    {
      printallocerr("data");
      free(grid_filename);
      fclose(file);
      close_cdf(cdf);
      return EXIT_FAILURE;
    }
  }
  for(i=0;i<header.nyear;i++)
    for(j=0;j<header.nstep;j++)
      for(k=0;k<header.nbands;k++)
      {
        if(isshort)
        {
          if(freadshort(data_short,ngrid,swap,file)!=ngrid)
          {
            fprintf(stderr,"Error reading data in year %d.\n",i+header.firstyear);
            free(data_short);
            free(grid_filename);
            fclose(file);
            close_cdf(cdf);
            return EXIT_FAILURE;
          }
          if(write_short_cdf(cdf,data_short,(notime) ? NO_TIME : i*header.nstep+j,ngrid,ispft,k,netcdf_config.missing_value.s))
          {
            free(data_short);
            free(grid_filename);
            fclose(file);
            close_cdf(cdf);
            return EXIT_FAILURE;
          }
        }
        else
        {
          if(freadfloat(data,ngrid,swap,file)!=ngrid)
          {
            fprintf(stderr,"Error reading data in year %d.\n",i+header.firstyear);
            free(data);
            free(grid_filename);
            fclose(file);
            close_cdf(cdf);
            return EXIT_FAILURE;
          }
          for(cell=0;cell<ngrid;cell++)
            data[cell]*=header.scalar;
          if(write_float_cdf(cdf,data,(notime) ? NO_TIME : i*header.nstep+j,ngrid,ispft,k,netcdf_config.missing_value.f))
          {
            free(data);
            free(grid_filename);
            fclose(file);
            close_cdf(cdf);
            return EXIT_FAILURE;
          }
        }
      }
  close_cdf(cdf);
  fclose(file);
  if(isshort)
    free(data_short);
  else
    free(data);
  free(grid_filename);
  return EXIT_SUCCESS;
#else
  fprintf(stderr,"ERROR401: NetCDF is not supported in this version of %s.\n",strippath(argv[0]));
  return EXIT_FAILURE;
#endif
} /* of 'main' */
