/* ------- c libraries ------- */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------- headers with no corresponding .c files ------- */
#include "lpj.h"

/* ------- headers with corresponding .c files that will be compiled/linked in by ceedling ------- */
/* c unit testing framework */
#include "unity.h"
/* modules under test */
#include "getrootdist.h"
/* support for tests */
#include "support_global_variables.h"

/* ------- helper functions ------- */
static Real sum_rootdist(const Real rootdist_n[])
{
  Real sum = 0;
  int l;
  forrootsoillayer(l) sum += rootdist_n[l];
  return sum;
}

/* ------- tests ------- */
void test_rootdist_should_be_unchanged_if_no_thaw()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};

  getrootdist(rootdist_n, rootdist, 0.0);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(rootdist, rootdist_n, LASTLAYER);
}

void test_rootdist_should_be_unchanged_if_thaw_depth_smaller_than_epsilon()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};

  getrootdist(rootdist_n, rootdist, epsilon/10);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(rootdist, rootdist_n, LASTLAYER);
}

void test_rootdist_should_be_unchanged_if_thaw_deeper_than_soil_column()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};

  getrootdist(rootdist_n, rootdist, layerbound[BOTTOMLAYER] + 1000.0);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(rootdist, rootdist_n, LASTLAYER);
}

void test_rootdist_should_be_unchanged_if_root_zone_fully_thawed()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};
  /* 5000 mm: deeper than the bottom of the root zone (3000 mm)
     but shallower than the bottom soil layer (13000 mm) */

  getrootdist(rootdist_n, rootdist, 5000.0);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(rootdist, rootdist_n, LASTLAYER);
}

void test_layers_below_thaw_front_should_be_set_to_zero()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};
  /* 250 mm: thaw front inside the second soil layer (layer bounds 200-500 mm) */

  getrootdist(rootdist_n, rootdist, 250.0);

  TEST_ASSERT_EACH_EQUAL_DOUBLE(0, &rootdist_n[2], LASTLAYER-2);
}

void test_all_root_mass_should_be_in_top_layer_if_only_top_layer_thaws()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};
  const Real expected[NSOILLAYER] = {1.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  /* 100 mm: thaw front inside the first soil layer (layer bounds 0-200 mm) */

  getrootdist(rootdist_n, rootdist, 100.0);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(expected, rootdist_n, LASTLAYER);
}

void test_all_root_mass_should_be_in_top_layer_if_thaw_front_at_layer_boundary()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};
  const Real expected[NSOILLAYER] = {1.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  /* 200 mm: thaw front exactly at the boundary between first and second layer */

  getrootdist(rootdist_n, rootdist, 200.0);

  TEST_ASSERT_EQUAL_DOUBLE_ARRAY(expected, rootdist_n, LASTLAYER);
}

void test_sum_of_rootdist_should_be_one_if_thaw_front_in_second_layer()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};

  getrootdist(rootdist_n, rootdist, 250.0);

  TEST_ASSERT_DOUBLE_WITHIN(1E-12, 1.0, sum_rootdist(rootdist_n));
}

void test_sum_of_rootdist_should_be_one_if_thaw_front_in_third_layer()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};

  getrootdist(rootdist_n, rootdist, 600.0);

  TEST_ASSERT_DOUBLE_WITHIN(1E-12, 1.0, sum_rootdist(rootdist_n));
}

void test_sum_of_rootdist_should_be_one_if_thaw_front_in_bottom_root_layer()
{
  const Real rootdist[NSOILLAYER] = {0.203, 0.203, 0.203, 0.203, 0.188, 0.0};
  Real rootdist_n[NSOILLAYER] = {0};
  /* 2500 mm: thaw front inside the bottom root layer (layer bounds 2000-3000 mm) */

  getrootdist(rootdist_n, rootdist, 2500.0);

  TEST_ASSERT_DOUBLE_WITHIN(1E-12, 1.0, sum_rootdist(rootdist_n));
}
