/**************************************************************************************/
/**                                                                                \n**/
/**                 p  r  i  n  t  h  a  r  v  e  s  t  .  c                       \n**/
/**                                                                                \n**/
/**     Program prints global harvest carbon for crops and managed land            \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "grass.h"
#include "tree.h"
#include "crop.h"
#include "grassland.h"
#include "natural.h"
#include "grassland.h"
#include "biomass_tree.h"
#include "biomass_grass.h"
#include "agriculture.h"
#include "agriculture_grass.h"
#include "agriculture_tree.h"
#include "wetland.h"
#include "urban.h"

#define NTYPES 3 /* number of PFT types: grass, tree, crop */
#define NSTANDTYPES 17 /* number of stand types / land use types as defined in landuse.h*/

#define USAGE "Usage: %s [-nopp] [-pp cmd] [-outpath dir] [-inpath dir]\n"\
              "       [-check_json_read] [-check_json_read_ignore list] [-check_json_read_only list]\n"\
              "       [[-Dmacro[=value]] [-Idir] ...] filename\n"

#define fread_data(file,harvest,index) if(fread(harvest,sizeof(float),1,file)!=1) \
  { \
    fprintf(stderr,"Error: Unexpected end of file in '%s'.\n",config.outputvars[index].filename.name);\
    return EXIT_FAILURE; \
  }

static int findfile2(const Outputvar *output,int n,int id)
{
  int i;
  for(i=0;i<n;i++)
   if(output[i].id==id)
     return i;
  return NOT_FOUND;
} /* of 'findfile2' */

int main(int argc,char **argv)
{
  /* Create array of functions, uses the typedef of Pfttype in config.h */
  Pfttype scanfcn[NTYPES]=
  {
    {name_grass,fscanpft_grass},
    {name_tree,fscanpft_tree},
    {name_crop,fscanpft_crop}
  };
  Config config;         /* LPJ configuration */
  float *area;
  Coord coord;
  Coordfile coordfile;
  Intcoord intcoord;
  Coord_netcdf cdf;
  FILE *file,*frac_file=NULL;
  int i,j,n,index,cell,year,harvest_index;
  float harvest,lon,lat,frac;
  Real harvest_total;
  Landfrac *harvest_sum;
  Standtype *standtype[NSTANDTYPES];
  standtype[NATURAL]=&natural_stand;
  standtype[WETLAND]=&wetland_stand;
  standtype[SETASIDE_RF]=&setaside_rf_stand;
  standtype[SETASIDE_IR]=&setaside_ir_stand;
  standtype[SETASIDE_WETLAND]=&setaside_wetland_stand;
  standtype[AGRICULTURE]=&agriculture_stand;
  standtype[MANAGEDFOREST]=&managedforest_stand;
  standtype[GRASSLAND]=&grassland_stand;
  standtype[OTHERS_ANNUAL]=&others_annual_stand;
  standtype[OTHERS_PERENNIAL]=&others_perennial_stand;
  standtype[BIOMASS_TREE]=&biomass_tree_stand;
  standtype[BIOMASS_GRASS]=&biomass_grass_stand;
  standtype[AGRICULTURE_TREE]=&agriculture_tree_stand;
  standtype[AGRICULTURE_GRASS]=&agriculture_grass_stand;
  standtype[URBAN]=&urban_stand;
  standtype[WOODPLANTATION]=&woodplantation_stand;
  standtype[KILL]=&kill_stand;
  initconfig(&config);
  if(readconfig(&config,scanfcn,NTYPES,standtype,NSTANDTYPES,NOUT,&argc,&argv,USAGE))
  {
    fail(READ_CONFIG_ERR,TRUE,FALSE,"Cannot process configuration file");
  }
  printf("Simulation: %s\n",config.sim_name);
  if(config.soil_filename.fmt==CDF)
  {
    cdf=opencoord_netcdf(config.soil_filename.name,
                         NULL,NULL,
                         config.soil_filename.var,
                         &config.netcdf,
                         TRUE);
    if(cdf==NULL)
      return EXIT_FAILURE;
    getresolution_netcdf(cdf,&config.resolution);
    closecoord_netcdf(cdf);
  }
  else
  {
    /* get resolution from grid file */
    coordfile=opencoord(&config.coord_filename,TRUE);
    if(coordfile==NULL)
      return EXIT_FAILURE;
    getcellsizecoord(&lon,&lat,coordfile);
    closecoord(coordfile);
    config.resolution.lon=lon;
    config.resolution.lat=lat;
  }
  index=findfile2(config.outputvars,config.n_out,GRID);
  if(index==NOT_FOUND)
  {
    fputs("Error: No gridfile was written in simulation.\n",stderr);
    return EXIT_FAILURE;
  }
  if(config.outputvars[index].filename.fmt!=RAW)
  {
    fprintf(stderr,"Error: grid file '%s' not in raw format.\n",
            config.outputvars[index].filename.name);
    return EXIT_FAILURE;
  }
  file=fopen(config.outputvars[index].filename.name,"rb");
  if(file==NULL)
  {
    fprintf(stderr,"Error opening '%s': %s.\n",
            config.outputvars[index].filename.name,strerror(errno));
    return EXIT_FAILURE;
  }
  n=getfilesizep(file)/sizeof(Intcoord);
  if(n==0)
  {
    fprintf(stderr,"Error: No coordinates written in grid file '%s'.\n",
            config.outputvars[index].filename.name);
    return EXIT_FAILURE;
  }
  area=newvec(float,n);
  if(area==NULL)
  {
    printallocerr("area");
    return EXIT_FAILURE;
  }
  for(i=0;i<n;i++)
  {
    fread(&intcoord,sizeof(Intcoord),1,file);
    coord.lon=intcoord.lon*0.01;
    coord.lat=intcoord.lat*0.01;
    area[i]=cellarea(&coord,&config.resolution);
  }
  fclose(file);
  if(config.landfrac_from_file)
  {
    index=findfile2(config.outputvars,config.n_out,TERR_AREA);
    if(index!=NOT_FOUND)
    {
      if(config.outputvars[index].filename.fmt!=RAW)
      {
        fprintf(stderr,"Error: Terrestrial area file '%s' not in raw format.\n",
                config.outputvars[index].filename.name);
        return EXIT_FAILURE;
      }
      file=fopen(config.outputvars[index].filename.name,"rb");
      if(file==NULL)
      {
        fprintf(stderr,"Error opening '%s': %s.\n",
                config.outputvars[index].filename.name,strerror(errno));
        return EXIT_FAILURE;
      }
      for(i=0;i<n;i++)
      {
        fread_data(file,area+i,index);
      }
      fclose(file);
    }
  }
  harvest_index=findfile2(config.outputvars,config.n_out,PFT_HARVESTC);
  if(harvest_index==NOT_FOUND)
  {
    fputs("Error: No PFT-specific harvest file was written in simulation.\n",stderr);
    return EXIT_FAILURE;
  }
  file=fopen(config.outputvars[harvest_index].filename.name,"rb");
  if(file==NULL)
  {
    fprintf(stderr,"Error opening '%s': %s.\n",
            config.outputvars[harvest_index].filename.name,strerror(errno));
    return EXIT_FAILURE;
  }
  if(config.outputvars[harvest_index].filename.fmt!=RAW)
  {
    fprintf(stderr,"Error: Harvest file '%s' not in raw format.\n",
            config.outputvars[harvest_index].filename.name);
    return EXIT_FAILURE;
  }
  if(!config.pft_output_scaled)
  {
    index=findfile2(config.outputvars,config.n_out,CFTFRAC);
    if(index==NOT_FOUND)
    {
      fputs("Error: No CFT-specific fraction file was written in simulation.\n",stderr);
      return EXIT_FAILURE;
    }
    if(config.outputvars[index].filename.fmt!=RAW)
    {
      fprintf(stderr,"Error: Fraction file '%s' not in raw format.\n",
              config.outputvars[index].filename.name);
      return EXIT_FAILURE;
    }
    frac_file=fopen(config.outputvars[index].filename.name,"rb");
    if(frac_file==NULL)
    {
      fprintf(stderr,"Error opening '%s': %s.\n",
              config.outputvars[index].filename.name,strerror(errno));
      return EXIT_FAILURE;
    }
  }
  printf("Year");
  for(i=0;i<config.npft[CROP];i++)
    printf(",%s",config.pftpar[i+config.npft[GRASS]+config.npft[TREE]].name);
  for(i=0;i<config.nagtree;i++)
    printf(",%s",config.pftpar[i+config.npft[GRASS]+config.npft[TREE]-config.nagtree].name);
  for(i=0;i<NGRASS;i++)
    printf(",%s",grassland_names[i]);
  for(i=0;i<NBIOMASSTYPE;i++)
    printf(",%s",biomass_names[i]);
  for(i=0;i<config.nwptype;i++)
    printf(",%s",woodplantation_names[i]);
  printf(",Total\n");
  harvest_sum=newlandfrac(config.npft[CROP],config.nagtree);
  for(year=config.firstyear;year<=config.lastyear;year++)
  {
    for(i=0;i<2;i++)
    {
      for(j=0;j<config.npft[CROP];j++)
      {
        harvest_sum[i].crop[j]=0;
        for(cell=0;cell<n;cell++)
        {
          fread_data(file,&harvest,harvest_index);
          if(!config.pft_output_scaled)
          {
            fread_data(frac_file,&frac,index);
            harvest_sum[i].crop[j]+=harvest*area[cell]*frac;
          }
          else
            harvest_sum[i].crop[j]+=harvest*area[cell];
        }
      }
      harvest_sum[i].others_annual=0;
      for(cell=0;cell<n;cell++)
      {
        fread_data(file,&harvest,harvest_index);
        if(!config.pft_output_scaled)
        {
          fread_data(frac_file,&frac,index);
          harvest_sum[i].others_annual+=harvest*area[cell]*frac;
        }
        else
          harvest_sum[i].others_annual+=harvest*area[cell];
      }
      harvest_sum[i].others_perennial=0;
      for(cell=0;cell<n;cell++)
      {
        fread_data(file,&harvest,harvest_index);
        if(!config.pft_output_scaled)
        {
          fread_data(frac_file,&frac,index);
          harvest_sum[i].others_perennial+=harvest*area[cell]*frac;
        }
        else
          harvest_sum[i].others_perennial+=harvest*area[cell];
      }
      harvest_sum[i].grassland=0;
      for(cell=0;cell<n;cell++)
      {
        fread_data(file,&harvest,harvest_index);
        if(!config.pft_output_scaled)
        {
          fread_data(frac_file,&frac,index);
          harvest_sum[i].grassland+=harvest*area[cell]*frac;
        }
        else
          harvest_sum[i].grassland+=harvest*area[cell];
      }
      harvest_sum[i].biomass_grass=0;
      for(cell=0;cell<n;cell++)
      {
        fread_data(file,&harvest,harvest_index);
        if(!config.pft_output_scaled)
        {
          fread_data(frac_file,&frac,index);
          harvest_sum[i].biomass_grass+=harvest*area[cell]*frac;
        }
        else
          harvest_sum[i].biomass_grass+=harvest*area[cell];
      }
      harvest_sum[i].biomass_tree=0;
      for(cell=0;cell<n;cell++)
      {
        fread_data(file,&harvest,harvest_index);
        if(!config.pft_output_scaled)
        {
          fread_data(frac_file,&frac,index);
          harvest_sum[i].biomass_tree+=harvest*area[cell]*frac;
        }
        else
          harvest_sum[i].biomass_tree+=harvest*area[cell];
      }
      if(config.nwptype)
      {
        harvest_sum[i].woodplantation=0;
        for(cell=0;cell<n;cell++)
        {
          fread_data(file,&harvest,harvest_index);
          if(!config.pft_output_scaled)
          {
            fread_data(frac_file,&frac,index);
            harvest_sum[i].woodplantation+=harvest*area[cell]*frac;
          }
          else
            harvest_sum[i].woodplantation+=harvest*area[cell];
        }
      }
      for(j=0;j<config.nagtree;j++)
      {
        harvest_sum[i].ag_tree[j]=0;
        for(cell=0;cell<n;cell++)
        {
          fread_data(file,&harvest,harvest_index);
          if(!config.pft_output_scaled)
          {
            fread_data(frac_file,&frac,index);
            harvest_sum[i].ag_tree[j]+=harvest*area[cell]*frac;
          }
          else
            harvest_sum[i].ag_tree[j]+=harvest*area[cell];
        }
      }
    }
    harvest_total=0;
    printf("%4d",year);
    for(i=0;i<config.npft[CROP];i++)
    {
      printf(",%g",(harvest_sum[0].crop[i]+harvest_sum[1].crop[i]));
      harvest_total+=harvest_sum[0].crop[i]+harvest_sum[1].crop[i];
    }
    for(i=0;i<config.nagtree;i++)
    {
      printf(",%g",(harvest_sum[0].ag_tree[i]+harvest_sum[1].ag_tree[i]));
      harvest_total+=harvest_sum[0].ag_tree[i]+harvest_sum[1].ag_tree[i];
    }
    printf(",%g",(harvest_sum[0].others_annual+harvest_sum[1].others_annual));
    harvest_total+=harvest_sum[0].others_annual+harvest_sum[1].others_annual;
    printf(",%g",(harvest_sum[0].others_perennial+harvest_sum[1].others_perennial));
    harvest_total+=harvest_sum[0].others_perennial+harvest_sum[1].others_perennial;
    printf(",%g",(harvest_sum[0].grassland+harvest_sum[1].grassland));
    harvest_total+=harvest_sum[0].grassland+harvest_sum[1].grassland;
    printf(",%g",(harvest_sum[0].biomass_grass+harvest_sum[1].biomass_grass));
    harvest_total+=harvest_sum[0].biomass_grass+harvest_sum[1].biomass_grass;
    printf(",%g",(harvest_sum[0].biomass_tree+harvest_sum[1].biomass_tree));
    harvest_total+=harvest_sum[0].biomass_tree+harvest_sum[1].biomass_tree;
    if(config.nwptype)
    {
      harvest_total+=harvest_sum[0].woodplantation+harvest_sum[1].woodplantation;
      printf(",%g",(harvest_sum[0].woodplantation+harvest_sum[1].woodplantation));
    }
    printf(",%g\n",harvest_total);
  }
  free(area);
  freelandfrac(harvest_sum);
  fclose(file);
  if(!config.pft_output_scaled)
    fclose(frac_file);
  freeconfig(&config);
  return EXIT_SUCCESS;
} /* of 'main' */
