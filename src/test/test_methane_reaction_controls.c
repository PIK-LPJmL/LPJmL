/* Exercise the complete production littersom routine with diffusion isolated. */
#include "lpj.h"
#include "unity.h"
#include "littersom.h"
#include "getrootdist.h"
#include "temp_response.h"
#include "soilstocks.h"
#include "litterstocks.h"
#include "soilmethane.h"
#include "soilwater.h"
#include <stdarg.h>

Param param;
Real soildepth[NSOILLAYER]={200,300,500,1000,1000,10000};
Real layerbound[NSOILLAYER]={200,500,1000,2000,3000,13000};
Real midlayer[NSOILLAYER]={100,350,750,1500,2500,8000};
static int diffusion_calls;

void fail(int code,Bool stop,Bool flush,const char *format,...)
{
  va_list args;
  (void)stop;
  (void)flush;
  fprintf(stderr,"Model check failed (%d): ",code);
  va_start(args,format);
  vfprintf(stderr,format,args);
  va_end(args);
  TEST_FAIL_MESSAGE("Production balance check failed");
}

char *sprintcoord(String text,const Coord *coord)
{
  (void)coord;
  strcpy(text,"test cell");
  return text;
}

/* No gas exchange in reaction tests; count calls to check the retained thaw gate. */
void gasdiffusion(Soil *soil,Real airtemp,Real pch4,Real *emission,
                  Real *runoff,Real *sink,const Real *bCH4,const Real *bO2,
                  int timesteps)
{
  (void)soil;
  (void)airtemp;
  (void)pch4;
  (void)runoff;
  (void)bCH4;
  (void)bO2;
  (void)timesteps;
  *emission=*sink=0;
  diffusion_calls++;
}

enum { OXIDATION,SOM,LITTER };
enum { ACTIVE,NO_TEMP,NO_OXYGEN,NO_CH4,WRONG_TABLE,HIGH_OXYGEN };

static Real run_case(int process,int control,int layer,Real frozen_fraction,
                     Real maxthaw)
{
  Stand stand={0};
  Cell cell={0};
  Config config={0};
  Standtype type={0};
  Soilpar soilpar={0};
  Pftpar pftpar={0};
  Litteritem item={0};
  Stocks litter_decomp={0};
  Poolpar shifts[LASTLAYER]={{0}};
  Real fractions[LASTLAYER]={0};
  Real output[NOUT*NSOILLAYER]={0};
  Real gtemp[NSOILLAYER]={0},q10[NSOILLAYER],factors[NSOILLAYER]={0};
  Real bunsen[NSOILLAYER]={0},wood[1]={0};
  Real emission,runoff,water,sink;
  Stocks start,end,respiration;
  Real start_water,start_ch4;
  int l,i;
  Soil *soil=&stand.soil;

  memset(&param,0,sizeof(param));
  param.k_soil10.fast=1e-4;
  param.k_litter10=1e-4;
  param.temp_response=46.02;
  param.error_limit.stocks_fcn.carbon=1e-8;
  param.error_limit.stocks_fcn.nitrogen=1e-8;
  param.error_limit.w_fcn=1e-8;
  config.fail_on_balance=TRUE;
  for(i=0;i<NOUT;i++) config.outputmap[i]=i*NSOILLAYER;
  cell.output.data=output;
  type.landusetype=NATURAL;
  type.name="test natural";
  stand.type=&type;
  stand.cell=&cell;
  stand.frac=0.4;
  soilpar.cn_ratio=10;
  soilpar.name="test soil";
  soil->par=&soilpar;
  soil->wtable=process==LITTER ? 0 : 3000;
  soil->mean_maxthaw=3000;
  soil->maxthaw_depth=maxthaw;
  soil->decomp_litter_pft=&litter_decomp;
  foreachsoillayer(l)
  {
    q10[l]=1;
    soil->wsat[l]=0.45;
    soil->wsats[l]=0.45*soildepth[l];
    soil->whcs[l]=0.2*soildepth[l];
    soil->wpwps[l]=0.05*soildepth[l];
    soil->w[l]=0.5;
    soil->freeze_depth[l]=frozen_fraction*soildepth[l];
  }
  forrootsoillayer(l)
  {
    shifts[l].fast=1;
    soil->c_shift[l]=&shifts[l];
    fractions[l]=l==layer ? 1 : 0;
    soil->socfraction[l]=&fractions[l];
  }
  gtemp[layer]=control==NO_TEMP ? 0 : 0.1;
  if(process==OXIDATION)
  {
    soil->O2[layer]=control==NO_OXYGEN ? 0 : 1;
    soil->CH4[layer]=control==NO_CH4 ? 0 : 1;
    if(control==WRONG_TABLE) soil->wtable=layerbound[layer]-1;
  }
  else if(process==SOM)
  {
    soil->pool[layer].fast.carbon=100;
    soil->pool[layer].fast.nitrogen=10;
    if(control==HIGH_OXYGEN) soil->O2[layer]=1;
  }
  else
  {
    soil->litter.n=1;
    soil->litter.item=&item;
    item.pft=&pftpar;
    item.bg.carbon=100;
    item.bg.nitrogen=10;
    if(control==WRONG_TABLE) soil->wtable=3000;
    if(control==HIGH_OXYGEN) soil->O2[layer]=1;
  }
  start=soilstocks(soil);
  start_ch4=soilmethane(soil);
  start_water=soilwater(soil);
  respiration=littersom(&stand,gtemp,1,&emission,0,0,&runoff,&water,&sink,
                        1,0,&config,q10,factors,factors,bunsen,bunsen,0,
                        wood,wood,7);
  end=soilstocks(soil);
  TEST_ASSERT_TRUE(fabs(start.carbon+start_ch4*WC/WCH4-end.carbon-
              soilmethane(soil)*WC/WCH4-respiration.carbon)<1e-8);
  TEST_ASSERT_TRUE(fabs(start.nitrogen-end.nitrogen-respiration.nitrogen)<1e-8);
  TEST_ASSERT_TRUE(fabs(soilwater(soil)-start_water-water+runoff)<1e-8);
  TEST_ASSERT_TRUE(fabs(cell.balance.aCH4_oxid-
              output[config.outputmap[CH4_OXIDATION]])<1e-15);
  return output[config.outputmap[process==OXIDATION ? CH4_OXIDATION : METHANOGENESIS]];
}

void test_methane_reactions_retain_process_controls_without_column_freeze_gates(void)
{
  int l,process,control,f,cases=0;
  Real baseline,value;
  const Real frozen[]={0,0.5,1};
  forrootsoillayer(l)
    for(process=OXIDATION;process<=LITTER;process++)
      for(control=ACTIVE;control<=HIGH_OXYGEN;control++)
      {
        if(process==OXIDATION && control==HIGH_OXYGEN) continue;
        if(process!=OXIDATION && (control==NO_OXYGEN || control==NO_CH4)) continue;
        if(process==SOM && control==WRONG_TABLE) continue;
        baseline=run_case(process,control,l,0,0);
        if(control==ACTIVE || control==HIGH_OXYGEN) TEST_ASSERT_TRUE(baseline>0);
        else TEST_ASSERT_TRUE(baseline==0);
        if(control==HIGH_OXYGEN)
          TEST_ASSERT_TRUE(baseline<run_case(process,ACTIVE,l,0,0));
        for(f=0;f<3;f++)
        {
          value=run_case(process,control,l,frozen[f],0);
          TEST_ASSERT_TRUE(value==baseline);
          cases++;
        }
      }
  TEST_ASSERT_TRUE(diffusion_calls==0);
  (void)run_case(SOM,ACTIVE,0,1,1);
  TEST_ASSERT_TRUE(diffusion_calls==1);
  printf("%d reaction cases passed; C/N/water balances and retained controls passed.\n",cases);
}
