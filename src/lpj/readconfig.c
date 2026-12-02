/**************************************************************************************/
/**                                                                                \n**/
/**                   r  e  a  d  c  o  n  f  i  g  .  c                           \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function reads LPJ configuration file                                      \n**/
/**     Input is prepocessed by cpp                                                \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

Bool readconfig(Config *config,        /**< LPJ configuration */
                Pfttype scanfcn[],     /**< array of PFT-specific scan
                                             functions */
                int ntypes,            /**< Number of PFT classes */
                Standtype **standtypes,/**< array of stand types */
                int nstand,            /**< number of stand types */
                int nout,              /**< Maximum number of output files */
                int *argc,             /**< pointer to the number of arguments */
                char ***argv,          /**< pointer to the argument vector */
                const char *usage      /**< usage information or NULL */
               )                       /** \return TRUE on error */
{
  FILE *file;
  LPJfile *lpjfile;
  const char *s;
  Verbosity verbosity;
  Bool check_unread;
  char *sim_id[]={"lpj","lpjml","lpjml_image","lpjml_fms"};
  config->arglist=catstrvec(*argv,*argc); /* store command line in arglist */
  config->coupled_model=NULL;
  config->route=NULL;
  config->irrig_neighbour=NULL;
  config->irrig_back=NULL;
  config->irrig_res=NULL;
  config->irrig_res_back=NULL;
  file=openconfig(config,argc,argv,usage);
  if(file==NULL)
    return TRUE;
  verbosity=(isroot(*config)) ? config->scan_verbose : NO_ERR;
  check_unread=config->check_json_read && isroot(*config);
  lpjfile=parse_json(file,check_unread,config->json_read_filter,verbosity);
  if(config->nopp)
    fclose(file);
  else
    pclose(file);
  if(lpjfile==NULL)
    return TRUE;
  s=fscanstring(lpjfile,NULL,"sim_name",verbosity);
  if(s==NULL)
  {
    if(verbosity)
      fputs("ERROR121: Cannot read simulation name.\n",stderr);
    closeconfig(lpjfile);
    return TRUE;
  }
  config->sim_name=strdup(s);
  if(config->sim_name==NULL)
  {
    printallocerr("sim_name");
    closeconfig(lpjfile);
    return TRUE;
  }
  if(iskeydefined(lpjfile,"version"))
  {
    s=fscanstring(lpjfile,NULL,"version",verbosity);
    if(s==NULL)
    {
      if(verbosity)
        fputs("ERROR121: Cannot read version.\n",stderr);
      closeconfig(lpjfile);
      return TRUE;
    }
    if(strncmp(s,getversion(),strlen(s)))
    {
      if(verbosity)
        fprintf(stderr,"WARNING025: LPJ version '%s' does not match '%s'.\n",s,getversion());
      if(config->pedantic)
      {
        closeconfig(lpjfile);
        return TRUE;
      }
    }
  }
  /* Read LPJ configuration */
  config->sim_id=LPJML;
  if(fscankeywords(lpjfile,&config->sim_id,"sim_id",sim_id,4,TRUE,verbosity))
  {
    closeconfig(lpjfile);
    return TRUE;
  }
#if defined IMAGE && defined COUPLED
  if(config->sim_id!=LPJML && config->sim_id!=LPJ && config->sim_id!=LPJML_IMAGE)
  {
    if(verbosity)
      fprintf(stderr,"ERROR123: Invalid simulation type, must be \"lpjml\" or \"lpj\" or \"lpjml_image\".\n");
    closeconfig(lpjfile);
    return TRUE;
  }
#else
  if(config->sim_id==LPJML_IMAGE)
  {
    if(verbosity)
      fputs("ERROR219: LPJmL has to be compiled with '-DIMAGE -DCOUPLED' for simulation type \"lpjml_image\".\n",stderr);
    closeconfig(lpjfile);
    return TRUE;
  }
#endif
  if(fscanconfig(config,lpjfile,scanfcn,ntypes,standtypes,nstand,nout))
  {
    closeconfig(lpjfile);
    return TRUE;
  }
  if(check_unread)
    json_report_unread(lpjfile);
  closeconfig(lpjfile);
  return FALSE;
} /* of 'readconfig' */
