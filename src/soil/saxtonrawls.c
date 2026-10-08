/**************************************************************************************/
/**                                                                                \n**/
/**                 s a x t o n r a w l s . c                                      \n**/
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
#include "saxtonrawls.h"

#define KPA_TO_MM 101.9716212978
#define LOG_TENSION_RATIO 3.81671282562382 /* log(1500)-log(33) */
#define MIN_SAT_FC_DIFFERENCE 0.005       /* 0.5 volume percent */
#define MAX_ORGANIC_MATTER 8.0            /* valid regression range (percent) */
#define SAXTONRAWLS_MAXITER 100
#define SAXTONRAWLS_TOL 1e-10

void saxtonrawls(Saxtonrawls *hydraulic,
                 Real sand,               /**< sand mass fraction (0..1) */
                 Real clay,               /**< clay mass fraction (0..1) */
                 Real organic_matter,     /**< organic matter mass percent */
                 Real density_factor      /**< bulk-density adjustment factor */
                )
{
  Real theta1500t,theta33t,theta_s33t;
  Real theta1500,theta33,theta_s33,theta_sat;
  Real theta_sat_df,theta33_df;
  Real lambda,A;

  theta1500t=-0.024*sand+0.487*clay+0.006*organic_matter+
             0.005*sand*organic_matter-0.013*clay*organic_matter+
             0.068*sand*clay+0.031;
  theta1500=theta1500t+(0.14*theta1500t-0.02);

  theta33t=-0.251*sand+0.195*clay+0.011*organic_matter+
           0.006*sand*organic_matter-0.027*clay*organic_matter+
           0.452*sand*clay+0.299;
  theta33=theta33t+1.283*theta33t*theta33t-0.374*theta33t-0.015;

  theta_s33t=0.278*sand+0.034*clay+0.022*organic_matter-
             0.018*sand*organic_matter-0.027*clay*organic_matter-
             0.584*sand*clay+0.078;
  theta_s33=theta_s33t+(0.636*theta_s33t-0.107);
  theta_sat=theta33+theta_s33-0.097*sand+0.043;

  /* Saxton and Rawls (2006), density-adjustment equations 6-10. */
  theta_sat_df=1-(1-theta_sat)*density_factor;
  theta33_df=theta33-0.2*(theta_sat-theta_sat_df);
  if(theta_sat_df-theta33_df<MIN_SAT_FC_DIFFERENCE)
    theta33_df=theta_sat_df-MIN_SAT_FC_DIFFERENCE;

  hydraulic->b=LOG_TENSION_RATIO/(log(theta33)-log(theta1500));
  lambda=1/hydraulic->b;
  hydraulic->wpwp=theta1500;
  hydraulic->wfc=theta33_df;
  hydraulic->wsat=theta_sat_df;
  hydraulic->Ks=1930*pow(theta_sat_df-theta33_df,3-lambda);

  /* LPJmL uses a Campbell curve. Equations 11, 14 and 15 give its parameters. */
  A=exp(log(33)+hydraulic->b*log(theta33_df));
  hydraulic->psi_sat=A*pow(theta_sat_df,-hydraulic->b)*KPA_TO_MM;
  hydraulic->beta_soil=3+2/lambda; /* Saxton and Rawls equation 17 */
  hydraulic->bulkdens=(1-theta_sat_df)*MINERALDENS;
}

Real saxtonrawls_from_soc(Saxtonrawls *hydraulic,
                          Real sand,
                          Real clay,
                          Real soil_carbon,    /**< soil carbon (g C m-2) */
                          Real soil_depth,     /**< layer thickness (mm) */
                          Real density_factor
                         )
{
  Real organic_matter,organic_matter_from_carbon;
  Real lower=0,upper=MAX_ORGANIC_MATTER;
  int iter;

  if(soil_carbon<=0)
  {
    saxtonrawls(hydraulic,sand,clay,0,density_factor);
    return 0;
  }

  saxtonrawls(hydraulic,sand,clay,upper,density_factor);
  organic_matter_from_carbon=2*soil_carbon/
      ((1-hydraulic->wsat)*MINERALDENS*soil_depth)*100;
  if(organic_matter_from_carbon>=MAX_ORGANIC_MATTER)
    return MAX_ORGANIC_MATTER;

  for(iter=0;iter<SAXTONRAWLS_MAXITER;iter++)
  {
    organic_matter=0.5*(lower+upper);
    saxtonrawls(hydraulic,sand,clay,organic_matter,density_factor);
    organic_matter_from_carbon=2*soil_carbon/
        ((1-hydraulic->wsat)*MINERALDENS*soil_depth)*100;
    if(fabs(organic_matter_from_carbon-organic_matter)<SAXTONRAWLS_TOL)
      break;
    if(organic_matter_from_carbon>organic_matter)
      lower=organic_matter;
    else
      upper=organic_matter;
  }
  saxtonrawls(hydraulic,sand,clay,organic_matter,density_factor);
  return organic_matter;
}

/* Reference: Saxton and Rawls (2006): Soil Water Characteristic Estimates by
 * Texture and Organic Matter for Hydrologic Solutions, SSSAJ 70:1569-1578. */
