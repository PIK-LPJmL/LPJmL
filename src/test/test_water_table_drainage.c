/* Exercise topographic drainage through the complete production infil_perc.
 * Zero hydraulic conductivity isolates lateral withdrawal from percolation.
 * Rice management is stubbed; the fixture is a natural, unfrozen stand.
 */
#include "lpj.h"
#include "unity.h"
#include "infil_perc.h"
#include "soilwater.h"
#include "apply_perc_enthalpy.h"
#include "calc_soil_thermal_props.h"
#include "compute_mean_layer_temps_from_enth.h"
#include "apply_enth_of_untracked_mass_shifts.h"

Param param;
Real soildepth[NSOILLAYER]={200,300,500,1000,1000,10000};
Real midlayer[NSOILLAYER]={100,350,750,1500,2500,8000};
Real layerbound[NSOILLAYER]={200,500,1000,2000,3000,13000};
Bool ispftinstand(const Pftlist *list,int id) { return FALSE; }
Bool rice_isdrainage(const Stand *stand,const Config *config) { return TRUE; }

static void check_drainage(Real depth,Real demand,int empty_last,Real aquifer)
{
  Stand stand={0}; Cell cell={0}; Standtype type={0}; Soilpar par={0};
  Config config={0}; Real output[NOUT*NSOILLAYER]={0};
  Soil *soil=&stand.soil;
  Real before[NSOILLAYER],n_before[NSOILLAYER],water_before,return_flow=0;
  Real removed=0;
  int first=-1,expected_first=0;
  memset(&param,0,sizeof(param)); param.soil_infil=2;
  stand.cell=&cell; stand.type=&type; stand.frac=1;
  type.landusetype=NATURAL; soil->par=&par; par.sand=0.5;
  cell.output.data=output;
  for(int i=0;i<NOUT;i++) config.outputmap[i]=i*NSOILLAYER;
  soil->wa=aquifer; soil->wtable=depth; soil->maxthaw_depth=3000;
  /* Demand = 50*tan(slope)*exp(-2*depth/1000), for a natural stand. */
  stand.slope_mean=atan(demand*exp(2*depth/1000)/50)*180/M_PI;
  for(int l=0;l<NSOILLAYER;l++)
  {
    soil->wsat[l]=0.45; soil->wsats[l]=0.45*soildepth[l];
    soil->whcs[l]=0.2*soildepth[l]; soil->wpwps[l]=0.05*soildepth[l];
    soil->w[l]=1; soil->w_fw[l]=0.1*soildepth[l];
    soil->psi_sat[l]=100; soil->b[l]=4; soil->beta_soil[l]=1;
    soil->temp[l]=10; soil->NO3[l]=10; stand.frac_g[l]=1;
  }
  if(empty_last) soil->w_fw[BOTTOMLAYER-1]=0;
  for(int l=0;l<NSOILLAYER;l++) { before[l]=soil->w_fw[l]; n_before[l]=soil->NO3[l]; }
  water_before=soilwater(soil);
  Real runoff=infil_perc(&stand,0,0,0,&return_flow,0,0,&config);
  for(int l=0;l<NSOILLAYER;l++)
  {
    Real withdrawn=before[l]-soil->w_fw[l];
    TEST_ASSERT_TRUE(soil->w_fw[l]>=0);
    if(withdrawn>epsilon && first<0) first=l;
    removed+=withdrawn;
    if(l<BOTTOMLAYER)
    {
      /* Nitrate runoff must include the final lateral withdrawal too. */
      /* Aquifer-only drainage is assigned to the last root-layer
       * nitrate driver by infil_perc, without withdrawing its free water. */
      Real lateral=withdrawn+((depth>=3000 && l==BOTTOMLAYER-1) ? demand : 0);
      Real mobile=soil->w_fw[l]+lateral;
      Real concentration=mobile>0 ? 10*(1-exp(-mobile/soil->wsats[l]))/mobile : 0;
      Real expected=(l==0 ? 0.3 : 1)*concentration*lateral;
      TEST_ASSERT_DOUBLE_WITHIN(1e-8,expected,n_before[l]-soil->NO3[l]);
    }
  }
  while(expected_first<BOTTOMLAYER && depth>=layerbound[expected_first]) expected_first++;
  if(empty_last || expected_first==BOTTOMLAYER) expected_first=-1;
  TEST_ASSERT_EQUAL_INT(expected_first,first);
  TEST_ASSERT_DOUBLE_WITHIN(1e-8,demand,runoff);
  TEST_ASSERT_DOUBLE_WITHIN(1e-8,runoff,water_before-soilwater(soil));
  TEST_ASSERT_DOUBLE_WITHIN(1e-8,demand,removed+aquifer-soil->wa);
  TEST_ASSERT_DOUBLE_WITHIN(1e-8,before[BOTTOMLAYER],soil->w_fw[BOTTOMLAYER]);
  TEST_ASSERT_TRUE(soil->wa>=0);
  TEST_ASSERT_TRUE(soil->wtable>=depth);
}

void test_drainage_selects_containing_layer_at_boundaries(void)
{
  const Real depths[]={100,200,500,1000,2000,2500};
  for(int i=0;i<6;i++) check_drainage(depths[i],1,FALSE,100);
}
void test_drainage_continues_into_aquifer_at_three_metres(void)
{
  check_drainage(2999,1,FALSE,100);
  check_drainage(3000,1,FALSE,100);
  check_drainage(2500,1,TRUE,100);
}
void test_drainage_withdraws_from_multiple_layers(void)
{
  check_drainage(1500,120,FALSE,100);
}
void test_small_drainage_preserves_water_and_nitrate_accounting(void)
{
  for(int i=0;i<1000;i++) check_drainage((i*1937%30000)/10.0,0.05,FALSE,100);
}
