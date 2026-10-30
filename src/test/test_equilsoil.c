#include "lpj.h"
#include "unity.h"
#include "equilsoil.h"
#include <float.h>

Param param;
Real soildepth[NSOILLAYER]={200,300,500,1000,1000,10000};
static Soil soil;
static Stocks litter;
static Real fractions[LASTLAYER];
static Poolpar shifts[LASTLAYER];

static void initialize_equilibrium(void)
{
  memset(&soil,0,sizeof(soil));
  memset(&param,0,sizeof(param));
  litter=(Stocks){20,4};
  soil.count=2;
  soil.decomp_litter_pft=&litter;
  param.fastfrac=0.5;
  for(int l=0;l<LASTLAYER;l++)
  {
    soil.socfraction[l]=fractions+l;
    soil.c_shift[l]=shifts+l;
    fractions[l]=1.0/LASTLAYER;
    shifts[l]=(Poolpar){1.0/LASTLAYER,1.0/LASTLAYER};
    soil.pool[l].fast=soil.pool[l].slow=(Stocks){99,9};
    soil.decay_rate[l]=(Poolpar){0.2,0.2};
    soil.som_n_input[l]=(Poolpar){2.0/LASTLAYER,2.0/LASTLAYER};
  }
}

void test_equilibrium_applies_full_targets_with_common_rate_and_measured_nitrogen_input(void)
{
  initialize_equilibrium();
  equilsoil(&soil,1,NULL,FALSE,FALSE);
  for(int l=0;l<LASTLAYER;l++)
  {
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,50.0/LASTLAYER,soil.pool[l].fast.carbon);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,50.0/LASTLAYER,soil.pool[l].slow.carbon);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,10.0/LASTLAYER,soil.pool[l].fast.nitrogen);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12,10.0/LASTLAYER,soil.pool[l].slow.nitrogen);
  }
}

void test_equilibrium_retains_carbon_for_invalid_decay_rates(void)
{
  const Real rates[]={0,-1,NAN,INFINITY,EQUILSOIL_MIN_DECAY_RATE};
  for(int i=0;i<5;i++)
  {
    initialize_equilibrium();
    for(int l=0;l<LASTLAYER;l++) soil.decay_rate[l].fast=rates[i];
    equilsoil(&soil,1,NULL,FALSE,FALSE);
    for(int l=0;l<LASTLAYER;l++)
    {
      TEST_ASSERT_EQUAL_DOUBLE(99,soil.pool[l].fast.carbon);
      TEST_ASSERT_EQUAL_DOUBLE(9,soil.pool[l].fast.nitrogen);
    }
  }
}

void test_equilibrium_retains_carbon_for_invalid_or_overflowing_inputs(void)
{
  const Real inputs[]={-1,NAN,INFINITY,DBL_MAX};
  for(int i=0;i<4;i++)
  {
    initialize_equilibrium();
    litter.carbon=inputs[i];
    if(i==3)
      for(int l=0;l<LASTLAYER;l++) soil.decay_rate[l].fast=1e-8;
    equilsoil(&soil,1,NULL,FALSE,FALSE);
    for(int l=0;l<LASTLAYER;l++) TEST_ASSERT_EQUAL_DOUBLE(99,soil.pool[l].fast.carbon);
  }
}

void test_equilibrium_retains_nitrogen_for_invalid_inputs_but_updates_carbon(void)
{
  const Real inputs[]={-1,NAN,INFINITY};
  for(int i=0;i<3;i++)
  {
    initialize_equilibrium();
    for(int l=0;l<LASTLAYER;l++) soil.som_n_input[l].fast=inputs[i];
    equilsoil(&soil,1,NULL,FALSE,FALSE);
    for(int l=0;l<LASTLAYER;l++)
    {
      TEST_ASSERT_DOUBLE_WITHIN(1e-12,50.0/LASTLAYER,soil.pool[l].fast.carbon);
      TEST_ASSERT_EQUAL_DOUBLE(9,soil.pool[l].fast.nitrogen);
      TEST_ASSERT_DOUBLE_WITHIN(1e-12,10.0/LASTLAYER,soil.pool[l].slow.nitrogen);
    }
  }
}

void test_equilibrium_does_not_adjust_pools_without_measurement_days(void)
{
  initialize_equilibrium();
  soil.count=0;
  equilsoil(&soil,1,NULL,FALSE,FALSE);
  TEST_ASSERT_EQUAL_DOUBLE(99,soil.pool[0].fast.carbon);
  TEST_ASSERT_EQUAL_DOUBLE(9,soil.pool[0].fast.nitrogen);
}
