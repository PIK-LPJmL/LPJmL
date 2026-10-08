/**************************************************************************************/
/**                                                                                \n**/
/**                 c h e c k _ s a x t o n r a w l s . c                         \n**/
/**                                                                                \n**/
/**     Regression check against Saxton and Rawls (2006), Table 3                 \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "lpj.h"
#include "saxtonrawls.h"

#define NTEXTURE 12

static int check_rounded(const char *name,int index,Real actual,Real expected)
{
  if(round(actual)!=expected)
  {
    fprintf(stderr,"%s[%d]: got %.12g, expected %.12g after rounding\n",
            name,index,actual,expected);
    return 1;
  }
  return 0;
}

int main(void)
{
  const Real sand[NTEXTURE]={0.88,0.80,0.65,0.40,0.20,0.10,
                             0.60,0.30,0.10,0.10,0.50,0.25};
  const Real clay[NTEXTURE]={0.05,0.05,0.10,0.20,0.15,0.05,
                             0.25,0.35,0.35,0.45,0.40,0.50};
  const Real wpwp[NTEXTURE]={5,5,8,14,11,6,17,22,22,27,25,30};
  const Real wfc[NTEXTURE]={10,12,18,28,31,30,27,36,38,41,36,42};
  const Real wsat[NTEXTURE]={46,46,45,46,48,48,43,48,51,52,44,50};
  const Real Ks[NTEXTURE]={108.1,96.7,50.3,15.5,16.1,22.0,
                           11.3,4.3,5.7,3.7,1.4,1.1};
  const Real density_factor[2]={0.667,1};
  Saxtonrawls hydraulic;
  Saxtonrawls from_soc;
  Real om,om_check;
  int i,j,k,status=EXIT_SUCCESS;

  for(i=0;i<NTEXTURE;i++)
  {
    saxtonrawls(&hydraulic,sand[i],clay[i],2.5,1);
    status|=check_rounded("wpwp",i,hydraulic.wpwp*100,wpwp[i]);
    status|=check_rounded("wfc",i,hydraulic.wfc*100,wfc[i]);
    status|=check_rounded("wsat",i,hydraulic.wsat*100,wsat[i]);
    if(fabs(hydraulic.Ks-Ks[i])>0.05)
    {
      fprintf(stderr,"Ks[%d]: got %.12g, expected %.12g\n",
              i,hydraulic.Ks,Ks[i]);
      status=EXIT_FAILURE;
    }
    if(!isfinite(hydraulic.psi_sat) || hydraulic.psi_sat<=0 ||
       !isfinite(hydraulic.b) || hydraulic.b<=0 ||
       fabs(hydraulic.beta_soil-(3+2*hydraulic.b))>1e-12)
    {
      fprintf(stderr,"invalid retention parameters for texture %d\n",i);
      status=EXIT_FAILURE;
    }
  }
  for(i=0;i<NTEXTURE;i++)
    for(k=0;k<2;k++)
      for(j=0;j<=130;j+=10)
      {
        om=saxtonrawls_from_soc(&from_soc,sand[i],clay[i],j*200,200,
                                density_factor[k]);
        om_check=2*j*200/((1-from_soc.wsat)*MINERALDENS*200)*100;
        om_check=min(8,max(0,om_check));
        if(fabs(om-om_check)>1e-9 || om<0 || om>8 ||
           !(from_soc.wpwp<from_soc.wfc && from_soc.wfc<from_soc.wsat))
        {
          fprintf(stderr,"SOC conversion failed for texture %d, density %d, "
                  "factor %.3g: om %.12g, reconstructed %.12g, wsat %.12g\n",
                  i,j,density_factor[k],om,om_check,from_soc.wsat);
          status=EXIT_FAILURE;
        }
      }
  if(status==EXIT_SUCCESS)
    puts("Saxton-Rawls Table 3 regression check passed.");
  return status;
}
