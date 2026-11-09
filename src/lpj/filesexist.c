/**************************************************************************************/
/**                                                                                \n**/
/**                   f  i  l  e  s  e  x  i  s  t  .  c                           \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Functions checks whether input files exist and have the correct            \n**/
/**     format                                                                     \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

static int checksoilcode(Config *config)
{
  FILE *file;
  Bool swap;
  Bool *exist;
  size_t offset;
  Type type;
  int cell,ncell;
  int i;
  unsigned int soilcode;
  char *name;
  Metadata metadata;
  int *soilmap;
  initmetadata(&metadata,config->soil_filename.map);
  if(config->soil_filename.fmt!=CDF)
  {
    file=fopensoilcode(&config->soil_filename,&metadata,&swap,&offset,&type,config->nsoil,TRUE);
    if(file==NULL)
      return 1;
    if(fseek(file,offset,SEEK_SET))
    {
      fprintf(stderr,"ERROR107: Cannot seek in soilcode file to position %zu.\n",
              offset);
      return 1;
    }
    ncell=getnsoilcode(&config->soil_filename,&config->netcdf,config->nsoil,TRUE);
    if(metadata.map!=NULL)
    {
      soilmap=getsoilmap(metadata.map,config);
      if(soilmap!=NULL)
      {
        if(config->soilmap!=NULL)
          cmpsoilmap(soilmap,getmapsize(metadata.map),config);
        free(config->soilmap);
        config->soilmap=soilmap;
        config->soilmap_size=getmapsize(metadata.map);
      }
    }
    freemetadata(&metadata);
    if(config->soilmap==NULL)
    {
      config->soilmap=defaultsoilmap(&config->soilmap_size,config);
      if(config->soilmap==NULL)
        return 1;
    }
    exist=newvec(Bool,config->soilmap_size);
    if(exist==NULL)
    {
      printallocerr("exist");
      fclose(file);
      return 1;
    }
    for(i=0;i<config->soilmap_size;i++)
      exist[i]=FALSE;
    name=getrealfilename(&config->soil_filename);
    if(name==NULL)
    {
      printallocerr("name");
      fclose(file);
      free(exist);
      return 1;
    }
    for(cell=0;cell<ncell;cell++)
    {
      if(freadsoilcode(file,&soilcode,swap,type))
      {
        fprintf(stderr,"ERROR190: Unexpected end of file in '%s' for cell %d.\n",
                name,cell);
        free(name);
        fclose(file);
        free(exist);
        return 1;
      }
      if(soilcode>=config->soilmap_size)
      {
        fprintf(stderr,"ERROR250: Invalid soilcode %u of cell %d in '%s', must be in [0,%d].\n",
                soilcode,cell,name,config->soilmap_size-1);
        free(name);
        fclose(file);
        free(exist);
        return 1;
      }
      exist[soilcode]=TRUE;
    }
    fclose(file);
    for(i=0;i<config->soilmap_size;i++)
      if(!exist[i] && config->soilmap[i]!=0)
        fprintf(stderr,"WARNING035: Soilcode %d ('%s') not found in '%s'.\n",
                i,config->soilpar[config->soilmap[i]-1].name,name);
    free(exist);
    free(name);
  }
  return 0;
} /* of 'checksoilcode' */

static int checkfile(const Config *config,const char *name,const Filename *filename)
{
  if(filename->fmt==FMS)
    return 0;
  if(filename->fmt==SOCK)
  {
    if(config->start_coupling<=config->firstyear-config->nspinup)
      return 0;
    fprintf(stderr,"ERROR149: No filename specified for %s data required for socket connection before coupling year %d, first simulation year=%d.\n",
            name,config->start_coupling,config->firstyear-config->nspinup);
    return 1;
  }
  if(getfilesize(filename->name)==-1)
  {
    printfopenerr(filename->name);
    return 1;
  }
  else
    return 0;
} /* of 'checkfile' */

static int checkinputdata(const Config *config,const Filename *filename,const char *name,const char *unit,Type datatype,int size)
{
  Infile file;
  if(openinputdata(&file,filename,name,unit,datatype,1.0,size,config))
    return 1;
  closeinput(&file);
  return 0;
} /* of 'checkinputdata' */

static int checkinputfile(const Config *config,const Filename *filename,const char *unit,Type datatype,size_t len)
{
  FILE *file;
  Header header;
  String headername;
  int version;
  Bool swap;
  Input_netcdf input;
  size_t offset;
  Metadata metadata;
  if(filename->fmt==CDF)
  {
    input=openinput_netcdf(filename,unit,len,config);
    if(input==NULL)
      return 1;
    closeinput_netcdf(input);
  }
  else
  {
    initmetadata(&metadata,NULL);
    file=openinputfile(&header,&metadata,&swap,filename,headername,unit,datatype,&version,&offset,FALSE,config);
    freemetadata(&metadata);
    if(file==NULL)
      return 1;
    fclose(file);
    if(len==0)
      len=1;
    if(header.nbands!=len)
    {
      fprintf(stderr,"ERROR218: Number of bands %d in '%s' is not %zu.\n",header.nbands,filename->name,len);
      return 1;
    }
  }
  return 0;
} /* of 'checkinputfile' */

static int checkcountryfile(const Config *config,const Filename *filename)
{
  FILE *file;
  Header header;
  String headername;
  int version;
  Bool swap;
  Input_netcdf input;
  size_t offset;
  if(filename->fmt==CDF)
  {
    input=openinput_netcdf(filename,NULL,0,config);
    if(input==NULL)
      return 1;
    closeinput_netcdf(input);
  }
  else
  {
    file=openinputfile(&header,NULL,&swap,filename,headername,NULL,LPJ_SHORT,&version,&offset,FALSE,config);
    if(file==NULL)
      return 1;
    fclose(file);
    if(header.nbands!=1 && header.nbands!=2)
    {
      fprintf(stderr,"ERROR218: Number of bands %d in '%s' is not 1 or 2.\n",header.nbands,filename->name);
      return 1;
    }
  }
  return 0;
} /* of 'checkcountryfile' */

static int checklanduse(const Config *config)
{
  Climatefile landuse;
  Metadata metadata;
  if(config->landuse_filename.fmt==SOCK)
  {
    if(config->start_coupling<=config->firstyear-config->nspinup)
      return 0;
    fprintf(stderr,"ERROR149: No filename specified for landuse data required for socket connection before coupling year %d, first simulation year=%d.\n",
            config->start_coupling,config->firstyear-config->nspinup);
    return 1;
  }
 /* open landuse input data */
  initmetadata(&metadata,NULL);
  if(opendata_seq(&landuse,&metadata,&config->landuse_filename,"landuse","1",LPJ_SHORT,0.001,2*config->landusemap_size,FALSE,config))
  {
    return 1;
  }
  freemetadata(&metadata);
  if(landuse.var_len!=2*config->landusemap_size && landuse.var_len!=4*config->landusemap_size)
  {
    fprintf(stderr,
            "ERROR147: Invalid number of bands=%zu in landuse data file, must be %d or %d.\n",
            landuse.var_len,2*config->landusemap_size,4*config->landusemap_size);
    closeclimatefile(&landuse,TRUE);
    return 1;
  }
  if(landuse.var_len!=4*config->landusemap_size)
    fputs("WARNING024: Land-use input does not include irrigation systems, suboptimal country values are used.\n",stderr);
  closeclimatefile(&landuse,TRUE);
  return 0;
} /* of 'checklanduse' */

static int checklandcover(int npft,Config *config)
{
  Climatefile landcover;
  Metadata metadata;
  if(config->landcover_filename.fmt==SOCK)
  {
    if(config->start_coupling<=config->firstyear-config->nspinup)
      return 0;
    fprintf(stderr,"ERROR149: No filename specified for landcover data required for socket connection before coupling year %d, first simulation year=%d.\n",
            config->start_coupling,config->firstyear-config->nspinup);
    return 1;
  }
  /* open landcover input data */
  initmetadata(&metadata,config->landcover_filename.map);
  if(opendata_seq(&landcover,&metadata,&config->landcover_filename,"landcover","1",LPJ_SHORT,0.01,getnnat(npft,config),FALSE,config))
    return 1;
  if(config->landcovermap==NULL)
  {
    /* No landcovermap defined in lpjml configuration file */
    if(metadata.map==NULL)
    {
      /* no map found, set default 1:1 map */
      config->landcovermap=defaultpftmap("landcovermap",getnnat(npft,config),config);
      config->landcovermap_size=getnnat(npft,config);
    }
    else
    {
      /* get landcovermap from input file */
      config->landcovermap=getpftmap(metadata.map,"landcovermap",getnnat(npft,config),config);
      config->landcovermap_size=getmapsize(metadata.map);
    }
    if(config->landcovermap==NULL)
    {
      freemetadata(&metadata);
      closeclimatefile(&landcover,TRUE);
      return 1;
    }
  }
  freemetadata(&metadata);
  if(landcover.var_len!=config->landcovermap_size)
  {
    fprintf(stderr,
            "ERROR147: Invalid number of bands=%zu in landcover data file, must be %d\n",
            landcover.var_len,config->landcovermap_size);
    closeclimatefile(&landcover,TRUE);
    return 1;
  }
  closeclimatefile(&landcover,TRUE);
  return 0;
} /* of 'checklandcover' */

static int checkdatafile(const Config *config,const Filename *filename,char *name,char *unit,Type datatype,int nbands,Bool checkclimate)
{
  char *climate;
  Climatefile input;
  Metadata metadata;
  /* open input data */
  if(filename->fmt==SOCK)
    return 0;
  initmetadata(&metadata,filename->map);
  if(opendata_seq(&input,&metadata,filename,name,unit,datatype,1,nbands,TRUE,config))
    return 1;
  if(metadata.attrs!=NULL)
  {
    climate=getattr(metadata.attrs,metadata.n_attr,"climate");
    if(climate!=NULL)
    {
      if(config->climate!=NULL && strcmp(climate,config->climate))
      {
        fprintf(stderr,"ERROR147: Climate source %s in file '%s',differs from %s in climate input.\n",
                climate,filename->name,config->climate);
      }
      free(climate);
    }
  }
  freemetadata(&metadata);
  closeclimatefile(&input,TRUE);
  return 0;
} /* of 'checkdatafile' */

static int checklandusefile(Config *config,const Filename *filename,const char *name,Bool cftonly,Bool isfallow,Bool urban,Bool check_title,Bool check_basetemp,int **cftmap,int *cftmapsize,const char *unit,int npft,int ncft)
{
  FILE *file;
  Header header;
  String headername;
  int version,rc=0;
  Bool swap;
  Climatefile input;
  size_t offset;
  Metadata metadata;
  initmetadata(&metadata,filename->map);
  if(filename->fmt==CDF)
  {
    if(openfile_netcdf(&input,&metadata,filename,unit,config))
      return 1;
    closeclimate_netcdf(&input,TRUE);
  }
  else
  {
    file=openinputfile(&header,&metadata,&swap,filename,headername,NULL,LPJ_SHORT,&version,&offset,FALSE,config);
    if(file==NULL)
      return 1;
    fclose(file);
  }
  if(check_title)
  {
    if(checktitle(metadata.attrs,metadata.n_attr,filename->name,&config->landuse,TRUE) && config->pedantic)
      rc=1;
  }
  getmap(metadata.map,filename->name,name,cftonly,isfallow,urban,cftmap,cftmapsize,npft,ncft,config);
  if(*cftmap==NULL)
    *cftmap=defaultcftmap(cftmapsize,name,cftonly,isfallow,urban,npft,ncft,config);
  if(check_basetemp)
  {
    if(filename->fmt==META || filename->fmt==CDF)
    {
      if(metadata.basetemp==NULL)
      {
        fprintf(stderr,"WARNING041: No basetemp array found in crop PHU file '%s'.\n",
                filename->name);
      }
      else
      {
        if(checkbasetemp(metadata.basetemp,metadata.basetemp_size,npft,config))
          rc=1;
      }
      if(metadata.hlimit==NULL)
      {
        fprintf(stderr,"WARNING041: No hlimit array found in crop PHU file '%s'.\n",
                filename->name);
      }
      else
      {
        if(checkhlimit(metadata.hlimit,metadata.hlimit_size,npft,config))
        rc=1;
      }
    }
    else
    {
      fprintf(stderr,"WARNING041: Crop PHU file '%s' is not a JSON metafile or NetCDF file, no basetemp and hlimit array found.\n",
               filename->name);
    }
  }
  freemetadata(&metadata);
  return rc;
} /* of 'checklandusefile' */

static int checkclmfile(Config *config,const char *data_name,const Filename *filename,const char *unit,Type datatype,Bool isclimate,Bool check, Bool check_title)
{
  FILE *file;
  Header header;
  String headername;
  int version;
  Bool swap;
  char *s,*name;
  Climatefile input;
  size_t offset;
  int first,last,year,count;
  Metadata metadata;
  if(filename->fmt==FMS)
    return 0;
  if(filename->fmt==SOCK)
  {
    if(config->start_coupling<=config->firstyear-config->nspinup)
      return 0;
    fprintf(stderr,"ERROR149: No filename specified for %s data required for socket connection before coupling year %d, first simulatiomn year=%d.\n",
            data_name,config->start_coupling,config->firstyear-config->nspinup);
    return 1;
  }
  initmetadata(&metadata,NULL);
  if(filename->fmt==CDF)
  {
    input.oneyear=FALSE;
    s=strchr(filename->name,'[');
    if(s!=NULL && sscanf(s,"[%d-%d]",&first,&last)==2)
    {
      s=mkfilename(filename->name);
      if(s==NULL)
      {
        fprintf(stderr,"ERROR225: Cannot parse filename '%s'.\n",filename->name);
        return 0;
      }
      count=0;
      for(year=first;year<=last;year++)
      {
        name=getsprintf(s,year);
        if(openclimate_netcdf(&input,&metadata,name,filename,unit,config))
        {
          count++;
        }
        else
        {
          if(check_title)
          {
            if(checktitle(metadata.attrs,metadata.n_attr,name,&config->climate,TRUE) && config->pedantic)
              count++;
          }
          freemetadata(&metadata);
          closeclimate_netcdf(&input,TRUE);
        }
        free(name);
      }
      free(s);
      return count;
    }
    else
    {
      if(openclimate_netcdf(&input,&metadata,filename->name,filename,unit,config))
        return 1;
      if(check_title)
      {
        if(checktitle(metadata.attrs,metadata.n_attr,filename->name,&config->climate,TRUE) && config->pedantic)
        {
          freemetadata(&metadata);
          closeclimate_netcdf(&input,TRUE);
        }
      }
      freemetadata(&metadata);
      closeclimate_netcdf(&input,TRUE);
      if(check)
      {
        if(input.firstyear>config->firstyear)
        {
          fprintf(stderr,"%s: First year=%d in '%s' is greater than first simulation year %d.\n",
                  (config->nspinup==0) ? "ERROR200" : "WARNING043",input.firstyear,filename->name,config->firstyear);
          if(config->nspinup==0)
            return 1;
        }
        if(!config->fix_climate && input.firstyear+input.nyear-1<config->lastyear)
        {
          fprintf(stderr,"ERROR237: Last year=%d in '%s' is less than last simulation year %d.\n",input.firstyear+input.nyear-1,filename->name,config->lastyear);
          return 1;
        }
        else if(config->fix_climate && input.firstyear+input.nyear-1<max(config->fix_climate_year,config->fix_climate_interval[1]))
        {
          fprintf(stderr,"ERROR237: Last year=%d in '%s' is less than last simulation year %d.\n",input.firstyear+input.nyear-1,filename->name,max(config->fix_climate_year,config->fix_climate_interval[1]));
          return 1;
        }
      }
    }
  }
  else
  {
    file=openinputfile(&header,&metadata,&swap,filename,headername,unit,datatype,&version,&offset,FALSE,config);
    if(file==NULL)
      return 1;
    fclose(file);
    if(check_title)
    {
      if(checktitle(metadata.attrs,metadata.n_attr,filename->name,&config->climate,TRUE) && config->pedantic)
      {
        freemetadata(&metadata);
        return 1;
      }
    }
    freemetadata(&metadata);
    if(check)
    {
      if(header.firstyear>config->firstyear)
      {
        fprintf(stderr,"%s: First year=%d in '%s' is greater than first simulation year %d.\n",
                (config->nspinup==0) ? "ERROR200" : "WARNING043",header.firstyear,filename->name,config->firstyear);
        if(config->nspinup==0)
          return 1;
      }
      if(!config->fix_climate && header.firstyear+(header.nyear-1)*config->delta_year<config->lastyear)
      {
        fprintf(stderr,"ERROR237: Last year=%d in '%s' is less than last simulation year %d.\n",header.firstyear+(header.nyear-1)*config->delta_year,filename->name,config->lastyear);
        return 1;
      }
      else if(config->fix_climate && header.firstyear+header.nyear-1<max(config->fix_climate_year,config->fix_climate_interval[1]))
      {
        fprintf(stderr,"ERROR237: Last year=%d in '%s' is less than last simulation year %d.\n",header.firstyear+header.nyear-1,filename->name,max(config->fix_climate_year,config->fix_climate_interval[1]));
        return 1;
      }
    }
  }
  return 0;
} /* of 'checkclmfile' */

static int checkrestartfile(Config *config, const char *filename)
{
  Bstruct file;
  file=openrestart(filename,config,
                   config->npft[GRASS]+config->npft[TREE],config->npft[CROP]);
  if(file==NULL)
    return 1;
  bstruct_finish(file);
  return 0;
} /* of 'checkrestartfile' */

static int checksoilfile(Config *config,const Filename *filename)
{
  int size;
  size=getnsoilcode(filename,&config->netcdf,config->nsoil,TRUE);
  if(size==-1)
    return 1;
  if(size<config->nall+config->firstgrid)
  {
    fprintf(stderr,"ERROR240: Number of cells=%d in soil code file '%s' too short, must be %d.\n",
            size,filename->name,config->nall+config->firstgrid);
    return 1;
  }
  return 0;
} /* of 'checksoilfile' */

static int checkdir(const char *path)
{
  if(getfilesize(path)==-1)
  {
    fprintf(stderr,"ERROR100: Directory '%s' cannot be openend: %s.\n",path,
            strerror(errno));
    return 1;
  }
  else if(!isdir(path))
  {
    fprintf(stderr,"ERROR241: '%s' is not a directory.\n",path);
    return 1;
  }
  else
    return 0;
} /* of 'checkdir' */

static int checkcoordfileclm(Config *config,const Filename *filename)
{
  float lon,lat;
  Coordfile coordfile;
  coordfile=opencoord(filename,isroot(*config));
  if(coordfile==NULL)
  {
    config->resolution.lon=config->resolution.lat=0.5;
    return 1;
  }
  getcellsizecoord(&lon,&lat,coordfile);
  config->resolution.lon=lon;
  config->resolution.lat=lat;
  closecoord(coordfile);
  return 0;
} /* of 'checkcoordfileclm' */

static int checkcoordfile(Config *config,const Filename *filename)
{
  Map *map=NULL;
  int *soilmap=NULL;
  Coord_netcdf coord_netcdf;
  coord_netcdf=opencoord_netcdf(filename->name,&map,filename->map,filename->var,&config->netcdf,TRUE);
  if(coord_netcdf==NULL)
    return 1;
  if(map!=NULL)
  {
    soilmap=getsoilmap(map,config);
    if(soilmap!=NULL)
    {
      if(config->soilmap!=NULL)
        cmpsoilmap(soilmap,getmapsize(map),config);
      free(config->soilmap);
      config->soilmap=soilmap;
      config->soilmap_size=getmapsize(map);
    }
    freemap(map);
  }
  if(config->soilmap==NULL)
  {
    config->soilmap=defaultsoilmap(&config->soilmap_size,config);
    if(config->soilmap==NULL)
      return 0;
  }
  getresolution_netcdf(coord_netcdf,&config->resolution);
  closecoord_netcdf(coord_netcdf);
  return 0;
} /* of 'checkcoordfile' */

Bool filesexist(Config *config, /**< LPJmL configuration */
                Bool isout      /**< write output on stdout (TRUE/FALSE) */
               )                /** \return TRUE on error */
{
  int i,bad,badout;
  long long size;
  char *path,*oldpath;
  bad=0;
  if(config->soil_filename.fmt!=CDF)
  {
    bad+=checkcoordfileclm(config,&config->coord_filename);
    if(checksoilfile(config,&config->soil_filename))
      bad++;
    else
      bad+=checksoilcode(config);
  }
  else
    bad+=checkcoordfile(config,&config->soil_filename);
  if(config->landfrac_from_file)
    bad+=checkinputdata(config,&config->landfrac_filename,"landfrac","1",LPJ_SHORT,0);
  if(config->with_lakes)
    bad+=checkinputdata(config,&config->lakes_filename,"lakes","1",LPJ_SHORT,0);
  bad+=checkinputdata(config, &config->kbf_filename,"kbf",NULL,LPJ_FLOAT,0);
  bad+=checkinputdata(config, &config->slope_filename,"slope_mean",NULL,LPJ_FLOAT,0);
  bad+=checkinputdata(config, &config->slope_min_filename,"slope_min",NULL,LPJ_FLOAT,0);
  bad+=checkinputdata(config, &config->slope_max_filename,"slope_max",NULL,LPJ_FLOAT,0);
  if(config->river_routing)
  {
    if(config->extflow)
      bad+=checkclmfile(config,"extflow",&config->extflow_filename,NULL,LPJ_FLOAT,FALSE,FALSE,TRUE);
    bad+=checkinputfile(config,&config->drainage_filename,NULL,LPJ_INT,(config->drainage_filename.fmt==CDF) ? 0 : 2);
    if(config->withlanduse!=NO_LANDUSE)
      bad+=checkinputdata(config,&config->neighb_irrig_filename,"neigbour irrigation",NULL,LPJ_INT,0);
  }
  if(config->ishuman_ign_prob)
    bad+=checkdatafile(config,&config->human_ign_prob_filename,"human ign prob",NULL,LPJ_SHORT,1,FALSE);
  if(config->ispopulation==DENS_POPULATION)
    bad+=checkdatafile(config,&config->popdens_filename,"popdens","km-2",LPJ_SHORT,1,FALSE);
  else if(config->ispopulation==NUM_POPULATION)
    bad+=checkdatafile(config,&config->popdens_filename,"popnum","1",LPJ_SHORT,1,FALSE);
  if(!config->unlim_nitrogen && !config->no_ndeposition)
  {
    bad+=checkclmfile(config,"NO3 deposition",&config->no3deposition_filename,"g/m2/day",LPJ_FLOAT,FALSE,FALSE,FALSE);
    bad+=checkclmfile(config,"NH4 deposition",&config->nh4deposition_filename,"g/m2/day",LPJ_FLOAT,FALSE,FALSE,FALSE);
  }
  bad+=checkinputdata(config,&config->soilph_filename,"soilPH",NULL,LPJ_SHORT,0);
  if(config->grassharvest_filename.name!=NULL)
    bad+=checkinputdata(config,&config->grassharvest_filename,"grassharvest",NULL,LPJ_SHORT,0);
  bad+=checkclmfile(config,"wind speed",&config->wind_filename,"m/s",LPJ_SHORT,TRUE,TRUE,TRUE);
  bad+=checkinputdata(config,&config->hydrotopes_filename,"hydrotopes",NULL,LPJ_SHORT,CTI_DATA_LENGTH);
  if(isspitfire(config))
  {
    if(config->fdi==WVPD_INDEX)
      bad+=checkclmfile(config,"humidity",&config->humid_filename,"kg/kg",LPJ_SHORT,TRUE,TRUE,TRUE);
    if(config->max_firesize)
      bad+=checkinputfile(config,&config->max_firesize_filename,NULL,LPJ_SHORT,0);
    if(config->prescribe_burntarea)
      bad+=checkclmfile(config,"burnt area",&config->burntarea_filename,"hectare",LPJ_SHORT,FALSE,TRUE,FALSE);
    if(config->prescribe_ignition)
      bad+=checkclmfile(config,"ignition",&config->ignition_filename,NULL,LPJ_SHORT,TRUE,FALSE,FALSE);
    else
      bad+=checkclmfile(config,"lightning",&config->lightning_filename,"hectare-1 d-1",LPJ_INT,FALSE,FALSE,FALSE);
    if(config->ispopulation)
      bad+=checkclmfile(config,"human ignition",&config->human_ignition_filename,"yr-1",LPJ_SHORT,FALSE,FALSE,FALSE);
  }
  if(config->fire==SPITFIRE)
  {
    bad+=checkclmfile(config,"tmin",&config->tmin_filename,"celsius",LPJ_SHORT,TRUE,TRUE,TRUE);
    bad+=checkclmfile(config,"tmax",&config->tmax_filename,"celsius",LPJ_SHORT,TRUE,TRUE,TRUE);
  }
  else if(config->fire==SPITFIRE_TAMP)
  {
    if(checkclmfile(config,"tamp",&config->tamp_filename,NULL,LPJ_SHORT,TRUE,TRUE,TRUE))
    {
      fputs("=====001: Use \"spitfire\" fire setting instead.\n",stderr);
      bad++;
    }
  }
  if(config->wateruse)
    bad+=checkclmfile(config,"wateruse",&config->wateruse_filename,"dm3/day",LPJ_INT,FALSE,FALSE,FALSE);
  bad+=checkclmfile(config,"temp",&config->temp_filename,"celsius",LPJ_SHORT,TRUE,TRUE,TRUE);
  bad+=checkclmfile(config,"precipitation",&config->prec_filename,"kg/m2/day",LPJ_SHORT,TRUE,TRUE,TRUE);
  if(config->isanomaly)
  {
    bad+=checkclmfile(config,"temp anomaly",&config->delta_temp_filename,"celsius",LPJ_SHORT,FALSE,FALSE,TRUE);
    bad+=checkclmfile(config,"precipitation anomaly",&config->delta_prec_filename,"kg/m2/day",LPJ_SHORT,FALSE,TRUE,TRUE);
    bad+=checkclmfile(config,"lwnet anomaly",&config->delta_lwnet_filename,"W/m2",LPJ_SHORT,FALSE,TRUE,TRUE);
    bad+=checkclmfile(config,"swdown anomaly",&config->delta_swdown_filename,"W/m2",LPJ_SHORT,FALSE,TRUE,TRUE);
    if(config->with_glaciers)
      bad+=checkclmfile(config,"icefrac",&config->icefrac_filename,NULL,LPJ_SHORT,FALSE,TRUE,FALSE);
  }
#ifdef IMAGE
  if (config->wateruse_wd_filename.name != NULL)
    bad+=checkclmfile(config,"wateruse_wd",&config->wateruse_wd_filename,"dm3/day",LPJ_INT,FALSE,FALSE,FALSE);
#endif
  bad+=checkclmfile(config,(config->radiation_lwdown) ? "lwdown" : "lwnet",&config->lwnet_filename,"W/m2",LPJ_SHORT,TRUE,TRUE,TRUE);
  bad+=checkclmfile(config,"swdown",&config->swdown_filename,"W/m2",LPJ_SHORT,TRUE,TRUE,TRUE);
  bad+=checkfile(config,"co2",&config->co2_filename);
  if(config->with_methane && config->with_dynamic_ch4==PRESCRIBED_CH4)
    bad+=checkfile(config,"ch4",&config->ch4_filename);
  if(config->wet_filename.name!=NULL)
    bad+=checkclmfile(config,"wet days",&config->wet_filename,"day",LPJ_SHORT,TRUE,FALSE,TRUE);
#ifdef IMAGE
  if(config->sim_id==LPJML_IMAGE)
  {
    bad+=checkclmfile(config,"temp var",&config->temp_var_filename,NULL,LPJ_SHORT,FALSE,TRUE,TRUE);
    bad+=checkclmfile(config,"prec var",&config->prec_var_filename,NULL,LPJ_SHORT,FALSE,TRUE,TRUE);
    bad+=checkclmfile(config,"prodpool",&config->prodpool_init_filename,NULL,LPJ_SHORT,FALSE,TRUE,FALSE);
  }
#endif
  if(ischeckpointrestart(config) && getfilesize(config->checkpoint_restart_filename)!=-1)
  {
    config->ischeckpoint=TRUE;
    if(checkrestartfile(config,config->checkpoint_restart_filename))
      bad++;
    else
      printf("Starting from checkpoint file '%s' in year %d.\n",
             config->checkpoint_restart_filename,config->checkpointyear);
  }
  else if(config->restart_filename!=NULL)
  {
    config->ischeckpoint=FALSE;
    bad+=checkrestartfile(config,config->restart_filename);
  }
  if(config->prescribe_landcover!=NO_LANDCOVER)
    bad+=checklandcover(config->npft[GRASS]+config->npft[TREE],config);
  if(config->withlanduse!=NO_LANDUSE)
  {
    if(checklandusefile(config,&config->landuse_filename,"landusemap",FALSE,TRUE,TRUE,TRUE,FALSE,
                          &config->landusemap,&config->landusemap_size,"1",config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
      bad++;
    else
      bad+=checklanduse(config);
    if(config->sdate_option>=PRESCRIBED_SDATE)
    {
      if(checklandusefile(config,&config->sdate_filename,"sdatemap",TRUE,FALSE,FALSE,FALSE,FALSE,
                          &config->sdatemap,&config->sdatemap_size,NULL,config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
        bad++;
      else
        bad+=checkdatafile(config,&config->sdate_filename,"sowing",NULL,LPJ_SHORT,2*config->sdatemap_size,FALSE);
    }
    if(config->iscotton)
    {
      bad+=checkinputdata(config,&config->sowing_cotton_rf_filename,"sowing cotton rf",NULL,LPJ_SHORT,0);
      bad+=checkinputdata(config,&config->harvest_cotton_rf_filename,"harvest cotton rf",NULL,LPJ_SHORT,0);
      bad+=checkinputdata(config,&config->sowing_cotton_ir_filename,"sowing cotton ir",NULL,LPJ_SHORT,0);
      bad+=checkinputdata(config,&config->harvest_cotton_ir_filename,"harvest cotton ir",NULL,LPJ_SHORT,0);
    }
    if(config->crop_phu_option>=PRESCRIBED_CROP_PHU)
    {
      if(checklandusefile(config,&config->crop_phu_filename,"crop_phumap",TRUE,FALSE,FALSE,FALSE,TRUE,
                          &config->crop_phumap,&config->crop_phumap_size,NULL,config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
        bad++;
      else if(checkdatafile(config,&config->crop_phu_filename,"crop phu",NULL,LPJ_SHORT,2*config->crop_phumap_size,TRUE))
        bad++;
    }
    bad+=checkcountryfile(config,&config->countrycode_filename);
    if(config->reservoir)
    {
      bad+=checkinputdata(config,&config->elevation_filename,"elevation","m",LPJ_SHORT,0);
      if(config->reservoir_filename.fmt==CDF)
      {
        bad+=checkinputdata(config,&config->reservoir_filename,"year reservoir",NULL,LPJ_INT,0);
        bad+=checkinputdata(config,&config->capacity_reservoir_filename,"capacity reservoir",NULL,LPJ_FLOAT,0);
        bad+=checkinputdata(config,&config->area_reservoir_filename,"area reservoir",NULL,LPJ_FLOAT,0);
        bad+=checkinputdata(config,&config->inst_cap_reservoir_filename,"inst cap reservoir",NULL,LPJ_INT,0);
        bad+=checkinputdata(config,&config->height_reservoir_filename,"height reservoir","m",LPJ_INT,0);
        bad+=checkinputdata(config,&config->purpose_reservoir_filename,"purpose reservoir",NULL,LPJ_INT,NPURPOSE);
      }
      else
        bad+=checkinputfile(config,&config->reservoir_filename,NULL,LPJ_FLOAT,10);
    }
    if(config->fertilizer_input==FERTILIZER &&!config->fix_fertilization)
    {
      if(checklandusefile(config,&config->fertilizer_nr_filename,"fertilizermap",FALSE,FALSE,FALSE,TRUE,FALSE,
                          &config->fertilizermap,&config->fertilizermap_size,"g/m2",config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
       bad++;
      else
       bad+=checkdatafile(config,&config->fertilizer_nr_filename,"fertilizer","g/m2",LPJ_SHORT,2*config->fertilizermap_size,FALSE);
    }
    if (config->manure_input&&!config->fix_fertilization)
    {
      if(checklandusefile(config,&config->manure_nr_filename,"manuremap",FALSE,FALSE,FALSE,TRUE,FALSE,
                          &config->manuremap,&config->manuremap_size,"g/m2",config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
        bad++;
      else
        bad+=checkdatafile(config,&config->manure_nr_filename,"manure","g/m2",LPJ_SHORT,2*config->manuremap_size,FALSE);
    }
    if(config->residue_treatment==READ_RESIDUE_DATA)
    {
      if(checklandusefile(config,&config->residue_data_filename,"residuemap",FALSE,TRUE,FALSE,FALSE,FALSE,
                          &config->residuemap,&config->residuemap_size,"1",config->npft[GRASS]+config->npft[TREE],config->npft[CROP]))
        bad++;
      else
        bad+=checkdatafile(config,&config->residue_data_filename,"residue extraction",NULL,LPJ_SHORT,config->residuemap_size,FALSE);
    }
#ifdef IMAGE
    if(config->aquifer_irrig)
    {
      bad+=checkinputfile(config,&config->aquifer_filename,NULL,LPJ_SHORT,0);
    }
#endif
    if(config->tillage_type==READ_TILLAGE)
      bad+=checkdatafile(config,&config->with_tillage_filename,"tillage",NULL,LPJ_SHORT,1,FALSE);
    if(config->prescribe_lsuha)
      bad+=checkdatafile(config,&config->lsuha_filename,"livestock density","LSU/ha",LPJ_SHORT,1,TRUE);
  }
  badout=0;
  oldpath=strdup("");
  if(config->nall!=-1 && config->n_out)
    size=outputfilesize(config);
  else
    size=0;
  for(i=0;i<config->n_out;i++)
  {
    if(config->outputvars[i].filename.fmt!=SOCK)
    {
      path=getpath(config->outputvars[i].filename.name);
      if(strcmp(path,oldpath))
      {
        if(checkdir(path))
          badout++;
        else if(config->nall!=-1 && diskfree(path)<size)
          fprintf(stderr,"WARNING033: Disk space on '%s' is insufficient for output files.\n",path);
        free(oldpath);
        oldpath=path;
        if(config->outputvars[i].id==GRID && config->grid_type==LPJ_SHORT && (config->outputvars[i].filename.fmt==RAW || config->outputvars[i].filename.fmt==CLM) && (isfloatcoord(config->resolution.lat*0.5,0.01) || isfloatcoord(config->resolution.lon*0.5,0.01)))
          fprintf(stderr,"WARNING041: Cell size (%g,%g) does not allow short datatype for grid with scaling factor 0.01 in '%s'.\n",
                  config->resolution.lat,config->resolution.lon,config->outputvars[i].filename.name);
      }
      else
        free(path);
    }
  }
  free(oldpath);
  if(config->write_restart_filename!=NULL)
  {
    path=getpath(config->write_restart_filename);
    badout+=checkdir(path);
    free(path);
  }
  if((config->n_out || config->write_restart_filename!=NULL) && badout==0)
  {
    if(isout)
      puts("All output directories exist.");
  }
  else
    fprintf(stderr,"%d output directories do not exist.\n",badout);
  if(bad)
    fprintf(stderr,"%d input files do not exist or have errors.\n",bad);
  else if(isout)
    puts("All input files exist.");
  return bad>0 || badout>0;
} /* of 'filesexist' */
