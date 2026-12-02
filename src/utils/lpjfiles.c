/**************************************************************************************/
/**                                                                                \n**/
/**                 l  p  j  f  i  l  e  s  .  c                                   \n**/
/**                                                                                \n**/
/**     Program prints LPJML input/output files                                    \n**/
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

#define USAGE "Usage: %s [-h] [-v] [-noinput] [-nooutput] [-outpath dir] [-inpath dir] [-restartpath dir]\n"\
              "       [-nopp] [-pp cmd] [-check_json_read] [-check_json_read_ignore list]\n"\
              "       [-check_json_read_only list] [[-Dmacro[=value]] [-Idir] ...] filename\n"
#define LPJ_USAGE USAGE "\nTry \"%s --help\" for more information.\n"

int main(int argc,char **argv)
{
  /* Create array of functions, uses the typedef of (*Fscanpftparfcn) in pft.h */
  Pfttype scanfcn[NTYPES]=
  {
    {name_grass,fscanpft_grass},
    {name_tree,fscanpft_tree},
    {name_crop,fscanpft_crop}
  };
  Standtype *standtype[NSTANDTYPES];
  Config config;         /* LPJ configuration */
  int rc;                /* return code of program */
  const char *progname;
  int argc_save,iarg;
  char **argv_save;
  Bool input;
  Bool output;
  FILE *file;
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
  standtype[WOODPLANTATION]=&woodplantation_stand;
  standtype[URBAN]=&urban_stand;
  standtype[KILL]=&kill_stand;
  initconfig(&config);
  progname=strippath(argv[0]);
  if(argc>1)
  {
    if(!strcmp(argv[1],"-h") || !strcmp(argv[1],"--help"))
    {
      file=popen("more","w");
      if(file==NULL)
        file=stdout;
      fputs("     ",file);
      rc=fprintf(file,"%s (" __DATE__ ") Help",
              progname);
      fputs("\n     ",file);
      frepeatch(file,'=',rc);
      fprintf(file,"\n\nPrint input/output files of LPJmL version %s\n\n",getversion());
      fprintf(file,USAGE,progname);
      fprintf(file,"\nArguments:\n"
             "-h,--help        print this help text\n"
             "-v,--version     print LPJmL version\n"
             "-noinput         do not list input data files\n"
             "-nooutput        do not list output files\n"
             "-nopp            disable preprocessing\n"
             "-pp cmd          set preprocessor program. Default is '" cpp_cmd "'\n"
             "-outpath dir     directory appended to output filenames\n"
             "-inpath dir      directory appended to input filenames\n"
             "-restartpath dir directory appended to restart filename\n"
             "-Dmacro[=value]  define macro for preprocessor of configuration file\n"
             "-Idir            directory to search for include files\n"
             "filename         configuration filename\n\n"
             "(C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file\n");
      if(file!=stdout)
        pclose(file);
      return EXIT_SUCCESS;
    }
    else if(!strcmp(argv[1],"-v") || !strcmp(argv[1],"--version"))
    {
      puts(getversion());
      return EXIT_SUCCESS;
    }
  }
  input=output=TRUE; /* no input files listed */
  for(iarg=1;iarg<argc;iarg++)
  {
    if(argv[iarg][0]=='-')
    {
      if(!strcmp(argv[iarg],"-noinput"))
        input=FALSE;
      else if(!strcmp(argv[iarg],"-nooutput"))
        output=FALSE;
      else
        break;
    }
    else
     break;
  }
  argc-=iarg-1;
  argv+=iarg-1;
  argc_save=argc;
  argv_save=argv;
  if(readconfig(&config,scanfcn,NTYPES,standtype,NSTANDTYPES,NOUT,&argc,&argv,LPJ_USAGE))
  {
    fail(READ_CONFIG_ERR,TRUE,FALSE,"Cannot process configuration file");
  }
  else
  {
    printincludes(config.filename,argc_save,argv_save);
    printfiles(input,output,&config);
  }
  freeconfig(&config);
  return EXIT_SUCCESS;
} /* of 'main' */
