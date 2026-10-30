#include "lpj.h"
#include "unity.h"
#include "soilwater.h"

Real soildepth[NSOILLAYER]={200,300,500,1000,1000,10000};
static Soil soil;

static void initialize(void)
{
  memset(&soil,0,sizeof(soil));
  for(int l=0;l<NSOILLAYER;l++)
  {
    soil.wsats[l]=100;
    soil.whcs[l]=50;
    soil.wpwps[l]=10;
  }
  soil.wtable=1000;
}

void test_capacity_is_saturation_deficit_plus_standing_water_height(void)
{
  initialize();
  soil.w[0]=1.0;       /* 50 mm held plus 10 mm wilting point: deficit 40 mm */
  soil.w_fw[1]=20;     /* 10+20 mm: deficit 70 mm (w=0 holds nothing) */
  TEST_ASSERT_DOUBLE_WITHIN(1e-9,40+70+(LASTLAYER-2)*90.0+LATERAL_FLOOD_MAX,lateral_capacity(&soil));
}

void test_capacity_without_water_is_the_sum_of_saturation_deficits_and_flood_height(void)
{
  initialize();
  TEST_ASSERT_DOUBLE_WITHIN(1e-9,(LASTLAYER)*90.0+LATERAL_FLOOD_MAX,lateral_capacity(&soil));
}

void test_capacity_is_zero_for_saturated_soil_and_full_standing_water(void)
{
  initialize();
  for(int l=0;l<LASTLAYER;l++)
  {
    soil.w[l]=1.0;
    soil.w_fw[l]=40;   /* 50+40+10 mm: saturated */
  }
  soil.wtable=-LATERAL_FLOOD_MAX;
  TEST_ASSERT_DOUBLE_WITHIN(1e-9,0,lateral_capacity(&soil));
}

void test_standing_water_reduces_capacity_one_to_one(void)
{
  initialize();
  Real dry=lateral_capacity(&soil);
  soil.wtable=-120;
  TEST_ASSERT_DOUBLE_WITHIN(1e-9,dry-120,lateral_capacity(&soil));
}
