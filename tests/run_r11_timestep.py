#!/usr/bin/env python3
"""Exercise production pulse setup, loop control and MAXITER fallback in isolation."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--source', type=Path, default=root/'src/soil/infil_perc.c')
parser.add_argument('--case', choices=['all','time','cap'], default='all')
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
source = args.source.read_text()
setup = source[source.index('  maxit=0;'):source.index('\n  if(freewater > epsilon || infil>0)')]
loop = source[source.index('  if(freewater > epsilon || infil>0)'):source.index('      if(data_irrig!=NULL', source.index('  if(freewater > epsilon || infil>0)'))]
fallback = re.search(r'      if\(maxit==MAXITER\)\n      \{.*?\n      \}', source, re.S).group()
macros = '\n'.join(re.findall(r'^#define (?:MAXITER|SLUG_A) .*$', source, re.M))
program = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
typedef double Real;
@MACROS@
static void check(Real input,Real freewater,int expected_steps,int full_day)
{
  int ts,t,maxit,NO3perc_ly,steps=0;
  Real infil=input,slug=0,dt_h,epsilon=1e-8,runoff_surface=0;
  Real routed=0,hours=0,reservoir=100;
@SETUP@
@LOOP@
      /* Isolate control flow: route the supplied pulse and integrate a reservoir. */
      routed+=slug;
      hours+=dt_h;
      reservoir*=exp(-dt_h/7.0);
      steps++;
@FALLBACK@
    }
  (void)NO3perc_ly;
  assert(steps==expected_steps);
  assert(fabs(input-routed-runoff_surface)<1e-7);
  assert(fabs(infil)<1e-7);
  assert(runoff_surface>=-1e-7);
  if(full_day)
  {
    assert(fabs(hours-24.0)<1e-9);
    assert(fabs(reservoir-100*exp(-24.0/7.0))<1e-9);
  }
  else
  {
    assert(hours<=24.0+1e-9);
    if(expected_steps==MAXITER)
    {
      assert(fabs(hours-24.0*MAXITER/ts)<1e-9);
      assert(fabs(runoff_surface-(input-routed))<1e-7);
    }
  }
}
int main(int argc,char **argv)
{
  const char *which=argc>1?argv[1]:"all";
  if(strcmp(which,"cap"))
  {
    const int pulses[]={1,5,7,24,25,999,1000};
    for(unsigned i=0;i<sizeof(pulses)/sizeof(*pulses);i++)
      check(4.0*pulses[i],0,pulses[i],1);
    check(0,10,1,1); /* Initial free water, no incoming infiltration. */
    check(0,0,0,0);
    puts("R11 timestep: 9 cases passed (24 h and exact linear-reservoir decay).");
  }
  if(strcmp(which,"time"))
  {
    check(4004,0,1000,0);
    check(4020,0,1000,0);
    puts("R11 cap: 2 cases passed (no post-cap pulses; input = routed + runoff).");
  }
  return 0;
}
'''
for key,value in [('MACROS',macros),('SETUP',setup),('LOOP',loop),('FALLBACK',fallback)]:
    program=program.replace('@'+key+'@',value)
with tempfile.TemporaryDirectory(prefix='lpj-r11-') as directory:
    work=Path(directory)
    c=work/'r11.c'; c.write_text(program)
    binary=work/'r11'
    subprocess.run(['gcc','-std=gnu99','-Wall','-Wextra','-Werror',
                    *(['-fsanitize=undefined,bounds'] if args.sanitize else []),
                    str(c),'-lm','-o',str(binary)],check=True)
    subprocess.run([str(binary),args.case],check=True,cwd=work)
