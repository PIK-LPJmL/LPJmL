#include "lpj.h"
#include "tree.h"
#include "veg_sum_tree.h"
#include "unity.h"

TEST_SOURCE_FILE("agb_tree.c")

void test_total_tree_carbon_includes_debt_excess_fruit_and_litter_corrections(void)
{
  Pft pft={0};
  Pfttree tree={0};
  pft.data=&tree;
  pft.nind=2;
  tree.ind.leaf.carbon=10;
  tree.ind.root.carbon=20;
  tree.ind.sapwood.carbon=100;
  tree.ind.heartwood.carbon=200;
  tree.ind.debt.carbon=5;
  tree.excess_carbon=3;
  tree.fruit.carbon=4;
  tree.turn_litt.leaf.carbon=6;
  tree.turn_litt.root.carbon=8;
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,646,vegc_sum_tree(&pft));
  TEST_ASSERT_DOUBLE_WITHIN(1e-12,542,agb_tree(&pft));
}

void test_empty_tree_has_zero_total_carbon(void)
{
  Pft pft={0};
  Pfttree tree={0};
  pft.data=&tree;
  TEST_ASSERT_EQUAL_DOUBLE(0,vegc_sum_tree(&pft));
  TEST_ASSERT_EQUAL_DOUBLE(0,agb_tree(&pft));
}
