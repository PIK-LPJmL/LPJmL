/**************************************************************************************/
/**                                                                                \n**/
/**              s e t u p a n n u a l _ g r i d . c                               \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"
#include "agriculture.h"

Bool setupannual_grid(Outputfile *output,  /**< Output file data */
                      Cell grid[],         /**< cell array */
                      Input *input,        /**< input data */
                      int year,            /**< simulation year (AD) */
                      int npft,            /**< number of natural PFTs */
                      int ncft,            /**< number of crop PFTs */
                      Bool intercrop,      /**< intercropping enabled (TRUE/FALSE) */
                      const Config *config /**< LPJ configuration */
                     )                     /** \return TRUE on error */
{
  Stand *stand;
  Pft *pft;
  Real norg_soil_agr,nmin_soil_agr,nveg_soil_agr,gdd;
  int cell,s,landuse_year,rc,p,popdens_year;
#ifndef COUPLED
  int wateruse_year;
#endif
#ifdef USE_TIMING
  double t;
  timing_start(t);
#endif
  if(input->landuse!=NULL)
  {
    calc_seasonality(grid,npft,ncft,config);
    if(config->withlanduse==CONST_LANDUSE || config->withlanduse == ONLY_CROPS) /* constant landuse? */
      landuse_year=config->landuse_year_const;
    else if(config->fix_landuse && year>config->fix_landuse_year)
      landuse_year=config->fix_landuse_year;
    else
      landuse_year=year;

    if(config->withlanduse==CONST_LANDUSE || config->withlanduse == ONLY_CROPS) /* constant landuse? */
      popdens_year=config->landuse_year_const;
    else if(config->fix_landuse && year>config->fix_landuse_year)
      popdens_year=config->fix_landuse_year;
    else
      popdens_year=year;


#ifndef COUPLED
    /* under constant landuse also keep wateruse at landuse_year_const */
    if(config->withlanduse==CONST_LANDUSE)
      wateruse_year=config->landuse_year_const;
    else if(config->fix_landuse && year>config->fix_landuse_year)
      wateruse_year=config->fix_landuse_year;
    else
      wateruse_year=year;
#endif
#if defined IMAGE && defined COUPLED
    if(year>=config->start_coupling)
    {
      rc=receive_image_data(grid,npft,ncft,config);
      if(iserror(rc,config))
      {
        if(isroot(*config))
        {
          fprintf(stderr,"ERROR104: Simulation stopped in receive_image_data().\n");
          fflush(stderr);
        }
      }
    }
    else
#endif
    {
      /* read landuse pattern from file */
      rc=getlanduse(input->landuse,grid,landuse_year,year,npft,ncft,config);
      if(iserror(rc,config))
      {
        if(isroot(*config))
        {
          fprintf(stderr,"ERROR104: Simulation stopped in getlanduse().\n");
          fflush(stderr);
        }
        return TRUE; /* leave time loop */
      }
    }
    if(config->reservoir)
      allocate_reservoir(grid,year,config);
#ifndef COUPLED
    if(config->wateruse)
    {
      /* read wateruse data from file */
      rc=getwateruse(input->wateruse,grid,wateruse_year,config);
      if(iserror(rc,config))
      {
        if(isroot(*config))
        {
          fprintf(stderr,"ERROR104: Simulation stopped in getwateruse().\n");
          fflush(stderr);
        }
        return TRUE; /* leave time loop */
      }
    }
#ifdef IMAGE
    if (input->wateruse_wd!= NULL && input->landuse!=NULL)
    {
      /* read wateruse data from file */
      rc=getwateruse_wd(input->wateruse_wd, grid, wateruse_year, config);
      if(iserror(rc,config))
      {
        if(isroot(*config))
        {
          fprintf(stderr, "ERROR104: Simulation stopped in getwateruse_wd().\n");
          fflush(stderr);
        }
        return TRUE; /* leave time loop */
      }
    }
#endif
#endif
  }
  if(config->ispopulation)
  {
    rc=readpopdens(input->popdens,popdens_year,grid,config);
    if(iserror(rc,config))
    {
      if(isroot(*config))
      {
        fprintf(stderr,"ERROR104: Simulation stopped in readpopdens().\n");
        fflush(stderr);
      }
      return TRUE; /* leave time loop */
    }
  }
  if(config->ishuman_ign_prob)
  {
    rc=readhuman_ign_prob(input->human_ign_prob,year,grid,config);
    if(iserror(rc,config))
    {
      if(isroot(*config))
      {
        fprintf(stderr,"ERROR104: Simulation stopped in readhuman_ign_prob().\n");
        fflush(stderr);
      }
      return TRUE; /* leave time loop */
    }
  }
  if(config->ispopulation)
  {
    rc=gethumanignition(input->human_ignition,year,grid,config);
    if(iserror(rc,config))
    {
      if(isroot(*config))
      {
        fprintf(stderr,"ERROR104: Simulation stopped in gethumanignition().\n");
        fflush(stderr);
      }
      return TRUE; /* leave time loop */
    }
  }
  if (config->prescribe_landcover != NO_LANDCOVER)
  {
    rc=readlandcover(input->landcover,grid,year,config);
    if(iserror(rc,config))
    {
      if(isroot(*config))
      {
        fprintf(stderr,"ERROR104: Simulation stopped in readlandcover().\n");
        fflush(stderr);
      }
      return TRUE; /* leave time loop */
    }
  }
  if(year>=config->outputyear)
    openoutput_yearly(output,year,config);
  for(cell=0;cell<config->ngridcell;cell++)
  {
    initoutputdata(&grid[cell].output,ANNUAL,year,config);
    grid[cell].balance.surface_storage=grid[cell].balance.adischarge=0;
    grid[cell].discharge.afin_ext=0;
    if(!grid[cell].skip)
    {
      init_annual(grid+cell,ncft,config);
      if (config->with_glaciers)
      {
        grid[cell].icefrac = geticefrac(input->icefrac, cell);
        grid[cell].is_glaciated=grid[cell].icefrac>=1-epsilon;
      }
      if (grid[cell].is_glaciated)
        check_glaciated(grid + cell,config);
      else
      {
        if(config->withlanduse)
        {
          if(grid[cell].lakefrac<1)
          {
            /* calculate landuse change */
            if(year>config->firstyear-config->nspinup || config->from_restart)
              landusechange(grid+cell,npft,ncft,intercrop,year,config);
            else if(grid[cell].ml.dam)
              landusechange_for_reservoir(grid+cell,npft,ncft,
                                          intercrop,year,config);
          }
#if defined IMAGE && defined COUPLED
          setoutput_image(grid+cell,ncft,config);
#endif
          getnsoil_agr(&norg_soil_agr,&nmin_soil_agr,&nveg_soil_agr,grid+cell);
          getoutput(&grid[cell].output,DELTA_NORG_SOIL_AGR,config)-=norg_soil_agr;
          getoutput(&grid[cell].output,DELTA_NMIN_SOIL_AGR,config)-=nmin_soil_agr;
          getoutput(&grid[cell].output,DELTA_NVEG_SOIL_AGR,config)-=nveg_soil_agr;
          foreachstand(stand,s,(grid+cell)->standlist)
            if(getlandusetype(stand)==GRASSLAND)
              getoutput(&grid[cell].output,DELTAC_MGRASS,config)-=standstocks(stand).carbon*stand->frac;
        }
      }
      grid[cell].was_glaciated=grid[cell].is_glaciated;
      gdd=getgdd(&grid[cell].climbuf,0);
      foreachstand(stand,s,(grid+cell)->standlist)
        foreachpft(pft,p,&stand->pftlist)
          pft->par->getb(pft,gdd);
      initgdd(grid[cell].gdd,npft);
    } /*gridcell skipped*/
  } /* of for(cell=...) */
#ifdef USE_TIMING
  timing_stop(SETUPANNUAL_GRID_FCN,t);
#endif
#ifdef CHECK_BALANCE
  /* Recompute storage snapshots after land use change and annual setup so that
   * the day-1 delta in updatedaily_grid is measured from the correct baseline. */
  if(config->river_routing && config->ntask==1)
  {
    Real total_surface=0, total_soil=0;
    Stand *stand;
    int s;
    for(cell=0;cell<config->ngridcell;cell++)
    {
      if(!grid[cell].skip)
      {
        foreachstand(stand,s,grid[cell].standlist)
          total_soil+=soilwater(&stand->soil)*stand->frac*grid[cell].coord.area;
      }
      total_surface+=grid[cell].discharge.dmass_lake+grid[cell].discharge.dmass_river
                    +grid[cell].discharge.dmass_gw+grid[cell].lateral_water*grid[cell].coord.area;
      if(grid[cell].ml.dam)
      {
        int k;
        total_surface+=grid[cell].ml.resdata->dmass;
        for(k=0;k<NIRRIGDAYS;k++)
          total_surface+=grid[cell].ml.resdata->dfout_irrigation_daily[k];
      }
      if(!grid[cell].skip)
      {
        foreachstand(stand,s,grid[cell].standlist)
        {
          if(stand->data!=NULL && isagriculture(stand))
          {
            Irrigation *irrig_data=stand->data;
            total_surface+=(irrig_data->irrig_stor+irrig_data->irrig_amount)*stand->frac*grid[cell].coord.area;
          }
        }
      }
    }
    grid[0].balance.daily_surface_prev=total_surface;
    grid[0].balance.daily_soil_prev=total_soil;
  }
#endif
  return FALSE;
} /* of 'setupannual_grid' */
