#include "lpj.h"
#include "crop.h"
#include "unity.h"
#include "daily_littersom.h"
#include "soil_status.h"
#include "freelitter.h"
#include "temp_response.h"

Param param;
static Bool reject_trials;
static int coarse_steps,fine_steps;

void fail(int code,Bool fatal,Bool mpi,const char *format,...)
{
  TEST_FAIL_MESSAGE("Unexpected model failure");
}

/* Controlled trial fluxes isolate rejection accounting in daily_littersom.
 * The production soil checkpoint is used for both save and restore. */
Stocks littersom(Stand *stand,const Real temperatures[NSOILLAYER],Real cellfrac,
                 Real *emission,Real airtemp,Real pch4,Real *runoff,Real *water,
                 Real *sink,int npft,int ncft,const Config *config,
                 const Real *q10,const Real *wfps,const Real *temp,
                 Real *bch4,Real *bo2,Real leaves,Real *subwood,Real *topwood,
                 int timesteps)
{
  Real flux=1.0/timesteps;
  if(timesteps==7)
  {
    coarse_steps++;
    if(reject_trials) stand->soil.O2[0]*=2;
  }
  else
    fine_steps++;
  stand->cell->output.data[0]+=flux;
  stand->cell->balance.aCH4_oxid+=flux;
  if(stand->type->landusetype==AGRICULTURE)
  {
    Pftcrop *crop=stand->pftlist.pft[0].data;
    crop->sh->c_emissum+=flux;
    crop->sh->n2o_nitsum+=flux;
  }
  *emission=*runoff=*water=*sink=flux;
  return (Stocks){flux,flux};
}

Real plant_gas_transport(Stand *stand,Real ch4,Real o2,Real kch4,Real ko2,
                         const Config *config)
{
  return 0;
}

Stocks littersom_nomethane(Stand *stand,const Real temperatures[NSOILLAYER],
                           Real cellfrac,int npft,int ncft,const Config *config)
{
  return (Stocks){0,0};
}

static void check_trial_accounting(Bool agriculture,Bool reject)
{
  Stand stand={0};
  Cell cell={0};
  Standtype type={0};
  Soilpar soilpar={0};
  Config config={0};
  Pftpar pftpar={0};
  Pft pft={0};
  Pftcrop crop={0};
  Separate_harvests harvest={0};
  Stocks litter={0};
  Real output=10,temperatures[NSOILLAYER]={0};
  Real emission,runoff,water,sink,rice;
  memset(&param,0,sizeof(param));
  param.temp_response=46.02;
  config.with_methane=TRUE;
  config.totalsize=1;
  config.pftpar=&pftpar;
  pftpar.k_litter10.q10_wood=1;
  stand.cell=&cell;
  stand.type=&type;
  stand.soil.par=&soilpar;
  stand.soil.decomp_litter_pft=&litter;
  type.landusetype=agriculture ? AGRICULTURE : NATURAL;
  stand.pftlist.n=agriculture ? 1 : 0;
  stand.pftlist.pft=&pft;
  pft.data=&crop;
  crop.sh=&harvest;
  harvest.c_emissum=30;
  harvest.n2o_nitsum=40;
  cell.output.data=&output;
  cell.balance.aCH4_oxid=20;
  soilpar.n_nit=soilpar.m_nit=soilpar.z_nit=soilpar.d_nit=1;
  for(int l=0;l<LASTLAYER;l++)
  {
    stand.soil.O2[l]=stand.soil.CH4[l]=1;
    stand.soil.wsats[l]=stand.soil.whcs[l]=1;
    stand.soil.w[l]=0.5;
  }
  reject_trials=reject;
  coarse_steps=fine_steps=0;
  Stocks result=daily_littersom(&stand,temperatures,1,&emission,10,1.8,
                                &runoff,&water,&sink,&rice,1,0,&config);
  TEST_ASSERT_EQUAL_INT(7,coarse_steps);
  TEST_ASSERT_EQUAL_INT(reject ? 42 : 0,fine_steps);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,11,output);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,21,cell.balance.aCH4_oxid);
  if(agriculture)
  {
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,31,harvest.c_emissum);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,41,harvest.n2o_nitsum);
  }
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,result.carbon);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,result.nitrogen);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,emission);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,runoff);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,water);
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,1,sink);
  TEST_ASSERT_EQUAL_INT(1,stand.soil.count);
}

void test_natural_accepted_trials_preserve_accounting(void)
{
  check_trial_accounting(FALSE,FALSE);
}
void test_natural_rejected_trials_preserve_accounting(void)
{
  check_trial_accounting(FALSE,TRUE);
}
void test_crop_accepted_trials_preserve_accounting(void)
{
  check_trial_accounting(TRUE,FALSE);
}
void test_crop_rejected_trials_preserve_accounting(void)
{
  check_trial_accounting(TRUE,TRUE);
}
