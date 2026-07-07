/**************************************************************************************/
/**                                                                                \n**/
/**                     c  d  f  2  c  l  m  .  c                                  \n**/
/**                                                                                \n**/
/**     Program converts NetCDF input data into CLM format                         \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

#ifdef USE_UDUNITS
#define USAGE "Usage: %s [-h] [-v] [-units unit] [-var name] [-time name] [-map name]\n       [-o filename] [-scale factor] [-id s] [-version v] [-int] [-float] [-zero]\n       [-json] [-config file] gridfile netcdffile ...\n"
#else
#define USAGE "Usage: %s [-h] [-v] [-var name] [-time name] [-map name]\n       [-o filename] [-scale factor] [-id s] [-version v] [-int] [-float] [-zero] [-json] [-config file] gridfile netcdffile ...\n"
#endif
#define ERR_USAGE USAGE "\nTry \"%s --help\" for more information.\n"

#ifdef USE_NETCDF
#include <netcdf.h>

static void printindex(size_t i,Time time,size_t var_len)
{
  switch(time)
  {
    case DAY:
      fprintf(stderr,"at day %d",(int)(i/var_len)+1);
      if(var_len>1)
        fprintf(stderr," and item %d",(int)(i % var_len)+1);
      break;
    case MONTH:
      fprintf(stderr,"at month %d",(int)(i/var_len)+1);
      if(var_len>1)
        fprintf(stderr," and item %d",(int)(i % var_len)+1);
      break;
    case YEAR: case MISSING_TIME:
      if(var_len>1)
        fprintf(stderr,"at item %d",(int)(i % var_len)+1);
      break;
    default:
      break;
  }
} /* of 'printindex' */

static Bool readclimate2(Climatefile *file,    /* climate data file */
                         float data[],         /* pointer to data read in */
                         int year,             /* year */
                         const Coord coords[], /* coordinates */
                         Bool iszero,          /* set to zero if data is not found */
                         const Config *config  /* LPJ configuration */
                        )                      /* returns TRUE on error */
{
  int cell,rc;
  short *s=NULL;
  int *idata=NULL;
  float *f=NULL;
  double *d=NULL;
  int index,start;
  size_t i,size;
  size_t offsets[4];
  size_t counts[4];
  switch(file->time_step)
  {
    case DAY:
      size=NDAYYEAR;
      break;
    case MONTH:
      size=NMONTH;
      break;
    case YEAR: case MISSING_TIME:
      size=1;
      break;
    default:
      fprintf(stderr,"Time step of second not supported.\n");
      return TRUE;
  }
  if(file->time_step==MISSING_TIME)
    start=0;
  else
  {
    start=1;
    offsets[0]=year*size;
    if(isdaily(*file) && file->isleap)
      offsets[0]+=nleapyears(file->firstyear,year+file->firstyear);
    counts[0]=size;
  }
  if(file->var_len>1)
  {
    offsets[start]=0;
    counts[start]=file->var_len;
    index=start+1;
  }
  else
    index=start;
  offsets[index]=offsets[index+1]=0;
  counts[index]=file->nlat;
  counts[index+1]=file->nlon;
  switch(file->datatype)
  {
    case LPJ_FLOAT:
      f=newvec(float,size*file->var_len*file->nlon*file->nlat);
      if(f==NULL)
      {
        printallocerr("data");
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      if((rc=nc_get_vara_float(file->ncid,file->varid,offsets,counts,f)))
      {
        free(f);
        fprintf(stderr,"ERROR421: Cannot read float data: %s.\n",
               nc_strerror(rc));
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      break;
    case LPJ_DOUBLE:
      d=newvec(double,size*file->var_len*file->nlon*file->nlat);
      if(d==NULL)
      {
        printallocerr("data");
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      if((rc=nc_get_vara_double(file->ncid,file->varid,offsets,counts,d)))
      {
        free(d);
        fprintf(stderr,"ERROR421: Cannot read double data: %s.\n",
               nc_strerror(rc));
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      break;
    case LPJ_SHORT:
      s=newvec(short,size*file->var_len*file->nlon*file->nlat);
      if(s==NULL)
      {
        printallocerr("data");
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      if((rc=nc_get_vara_short(file->ncid,file->varid,offsets,counts,s)))
      {
        free(s);
        fprintf(stderr,"ERROR421: Cannot read short data: %s.\n",
               nc_strerror(rc));
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      break;
    case LPJ_INT:
      idata=newvec(int,size*file->var_len*file->nlon*file->nlat);
      if(idata==NULL)
      {
        printallocerr("data");
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      if((rc=nc_get_vara_int(file->ncid,file->varid,offsets,counts,idata)))
      {
        free(idata);
        fprintf(stderr,"ERROR421: Cannot read int data: %s.\n",
               nc_strerror(rc));
        closeclimate_netcdf(file,TRUE);
        return TRUE;
      }
      break;
    default:
      fprintf(stderr,"Datatype %s not supported.\n",typenames[file->datatype]);
      closeclimate_netcdf(file,TRUE);
      return TRUE;
  }
  for(cell=0;cell<config->ngridcell;cell++)
  {
    if(file->offset)
      offsets[index]=file->offset-(int)((coords[cell].lat-file->lat_min)/file->lat_res+0.5);
    else
      offsets[index]=(int)((coords[cell].lat-file->lat_min)/file->lat_res+0.5);
    if(file->is360 && coords[cell].lon<0)
      offsets[index+1]=(int)((360+coords[cell].lon-file->lon_min)/file->lon_res+0.5);
    else
      offsets[index+1]=(int)((coords[cell].lon-file->lon_min)/file->lon_res+0.5);
    if(checkcoord(offsets+index,cell,coords+cell,file))
    {
      switch(file->datatype)
      {
        case LPJ_FLOAT:
          free(f);
          break;
        case LPJ_DOUBLE:
          free(d);
          break;
        case LPJ_INT:
          free(idata);
          break;
        case LPJ_SHORT:
          free(s);
          break;
        default:
          break;
      }
      closeclimate_netcdf(file,TRUE);
      return TRUE;
    }
    for(i=0;i<size*file->var_len;i++)
    {
      switch(file->datatype)
      {
        case LPJ_FLOAT:
          if(ismissingvalue(f[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]],file->missing_value.f))
          {
            fprintf(stderr,"ERROR423: Missing value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              f[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(f);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          else if(isnan(f[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]))
          {
            fprintf(stderr,"ERROR423: Invalid value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              f[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(f);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          data[cell*size*file->var_len+i]=(float)(file->slope*f[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]+file->intercept);
          break;
        case LPJ_DOUBLE:
          if(ismissingvalue(d[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]],file->missing_value.d))
          {
            fprintf(stderr,"ERROR423: Missing value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              d[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(d);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          else if(isnan(d[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]))
          {
            fprintf(stderr,"ERROR423: Invalid value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              d[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(d);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          data[cell*size*file->var_len+i]=(float)(file->slope*d[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]+file->intercept);
          break;
        case LPJ_INT:
          if(idata[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]==file->missing_value.i)
          {
            fprintf(stderr,"ERROR423: Missing value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              idata[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(idata);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          data[cell*size*file->var_len+i]=(float)(file->slope*idata[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]+file->intercept);
          break;
        case LPJ_SHORT:
          if(s[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]==file->missing_value.s)
          {
            fprintf(stderr,"ERROR423: Missing value for cell=%d (",cell);
            fprintcoord(stderr,coords+cell);
            fprintf(stderr,") ");
            printindex(i,file->time_step,file->var_len);
            fprintf(stderr,".\n");
            if(iszero)
              s[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]=0;
            else
            {
              free(s);
              closeclimate_netcdf(file,TRUE);
              return TRUE;
            }
          }
          data[cell*size*file->var_len+i]=(float)(file->slope*s[file->nlon*(i*file->nlat+offsets[index])+offsets[index+1]]+file->intercept);
          break;
        default:
          break;
      } /* of 'switch' */
    }
  }
  switch(file->datatype)
  {
    case LPJ_FLOAT:
      free(f);
      break;
    case LPJ_DOUBLE:
      free(d);
      break;
    case LPJ_INT:
      free(idata);
      break;
    case LPJ_SHORT:
      free(s);
      break;
    default:
      break;
  }
  return FALSE;
} /* of 'readclimate2' */

#endif

int main(int argc,char **argv)
{
#ifdef USE_NETCDF
  Coordfile coordfile;
  Climatefile climate;
  Config config;
  char *outname,*endptr,*arglist;
  char * config_filename=NULL;
  float scale,*data=NULL;
  Filename coord_filename,filename;
  Coord *coords;
  Header header;
  Metadata metadata;
  FILE *file;
  int iarg,j,k,year,version;
  short *s=NULL;
  int *idata=NULL;
  Bool verbose,iszero,isjson;
  Time time=DAY;
  size_t var_len=0;
  char *id,*out_json;
  const char *progname;
  Filename grid_name;
  Type grid_type;
  Type datatype;
  /* set default values */
  filename.var=NULL;
  filename.map=MAP_NAME;
  filename.time=NULL;
  filename.unit=NULL;
  scale=1;
  datatype=LPJ_SHORT;
  verbose=iszero=isjson=FALSE;
  outname="out.clm"; /* default file name for output */
  id=LPJ_CLIMATE_HEADER;
  version=LPJ_CLIMATE_VERSION;
  initconfig(&config);
  initsetting_netcdf(&config.netcdf);
  progname=strippath(argv[0]);
  initmetadata(&metadata,NULL);
  for(iarg=1;iarg<argc;iarg++)
  {
    if(argv[iarg][0]=='-')
    {
      if(!strcmp(argv[iarg],"-h") || !strcmp(argv[iarg],"--help"))
      {
        printf("   cdf2clm (" __DATE__ ") Help\n"
               "   ==========================\n\n"
               "Convert NetCDF data into CLM input data for LPJmL version %s\n",getversion());
        printf(USAGE
               "\nArguments:\n"
               "-h,--help     print this help text\n"
               "-v,--verbose  print name of NetCDF files\n"
               "-scale factor scaling factor for CLM files. Default is one\n"
#ifdef USE_UDUNITS
               "-units u      set unit to convert from NetCDF file\n"
#endif
               "-var name     variable name in NetCDF file\n"
               "-time name    name of time in NetCDF file, default is 'time' or 'TIME'\n"
               "-map name     name of map in NetCDF metafile, default is \"" BAND_NAMES "\"\n"
               "-id string    LPJ header string in clm file\n"
               "-version v    version of clm header, default is %d\n"
               "-int          write int values in clm file, default is short\n"
               "-float        write float values in clm file, default is short\n"
               "-zero         write zero values in clm file if data is not found\n"
               "-json         JSON metafile is created with suffix '%s'\n"
               "-o clmfile    filename of CLM data file written. Default is '%s'\n"
               "-config file  read NetCDF setting from JSON file\n"
               "gridfile      filename of grid data file\n"
               "netcdffile    filename of NetCDF file(s) converted\n\n"
               "(C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file\n",
               progname,version,JSON_SUFFIX,outname);
        return EXIT_SUCCESS;
      }
      if(!strcmp(argv[iarg],"-var"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-var'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        filename.var=strdup(argv[++iarg]);
        check(filename.var);
      }
      else if(!strcmp(argv[iarg],"-time"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-time'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        filename.time=argv[++iarg];
      }
#ifdef USE_UDUNITS
      else if(!strcmp(argv[iarg],"-units"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-units'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        metadata.unit=strdup(argv[++iarg]);
        check(metadata.unit);
      }
#endif
      else if(!strcmp(argv[iarg],"-map"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-map'.\n"
                 USAGE,argv[0]);
          return EXIT_FAILURE;
        }
        metadata.map_name=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-o"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-o'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        outname=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-id"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-id'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        id=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-float"))
        datatype=LPJ_FLOAT;
      else if(!strcmp(argv[iarg],"-int"))
        datatype=LPJ_INT;
      else if(!strcmp(argv[iarg],"-v") || !strcmp(argv[iarg],"--verbose"))
        verbose=TRUE;
      else if(!strcmp(argv[iarg],"-zero"))
        iszero=TRUE;
      else if(!strcmp(argv[iarg],"-json"))
        isjson=TRUE;
      else if(!strcmp(argv[iarg],"-config"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Error: Missing argument after option '-config'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        config_filename=argv[++iarg];
      }
      else if(!strcmp(argv[iarg],"-scale"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-scale'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        scale=(float)strtod(argv[++iarg],&endptr);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Invalid number '%s' for option '-scale'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(scale==0)
        {
          fputs("Scale factor must not be zero.\n",stderr);
          return EXIT_FAILURE;
        }
      }
      else if(!strcmp(argv[iarg],"-version"))
      {
        if(argc==iarg+1)
        {
          fprintf(stderr,"Missing argument after option '-version'.\n"
                  ERR_USAGE,progname,progname);
          return EXIT_FAILURE;
        }
        version=strtol(argv[++iarg],&endptr,10);
        if(*endptr!='\0')
        {
          fprintf(stderr,"Invalid number '%s' for option '-version'.\n",argv[iarg]);
          return EXIT_FAILURE;
        }
        if(version<1)
        {
          fprintf(stderr,"Version=%d must be greater than zero.\n",version);
          return EXIT_FAILURE;
        }
        if(version>CLM_MAX_VERSION)
        {
          fprintf(stderr,"Version=%d greater than maximum version %d supported.\n",
                  version,CLM_MAX_VERSION);
          return EXIT_FAILURE;
        }
      }
      else
      {
        fprintf(stderr,"Invalid option '%s'.\n"
                  ERR_USAGE,argv[iarg],progname,progname);
        return EXIT_FAILURE;
      }
    }
    else
      break;
  }
  if(argc<=iarg)
  {
    fprintf(stderr,"Grid and NetCDF file missing.\n"
            ERR_USAGE,progname,progname);
    return EXIT_FAILURE;
  }
  if(argc<iarg+2)
  {
    fprintf(stderr,"NetCDF file missing.\n"
            ERR_USAGE,progname,progname);
    return EXIT_FAILURE;
  }
  if(datatype==LPJ_FLOAT && scale!=1)
  {
    fprintf(stderr,"Warning: Scaling was set to %g but datatype is float. As scaling factor will be ignored for datatype float, scaling is set to 1.",
            scale);
    scale=1;
  }
  if(config_filename!=NULL)
  {
    if(parse_config_netcdf(&config.netcdf,config_filename))
    {
      fprintf(stderr,"Error reading NetCDF configuration file `%s`.\n",config_filename);
      return EXIT_FAILURE;
    }
  }
  if(filename.time==NULL)
    filename.time=config.netcdf.time.name;
  coord_filename.name=argv[iarg];
  coord_filename.fmt=CLM;
  coordfile=opencoord(&coord_filename,TRUE);
  if(coordfile==NULL)
    return EXIT_FAILURE;
  coords=newvec(Coord,numcoord(coordfile));
  if(coords==NULL)
  {
    printallocerr("coords");
    closecoord(coordfile);
    return EXIT_FAILURE;
  }
  grid_type=getcoordtype(coordfile);
  config.ngridcell=numcoord(coordfile);
  getcellsizecoord(&header.cellsize_lon,&header.cellsize_lat,coordfile);
  config.resolution.lat=header.cellsize_lat;
  config.resolution.lon=header.cellsize_lon;
  for(j=0;j<numcoord(coordfile);j++)
    readcoord(coordfile,coords+j,&config.resolution);
  closecoord(coordfile);
  header.nyear=0;
  header.ncell=config.ngridcell;
  header.scalar=scale;
  header.order=CELLYEAR;
  header.firstcell=0;
  header.timestep=1;
  header.datatype=datatype;
  file=fopen(outname,"wb");
  if(file==NULL)
  {
    fprintf(stderr,"Error creating '%s': %s.\n",outname,strerror(errno));
    free(coords);
    return EXIT_FAILURE;
  }
  fwriteheader(file,&header,id,version);
  climate.oneyear=FALSE;
  for(j=iarg+1;j<argc;j++)
  {
    if(openclimate_netcdf(&climate,(j==iarg+1) ? &metadata : NULL,argv[j],&filename,metadata.unit,&config))
    {
      fprintf(stderr,"Error opening '%s'.\n",argv[j]);
      free(coords);
      fclose(file);
      return EXIT_FAILURE;
    }
    if(verbose)
      printf("%s: ",argv[j]);
    if(j==iarg+1)
    {
      header.firstyear=climate.firstyear;
      switch(climate.time_step)
      {
        case DAY:
          header.nstep=NDAYYEAR;
          header.nbands=climate.var_len;
          if(verbose)
            printf("daily");
          break;
        case MONTH:
          header.nstep=NMONTH;
          header.nbands=climate.var_len;
          if(verbose)
            printf("monthly");
          break;
        case YEAR: case MISSING_TIME:
          header.nstep=1;
          header.nbands=climate.var_len;
          if(verbose)
            printf((climate.time_step==YEAR) ? "yearly" : "no");
          break;
        case SECOND:
          fprintf(stderr,"Time step of second not supported in '%s'.\n",argv[j]);
          free(coords);
          fclose(file);
          closeclimate_netcdf(&climate,TRUE);
          return EXIT_FAILURE;
      }
      if(verbose)
      {
        if(climate.time_step==MISSING_TIME)
          printf(" time");
        else
        {
          printf(" time step");
          if(climate.isleap && climate.time_step==DAY)
            printf(" with leap days");
          printf(" from %d",climate.firstyear);
        }
        if(climate.slope!=1 || climate.intercept!=0)
          printf(", convert by %g*data%+g\n",climate.slope,climate.intercept);
        else
          printf("\n");
      }
      data=newvec(float,config.ngridcell*header.nbands*header.nstep);
      if(data==NULL)
      {
        printallocerr("data");
        free(coords);
        fclose(file);
        closeclimate_netcdf(&climate,TRUE);
        return EXIT_FAILURE;
      }
      switch(header.datatype)
      {
         case LPJ_SHORT:
           s=newvec(short,config.ngridcell*header.nbands*header.nstep);
           if(s==NULL)
           {
             printallocerr("short");
             free(coords);
             free(data);
             fclose(file);
             closeclimate_netcdf(&climate,TRUE);
             return EXIT_FAILURE;
           }
           break;
         case LPJ_INT:
           idata=newvec(int,config.ngridcell*header.nbands*header.nstep);
           if(idata==NULL)
           {
             printallocerr("int");
             free(coords);
             free(data);
             fclose(file);
             closeclimate_netcdf(&climate,TRUE);
             return EXIT_FAILURE;
           }
           break;
         case LPJ_FLOAT:
           break;
         default:
           fprintf(stderr,"Datatype %s not supported.\n",typenames[header.datatype]);
           free(coords);
           free(data);
           fclose(file);
           closeclimate_netcdf(&climate,TRUE);
           return EXIT_FAILURE;
      }
      if(metadata.unit==NULL)
        metadata.unit=getattr_netcdf(climate.ncid,climate.varid,"units");
      if(filename.var==NULL)
        filename.var=getvarname_netcdf(&climate);
      metadata.variable=strdup(filename.var);
      metadata.long_name=getattr_netcdf(climate.ncid,climate.varid,"long_name");
      metadata.standard_name=getattr_netcdf(climate.ncid,climate.varid,"standard_name");
      metadata.history=getattr_netcdf(climate.ncid,NC_GLOBAL,"history");
      metadata.source=getattr_netcdf(climate.ncid,NC_GLOBAL,"source");
      for(k=0;k<metadata.n_attr;k++)
      {
        if(!strcmp(metadata.attrs[k].name,"history") || !strcmp(metadata.attrs[k].name,"source"))
        {
          free(metadata.attrs[k].name);
          free(metadata.attrs[k].value);
          metadata.attrs[k]=metadata.attrs[metadata.n_attr-1];
          k--;
          metadata.n_attr--;
        }
      }
    }
    else
    {
      if(time!=climate.time_step)
      {
        fprintf(stderr,"Time axis is different in '%s'.\n",argv[j]);
        free(coords);
        free(data);
        free(s);
        free(idata);
        freemetadata(&metadata);
        free(filename.var);
        fclose(file);
        closeclimate_netcdf(&climate,TRUE);
        return EXIT_FAILURE;
      }
      if (var_len!=climate.var_len)
      {
        fprintf(stderr,"Dimension is different in '%s'.\n",argv[j]);
        free(coords);
        free(data);
        free(s);
        free(idata);
        freemetadata(&metadata);
        free(filename.var);
        fclose(file);
        closeclimate_netcdf(&climate,TRUE);
        return EXIT_FAILURE;
      }
      if(climate.firstyear!=header.firstyear+header.nyear)
      {
        fprintf(stderr,"First year %d in '%s' not last year %d.\n",climate.firstyear,argv[j],header.firstyear+header.nyear);
        free(coords);
        free(data);
        free(s);
        free(idata);
        freemetadata(&metadata);
        free(filename.var);
        fclose(file);
        closeclimate_netcdf(&climate,TRUE);
        return EXIT_FAILURE;
      }
    }
    time=climate.time_step;
    var_len=climate.var_len;
    for(year=0;year<climate.nyear;year++)
    {
      if(readclimate2(&climate,data,year,coords,iszero,&config))
      {
        fprintf(stderr,"Error reading '%s' in year %d.\n",argv[j],year+climate.firstyear);
        free(coords);
        free(data);
        free(s);
        free(idata);
        freemetadata(&metadata);
        free(filename.var);
        fclose(file);
        closeclimate_netcdf(&climate,TRUE);
        return EXIT_FAILURE;
      }
      switch(header.datatype)
      {
         case LPJ_FLOAT:
          if(fwrite(data,sizeof(float),config.ngridcell*header.nbands*header.nstep,file)!=config.ngridcell*header.nbands*header.nstep)
          {
            fprintf(stderr,"Error writing data in '%s' in year %d.\n",outname,year+climate.firstyear);
            free(coords);
            free(data);
            freemetadata(&metadata);
            free(filename.var);
            fclose(file);
            closeclimate_netcdf(&climate,TRUE);
            return EXIT_FAILURE;
          }
          break;
        case LPJ_SHORT:
          for(k=0;k<config.ngridcell*header.nbands*header.nstep;k++)
          {
            if(round(data[k]/scale)<SHRT_MIN || round(data[k]/scale)>SHRT_MAX)
            {
              fprintf(stderr,"WARNING: Data overflow for cell %d ",k/header.nbands/header.nstep);
              fprintcoord(stderr,coords+k/header.nbands/header.nstep);
              fprintf(stderr,") at %s %d in %d.\n",isdaily(climate) ? "day" : "month",(k % (header.nbands*header.nstep))+1,climate.firstyear+year);
            }
            s[k]=(short)round(data[k]/scale);
          }
          if(fwrite(s,sizeof(short),config.ngridcell*header.nbands*header.nstep,file)!=config.ngridcell*header.nbands*header.nstep)
          {
            fprintf(stderr,"Error writing data in '%s' in year %d.\n",outname,year+climate.firstyear);
            free(coords);
            free(data);
            free(s);
            freemetadata(&metadata);
            free(filename.var);
            fclose(file);
            closeclimate_netcdf(&climate,TRUE);
            return EXIT_FAILURE;
          }
          break;
        case LPJ_INT:
          for(k=0;k<config.ngridcell*header.nbands*header.nstep;k++)
            idata[k]=(int)round(data[k]/scale);
          if(fwrite(idata,sizeof(int),config.ngridcell*header.nbands*header.nstep,file)!=config.ngridcell*header.nbands*header.nstep)
          {
            fprintf(stderr,"Error writing data in '%s' in year %d.\n",outname,year+climate.firstyear);
            free(coords);
            free(data);
            free(idata);
            freemetadata(&metadata);
            free(filename.var);
            fclose(file);
            closeclimate_netcdf(&climate,TRUE);
            return EXIT_FAILURE;
          }
          break;
        default:
          break;
      }
    } /* of for(year=0;...) */
    header.nyear+=climate.nyear;
    closeclimate_netcdf(&climate,TRUE);
  }
  free(data);
  switch(header.datatype)
  {
    case LPJ_SHORT:
      free(s);
      break;
    case LPJ_INT:
      free(idata);
      break;
    default:
      break;
  }
  free(coords);
  rewind(file);
  if(version<4)
    header.nbands*=header.nstep;
  fwriteheader(file,&header,id,version);
  fclose(file);
  if(isjson)
  {
    out_json=malloc(strlen(outname)+strlen(JSON_SUFFIX)+1);
    if(out_json==NULL)
    {
      printallocerr("filename");
      freemetadata(&metadata);
      free(filename.var);
      return EXIT_FAILURE;
    }
    strcat(strcpy(out_json,outname),JSON_SUFFIX);
    arglist=catstrvec(argv,argc);
    if(arglist==NULL)
    {
      printallocerr("arglist");
      free(out_json);
      freemetadata(&metadata);
      free(filename.var);
      return EXIT_FAILURE;
    }
    file=fopen(out_json,"w");
    if(file==NULL)
    {
      printfcreateerr(out_json);
      free(out_json);
      free(arglist);
      freemetadata(&metadata);
      free(filename.var);
      return EXIT_FAILURE;
    }
    if(version<4)
      header.nbands/=header.nstep;
    grid_name.name=argv[iarg];
    grid_name.fmt=CLM;
    fprintjson(file,outname,NULL,arglist,&header,&metadata,&grid_name,grid_type,CLM,id,FALSE,version);
    free(arglist);
    free(out_json);
    fclose(file);
  }
  freemetadata(&metadata);
  free(filename.var);
  return EXIT_SUCCESS;
#else
  fprintf(stderr,"ERROR401: NetCDF is not supported in this version of %s.\n",argv[0]);
  return EXIT_FAILURE;
#endif
} /* of 'main' */
