#include "lpj.h"
#include "tree.h"
#include "grass.h"
#include "unity.h"

TEST_SOURCE_FILE("mix_veg_tree.c")
TEST_SOURCE_FILE("mix_veg_grass.c")
TEST_SOURCE_FILE("litter_update_tree.c")
TEST_SOURCE_FILE("litter_update_grass.c")
TEST_SOURCE_FILE("veg_sum_tree.c")
TEST_SOURCE_FILE("veg_sum_grass.c")
TEST_SOURCE_FILE("litterstocks.c")
TEST_SOURCE_FILE("update_fbd_tree.c")
TEST_SOURCE_FILE("update_fbd_grass.c")
TEST_SOURCE_FILE("litter_agtop_tree.c")
TEST_SOURCE_FILE("litter_agtop_grass.c")


Param param;

static void close_to(Real expected,Real actual)
{
  TEST_ASSERT_DOUBLE_WITHIN(1e-10*(1+fabs(expected)),expected,actual);
}

static void run_case(Bool tree_type,int variant)
{
  Config config={0};
  Cell cells[2]={0};
  Stand stands[2]={0};
  Standtype standtype={0};
  Pft pfts[2]={0},saved_pfts[2];
  Pfttree trees[2]={0},saved_trees[2];
  Pftgrass grasses[2]={0},saved_grasses[2];
  Pftpar par={0};
  Pfttreepar treepar={0};
  Litteritem litter[2][3]={0};
  Real outputs[2][NOUT]={0};
  Real fractions[2]={1.5202749636955559e-6,9.2571675962550567e-7};
  Real c[2],n[2];
  Real pending_c[2]={0},pending_n[2]={0};
  Stocks result;
  int i,j;
  Bool dead;
  if(variant==3) fractions[1]=0;
  if(variant==4) fractions[0]=0;
  if(variant==5 || variant==7) fractions[0]=0.2,fractions[1]=0.3;
  if(variant==9) fractions[0]=0.91714684645056754,fractions[1]=2.5162905254241807e-6;
  for(i=0;i<NOUT;i++) config.outputmap[i]=i;
  config.fail_on_balance=TRUE;
  param.error_limit.stocks_fcn.carbon=1e-9;
  param.error_limit.stocks_fcn.nitrogen=1e-9;
  par.type=tree_type ? TREE : GRASS;
  par.data=&treepar;
  par.fuelbulkdensity=10;
  for(i=0;i<NFUELCLASS;i++) treepar.fuelfrac[i]=1.0/NFUELCLASS;
  treepar.turnover.leaf=0.5;
  if(tree_type)
  {
    par.vegc_sum=vegc_sum_tree;
    par.vegn_sum=vegn_sum_tree;
    par.litter_update=litter_update_tree;
  }
  else
  {
    par.vegc_sum=vegc_sum_grass;
    par.vegn_sum=vegn_sum_grass;
    par.litter_update=litter_update_grass;
  }
  for(i=0;i<2;i++)
  {
    cells[i].output.data=outputs[i];
    stands[i].cell=&cells[i];
    stands[i].type=&standtype;
    stands[i].frac=fractions[i];
    stands[i].soil.litter.item=litter[i];
    stands[i].soil.litter.n=3;
    pfts[i].stand=&stands[i];
    pfts[i].par=&par;
    pfts[i].litter=i+1; /* Deliberately different donor/destination indices. */
    pfts[i].nind=variant==2 ? 0 : 0.02+i*0.01;
    if(variant==7) pfts[i].nind=1e-8*(i+1);
    pfts[i].bm_inc.carbon=variant==6 ? -100-i*20 : 100+i*20;
    pfts[i].bm_inc.nitrogen=5+i;
    if(variant==9 && i==0)
      pfts[i].nind=pfts[i].bm_inc.carbon=pfts[i].bm_inc.nitrogen=0;
    for(j=0;j<3;j++) litter[i][j].pft=&par;
    if(tree_type)
    {
      Pfttree *t=&trees[i];
      pfts[i].data=t;
      t->ind.leaf=(Stocks){100,2}; t->ind.root=(Stocks){80,1};
      t->ind.sapwood=(Stocks){200,3}; t->ind.heartwood=(Stocks){300,4};
      t->ind.debt=(Stocks){10,0.2}; t->excess_carbon=20;
      t->fruit=(Stocks){7,0.4};
      if(variant==1 || variant==8)
      {
        t->turn.leaf=(Stocks){4,0.1}; t->turn.root=(Stocks){2,0.05};
        t->turn_litt.leaf=(Stocks){variant==8 ? 2 : 0.03,0.001};
        t->turn_litt.root=(Stocks){variant==8 ? 3 : 0.01,0.0002};
      }
    }
    else
    {
      Pftgrass *g=&grasses[i];
      pfts[i].data=g;
      g->ind.leaf=(Stocks){100,2}; g->ind.root=(Stocks){80,1};
      g->excess_carbon=20;
      if(variant==1 || variant==8)
      {
        g->turn.leaf=(Stocks){4,0.1}; g->turn.root=(Stocks){2,0.05};
        g->turn_litt.leaf=(Stocks){variant==8 ? 2 : 0.03,0.001};
        g->turn_litt.root=(Stocks){variant==8 ? 3 : 0.01,0.0002};
      }
    }
    c[i]=(par.vegc_sum)(&pfts[i])+pfts[i].bm_inc.carbon;
    n[i]=(par.vegn_sum)(&pfts[i])+pfts[i].bm_inc.nitrogen;
    if(variant==1 || variant==8)
    {
      /* Existing litter routines settle turnover without adding it to LITFALL. */
      pending_c[i]=6*pfts[i].nind-(variant==8 ? 5 : 0.04);
      pending_n[i]=0.15*pfts[i].nind-0.0012;
    }
  }
  memcpy(saved_pfts,pfts,sizeof(pfts));
  memcpy(saved_trees,trees,sizeof(trees));
  memcpy(saved_grasses,grasses,sizeof(grasses));
  dead=tree_type ? mix_veg_stock_tree(&pfts[0],&pfts[1],fractions[0],fractions[1],&config)
                 : mix_veg_stock_grass(&pfts[0],&pfts[1],fractions[0],fractions[1],&config);
  TEST_ASSERT_TRUE(dead==(variant!=5));
  TEST_ASSERT_TRUE(!memcmp(&pfts[1],&saved_pfts[1],sizeof(Pft)));
  TEST_ASSERT_TRUE(!memcmp(&trees[1],&saved_trees[1],sizeof(Pfttree)));
  TEST_ASSERT_TRUE(!memcmp(&grasses[1],&saved_grasses[1],sizeof(Pftgrass)));
  close_to(fractions[0],stands[0].frac);
  close_to(0,litterstocks(&stands[1].soil.litter).carbon);
  close_to(0,litterstocks(&stands[1].soil.litter).nitrogen);
  if(dead)
  {
    result=litterstocks(&stands[0].soil.litter);
    close_to((c[0]-pending_c[0])*fractions[0]+(c[1]-pending_c[1])*fractions[1],outputs[0][LITFALLC]);
    close_to((n[0]-pending_n[0])*fractions[0]+(n[1]-pending_n[1])*fractions[1],outputs[0][LITFALLN]);
    TEST_ASSERT_TRUE(!memcmp(&pfts[0],&saved_pfts[0],sizeof(Pft)));
    close_to(0,litter[0][0].agtop.leaf.carbon);
    close_to(0,litter[0][2].agtop.leaf.carbon);
    close_to(0,litter[0][2].bg.carbon);
  }
  else
  {
    result.carbon=(par.vegc_sum)(&pfts[0])+pfts[0].bm_inc.carbon;
    result.nitrogen=(par.vegn_sum)(&pfts[0])+pfts[0].bm_inc.nitrogen;
  }
  close_to(c[0]*fractions[0]+c[1]*fractions[1],result.carbon*(fractions[0]+fractions[1]));
  close_to(n[0]*fractions[0]+n[1]*fractions[1],result.nitrogen*(fractions[0]+fractions[1]));
  for(i=0;i<NOUT;i++) close_to(0,outputs[1][i]);
}

void test_mix_tree_fallback(void)
{
  run_case(TRUE,0);
}

void test_mix_grass_fallback(void)
{
  run_case(FALSE,0);
}

void test_mix_tree_turnover(void)
{
  run_case(TRUE,1);
}

void test_mix_grass_turnover(void)
{
  run_case(FALSE,1);
}

void test_mix_tree_zero_density(void)
{
  run_case(TRUE,2);
}

void test_mix_grass_zero_density(void)
{
  run_case(FALSE,2);
}

void test_mix_tree_zero_source_area(void)
{
  run_case(TRUE,3);
}

void test_mix_grass_zero_source_area(void)
{
  run_case(FALSE,3);
}

void test_mix_tree_zero_receiver_area(void)
{
  run_case(TRUE,4);
}

void test_mix_grass_zero_receiver_area(void)
{
  run_case(FALSE,4);
}

void test_mix_tree_normal_mixing(void)
{
  run_case(TRUE,5);
}

void test_mix_grass_normal_mixing(void)
{
  run_case(FALSE,5);
}

void test_mix_tree_negative_increment(void)
{
  run_case(TRUE,6);
}

void test_mix_grass_negative_increment(void)
{
  run_case(FALSE,6);
}

void test_mix_tree_tiny_density(void)
{
  run_case(TRUE,7);
}

void test_mix_grass_tiny_density(void)
{
  run_case(FALSE,7);
}

void test_mix_tree_excess_turnover_correction(void)
{
  run_case(TRUE,8);
}

void test_mix_grass_excess_turnover_correction(void)
{
  run_case(FALSE,8);
}

void test_mix_tree_wetland_shrink(void)
{
  run_case(TRUE,9);
}

void test_mix_grass_wetland_shrink(void)
{
  run_case(FALSE,9);
}
