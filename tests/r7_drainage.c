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

#include "r7_source.h"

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
  puts("R7 drainage: 1011 cases passed (water, donor layers, nitrate drivers, boundaries, aquifer continuation)");
  return 0;
}
