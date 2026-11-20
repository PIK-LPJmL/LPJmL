/**************************************************************************************/
/**                                                                                \n**/
/**                s  o  i  l  w  a  t  e  r   .  c                                \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function computes total water in soil                                      \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

Real soilwater(const Soil *soil /**< pointer to soil data */
              )                 /** \return soil water (mm) */
{
  Real totw;
  int l;
  totw=soil->snowpack+soil->litter.agtop_moist;
  foreachsoillayer(l)
    totw+=soil->w[l]*soil->whcs[l]+soil->ice_depth[l]+soil->w_fw[l]+soil->ice_fw[l]+soil->wpwps[l];
  totw+=soil->rw_buffer+soil->wa+soil->pond_water;
  return totw;
} /* of 'soilwater' */

Real rootwater(const Soil *soil /**< pointer to soil data */
              )                 /** \return root water (mm) */
{
  Real totw=0;
  int l;
  forrootsoillayer(l)
    totw+=soil->w[l]*soil->whcs[l]+soil->ice_depth[l]+soil->w_fw[l]+soil->ice_fw[l]+soil->wpwps[l];
  return totw;
} /* of 'rootwater' */

Real satwater(const Soil *soil /**< pointer to soil data */
             )                 /** \return soil water (mm) */
{
  Real totw=0;
  int l;
  forrootsoillayer(l)
    totw+=soil->wsats[l];
  return totw;
} /* of 'satwater' */

void pond_add(Soil *soil,        /**< pointer to soil data */
              Real water,        /**< water input (mm) */
              Real green,        /**< green water input (mm) */
              Real vol_enthalpy  /**< volumetric enthalpy (J/m3) */
             )
{
  soil->pond_water+=water;
  soil->pond_green+=max(0.0,min(water,green));
  soil->pond_energy+=water/1000*vol_enthalpy;
}

Pondflux pond_take(Soil *soil,  /**< pointer to soil data */
                   Real amount, /**< water withdrawal (mm) */
                   Bool solutes /**< withdraw dissolved nitrogen */
                  )             /** \return removed pond flux per stand area */
{
  Pondflux flux={0,0,0,0,0};
  Real fraction;
  if(soil->pond_water<=0)
    return flux;
  flux.water=max(0.0,min(amount,soil->pond_water));
  fraction=flux.water/soil->pond_water;
  flux.green=soil->pond_green*fraction;
  flux.energy=soil->pond_energy*fraction;
  if(solutes)
  {
    flux.no3=soil->pond_no3*fraction;
    flux.nh4=soil->pond_nh4*fraction;
  }
  soil->pond_water-=flux.water;
  soil->pond_green-=flux.green;
  soil->pond_energy-=flux.energy;
  soil->pond_no3-=flux.no3;
  soil->pond_nh4-=flux.nh4;
  if(soil->pond_water==0)
  {
    soil->pond_green=soil->pond_energy=0;
    /* Deposit solutes if evaporation dries the pond completely. */
    soil->NO3[0]+=soil->pond_no3;
    soil->NH4[0]+=soil->pond_nh4;
    soil->pond_no3=soil->pond_nh4=0;
  }
  return flux;
}

Real pond_runoff(Stand *stand,        /**< pointer to stand data */
                 Real amount,         /**< requested runoff (mm) */
                 const Config *config /**< pointer to configuration */
                )                     /** \return pond runoff (mm) */
{
  Pondflux flux=pond_take(&stand->soil,amount,TRUE);
  if(stand->soil.wtable<0)
    stand->soil.wtable=-stand->soil.pond_water;
  getoutput(&stand->cell->output,RUNOFF_SURF,config)+=flux.water*stand->frac;
  getoutput(&stand->cell->output,RETURN_FLOW_B,config)+=(flux.water-flux.green)*stand->frac;
  stand->cell->balance.n_outflux+=(flux.no3+flux.nh4)*stand->frac;
  getoutput(&stand->cell->output,LEACHING,config)+=(flux.no3+flux.nh4)*stand->frac;
  return flux.water;
}

Real lateral_capacity(const Soil *soil /**< pointer to soil data */
                     )                 /** \return lateral water capacity (mm) */
{
  Real cap=0;
  int l;
  forrootsoillayer(l)
    cap+=max(0.0,soil->wsats[l]-(soil->w[l]*soil->whcs[l]+soil->ice_depth[l]+soil->w_fw[l]+soil->ice_fw[l]+soil->wpwps[l]));
  return cap+max(0.0,LATERAL_FLOOD_MAX+min(0.0,soil->wtable));
} /* of 'lateral_capacity' */
