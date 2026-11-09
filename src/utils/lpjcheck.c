/**************************************************************************************/
/**                                                                                \n**/
/**                 l  p  j  c  h  e  c  k  .  c                                   \n**/
/**                                                                                \n**/
/**     Program checks syntax of LPJ configuration files and tests on              \n**/
/**     existence of input files and output directories.                           \n**/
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

#define USAGE "\nUsage: %s [-h] [-v] [-q] [-nocheck] [-ofiles] [-param] [-vv]\n"\
              "       [-couple hostname[:port]] [-pedantic] [-check_json_read]\n"\
              "       [-check_json_read_ignore list] [-check_json_read_only list]\n"\
              "       [-outpath dir] [-inpath dir] [-restartpath dir]\n"\
              "       [-nopp] [-pp cmd] [[-Dmacro[=value]] [-Idir] ...] filename\n"
#define LPJ_USAGE USAGE  "\nTry \"%s --help\" for more information.\n"

int main(int argc,char **argv)
{
  /* Create array of functions, uses the typedef of Pfttype in config.h */
  Pfttype scanfcn[NTYPES]=
  {
    {name_grass,fscanpft_grass},
    {name_tree,fscanpft_tree},
    {name_crop,fscanpft_crop}
  };
  Standtype *standtype[NSTANDTYPES];
  Config config;         /* LPJ configuration */
  int rc=0;              /* return code of program */
  Bool isout,check;
  const char *progname;
  const char *title[4];
  String line,line2;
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
  isout=check=TRUE;
  progname=strippath(argv[0]);
  if(argc>1)
  {
    if(!strcmp(argv[1],"-q") || !strcmp(argv[1],"--quiet")) /* checks for '-q' flag */
    {
      argc--; /* adjust command line options */
      argv++;
      isout=FALSE; /* no output */
    }
    else if(!strcmp(argv[1],"-v") || !strcmp(argv[1],"--version"))
    {
      puts(getversion());
      return EXIT_SUCCESS;
    }
    else if(!strcmp(argv[1],"-h") || !strcmp(argv[1],"--help"))
    {
      file=popen("more","w");
      if(file==NULL)
        file=stdout;
      fprintf(file,"     ");
      rc=fprintf(file,"%s (" __DATE__ ") Help",
              progname);
      fprintf(file,"\n     ");
      frepeatch(file,'=',rc);
      fprintf(file,"\n\nCheck syntax of LPJmL version %s configuration (*.cjson) files\n",getversion());
      fprintf(file,USAGE,progname);
      fprintf(file,"\nArguments:\n"
             "-h,--help           print this help text\n"
             "-v,--version        print LPJmL version\n"
             "-q,--quiet          print error messsages only\n"
             "-vv                 verbosely print the actual values during reading of the\n"
             "                    configuration files\n"
             "-pedantic           stops on warnings\n"
              "-check_json_read    print variables defined in configuration file but never read\n"
              "-check_json_read_ignore list\n"
              "                    do not print never-read variables below these config paths\n"
              "-check_json_read_only list\n"
              "                    print only never-read variables below these config paths\n"
             "-ofiles             list only all available output variables\n"
             "-param              print LPJ parameter\n"
             "-nopp               disable preprocessing\n"
             "-pp cmd             set preprocessor program. Default is '" cpp_cmd "'\n"
             "-couple host[:port] set host and port where coupled model is running\n"
             "-outpath dir        directory appended to output filenames\n"
             "-inpath dir         directory appended to input filenames\n"
             "-restartpath dir    directory appended to restart filename\n"
             "-Dmacro[=value]     define macro for preprocessor of configuration file\n"
             "-Idir               directory to search for include files\n"
             "filename            configuration filename\n\n"
             "(C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file\n");
      if(file!=stdout)
        pclose(file);
      return EXIT_SUCCESS;
    }
  }
  if(argc>1 && !strcmp(argv[1],"-nocheck"))
  {
    argc--; /* adjust command line options */
    argv++;
    check=FALSE; /* no checking */
  }
  if(isout)
  {
    snprintf(line,78-10,
             "%s (" __DATE__ ")",progname);
    snprintf(line2,78-10,"Checking configuration file for LPJmL version %s",getversion());
    title[0]=line;
    title[1]=line2;
    title[2]="(C) Potsdam Institute for Climate Impact Research (PIK),";
    title[3]="see COPYRIGHT file";
    banner(title,4,78);
  }

  if(readconfig(&config,scanfcn,NTYPES,standtype,NSTANDTYPES,NOUT,&argc,&argv,LPJ_USAGE))
  {
    fail(READ_CONFIG_ERR,TRUE,FALSE,"Cannot process configuration file");
  }
  else
  {
    if(argc)
      fputs("WARNING018: Arguments listed after configuration filename, will be ignored.\n",stderr);
    if(config.ofiles)
    {
      fprintoutputvar(stdout,config.outnames,NOUT,config.npft[GRASS]+config.npft[TREE],config.npft[CROP],&config);
      freeconfig(&config);
      return EXIT_SUCCESS;
    }

    if(isout)
    {
      /* print LPJ configuration on stdout if '-q' option is not set */
      printconfig(config.npft[GRASS]+config.npft[TREE],
                  config.npft[CROP],&config);
    }
    if(config.nall>0 && config.n_out)
    {
      config.nall=config.total=config.ngridcell;
      printf("Estimated disk usage for output: ");
      printintf((int)(outputfilesize(&config)/(1024*1024)));
      printf(" MByte\n");
    }
    if(check)
      rc=(filesexist(&config,isout)) ? EXIT_FAILURE : EXIT_SUCCESS;
    else
      rc=EXIT_SUCCESS;
  }
  freeconfig(&config);
  return rc;
} /* of 'main' */
