/* Regression test for the topographic-drainage withdrawal block in infil_perc.
 * The generated water_table_drainage_source.h supplies the production
 * findcontainingwtlayer() helper and wraps the extracted block as drain().
 * This fixture is not part of the model executable.
 *
 * Setup: six synthetic layers with lower boundaries at 200, 500, 1000, 2000,
 * 3000 and 13000 mm. Each case prescribes a positive drainage demand [mm],
 * initial free water w_fw [mm] and aquifer storage wa [mm]. The helper uses
 * negative internal withdrawal amounts; 'negative' is the signed unmet demand.
 *
 * Expected results checked by assertions:
 * - Free-water and aquifer stores remain nonnegative.
 * - Withdrawal starts in the layer containing the water table. At an exact
 *   boundary, it starts in the lower layer; empty layers may be skipped.
 * - Each nrsub_top entry equals the free water removed from that layer,
 *   including the final withdrawal before the production loop exits. These
 *   are water amounts used later for nitrate transport, not nitrate masses.
 * - Removed layer water plus aquifer withdrawal equals demand + negative;
 *   insufficient storage is reported rather than creating water.
 * - The deepest layer's w_fw is unchanged: withdrawal below the root layers
 *   uses wa. Aquifer storage changes only in the cases expecting that path.
 * - Drainage never raises the water table (depth must not decrease).
 *
 * Coverage: 11 explicit cases test layer boundaries, near-3-m continuation,
 * multi-layer withdrawal, empty/insufficient stores and zero demand. Another
 * 1000 deterministic depth/storage combinations test small withdrawals.
 * Success means all 1011 cases finish without an assertion failure.
 *
 * Scope: this checks withdrawal accounting and donor selection, not complete
 * infiltration, the exact water-table trajectory, frost/perched-water physics,
 * nitrate chemistry or heat conservation. The local runner generates the
 * header; a direct standalone compile of this file is insufficient. Its
 * current extraction wrapper lacks the production heat helpers and Config,
 * so it fails compilation before the assertions run. The printed success
 * message is an expected outcome, not evidence of a current passing run.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef double Real;
#define NSOILLAYER 6
#define BOTTOMLAYER 5
#define foreachsoillayer(l) for(l=0;l<NSOILLAYER;l++)
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
static const Real epsilon=1e-10;
static const Real layerbound[]={200,500,1000,2000,3000,13000};
typedef struct
{
  Real wtable,wa,w_fw[NSOILLAYER],wsat[NSOILLAYER];
  Real psi_sat[NSOILLAYER],b[NSOILLAYER];
} Soil;

#include "water_table_drainage_source.h"

static Soil initial(Real depth)
{
  Soil s;
  int l;
  memset(&s,0,sizeof(s));
  s.wtable=depth;
  s.wa=100;
  for(l=0;l<NSOILLAYER;l++)
  {
    s.w_fw[l]=50;
    s.wsat[l]=l==BOTTOMLAYER?0.006:0.45;
    s.psi_sat[l]=100;
    s.b[l]=4;
  }
  return s;
}

static void close_to(Real a,Real b)
{
  assert(fabs(a-b)<1e-8);
}

static void check(Soil s,Real demand,int expected_first,int expect_aquifer)
{
  Soil before=s;
  Real nitrate[NSOILLAYER]={0},negative=0,removed=0;
  int l,first=-1;
  drain(&s,demand,nitrate,&negative);
  for(l=0;l<NSOILLAYER;l++)
  {
    Real withdrawal=before.w_fw[l]-s.w_fw[l];
    assert(s.w_fw[l]>=0);
    close_to(nitrate[l],withdrawal);
    if(withdrawal>epsilon && first<0)
      first=l;
    removed+=withdrawal;
  }
  close_to(removed+before.wa-s.wa,demand+negative);
  close_to(s.w_fw[BOTTOMLAYER],before.w_fw[BOTTOMLAYER]);
  assert(first==expected_first);
  assert(s.wtable>=before.wtable);
  assert(s.wa>=0);
  if(expect_aquifer)
    assert(s.wa<before.wa);
  else
    close_to(s.wa,before.wa);
}

int main(void)
{
  Soil s;
  int i,l;
  check(initial(100),1,0,0);
  check(initial(200),1,1,0);
  check(initial(500),1,2,0);
  check(initial(1000),1,3,0);
  check(initial(2000),1,4,0);
  check(initial(2500),1,4,0);
  check(initial(2999),1,4,1);
  check(initial(1500),60,3,0);
  s=initial(2500);
  s.w_fw[4]=0;
  check(s,1,-1,1);
  s=initial(2500);
  s.w_fw[4]=0;
  s.wa=0.5;
  check(s,1,-1,1);
  check(initial(100),0,-1,0);
  for(i=0;i<1000;i++)
  {
    Real depth=(i*1937%30000)/10.0;
    s=initial(depth);
    for(l=0;l<NSOILLAYER;l++)
      s.w_fw[l]=1+(i*17+l*13)%50;
    check(s,0.0001,findcontainingwtlayer(&s),0);
  }
  puts("Water-table drainage: 1011 cases passed (water, donor layers, nitrate drivers, boundaries, aquifer continuation)");
  return 0;
}
