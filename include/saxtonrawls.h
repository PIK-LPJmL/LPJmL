/**************************************************************************************/
/**                                                                                \n**/
/**                 s a x t o n r a w l s . h                                      \n**/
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

#ifndef SAXTONRAWLS_H
#define SAXTONRAWLS_H

#include "types.h"

typedef struct
{
  Real wpwp;       /**< water content at 1500 kPa (volume fraction) */
  Real wfc;        /**< water content at 33 kPa (volume fraction) */
  Real wsat;       /**< saturated water content (volume fraction) */
  Real Ks;         /**< saturated hydraulic conductivity (mm h-1) */
  Real psi_sat;    /**< Campbell suction at saturation (mm) */
  Real b;          /**< Campbell retention exponent */
  Real beta_soil;  /**< exponent in the unsaturated conductivity equation */
  Real bulkdens;   /**< dry bulk density (kg m-3) */
} Saxtonrawls;

extern void saxtonrawls(Saxtonrawls *,Real,Real,Real,Real);
extern Real saxtonrawls_from_soc(Saxtonrawls *,Real,Real,Real,Real,Real);

#endif
