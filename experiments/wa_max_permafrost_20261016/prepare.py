from pathlib import Path
import difflib,hashlib,io,json,shutil,subprocess,tarfile
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(__file__).resolve().parent
BUILD=OUT/'builds/observer_current'
assert not BUILD.exists()
BUILD.mkdir(parents=True)
def git(*args):return subprocess.check_output(['git',*args],cwd=ROOT)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
commit=git('rev-parse','HEAD').decode().strip()
assert not git('diff','HEAD','--name-only','--','src','include','par','Makefile.inc').strip()
archive=git('archive',commit,'src','include','par','Makefile','VERSION')
with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(BUILD)
shutil.copy2(ROOT/'Makefile.inc',BUILD/'Makefile.inc')
(BUILD/'bin').mkdir(exist_ok=True)
p=BUILD/'src/soil/infil_perc.c';before=p.read_text();s=before
replacements=[
 ('#define SLUG_A 4','#include "r13_observer.h"\n\n#define SLUG_A 4'),
 ('  soil=&stand->soil;','  r13_begin(stand->soil.wa);\n  soil=&stand->soil;'),
 ('      soil->w_fw[l]-=tmp_water;\n      if(runoff_neg<0)', '      r13_excess(l,tmp_water,stand->frac);\n      soil->w_fw[l]-=tmp_water;\n      if(runoff_neg<0)'),
 ('      if(l<(BOTTOMLAYER-1))\n        soil->w_fw[l+1]+=tmp_water;', '      r13_transfer(l,tmp_water,stand->frac);\n      if(l<(BOTTOMLAYER-1))\n        soil->w_fw[l+1]+=tmp_water;')]
for old,new in replacements:
 assert s.count(old)==1,old
 s=s.replace(old,new,1)
p.write_text(s)
shutil.copy2(OUT/'observer.h',BUILD/'src/soil/r13_observer.h')
(OUT/'observer.patch').write_text(''.join(difflib.unified_diff(before.splitlines(True),s.splitlines(True),fromfile='a/src/soil/infil_perc.c',tofile='b/src/soil/infil_perc.c')))
prior=ROOT/'experiments/r10_runoff_neg_20261015'
pm=json.loads((prior/'manifest.json').read_text())
pm['pixels']=[2016,57311]
item={'source_sha256':{'src/soil/infil_perc.c':sha(p)},'configs':{}}
for pixel in pm['pixels']:
 old=prior/'runs/observer_current'/f'pixel{pixel}';folder=OUT/'runs/observer_current'/f'pixel{pixel}'
 folder.mkdir(parents=True)
 c=json.loads((old/'config.json').read_text())
 def redirect(v):
  if isinstance(v,dict):return {k:redirect(x) for k,x in v.items()}
  if isinstance(v,list):return [redirect(x) for x in v]
  return v.replace(str(old),str(folder)) if isinstance(v,str) else v
 c=redirect(c);c['sim_name']=f'WA_MAX permafrost overflow repeat, pixel {pixel}'
 assert c['fail_on_balance'] and c['nspinup']==4500
 (folder/'config.json').write_text(json.dumps(c,indent=2)+'\n')
 item['configs'][str(pixel)]=sha(folder/'config.json')
m={'source_commit':commit,'active_infil_perc_sha256':sha(ROOT/'src/soil/infil_perc.c'),'pixels':pm['pixels'],'compile_flags':pm['compile_flags'],'experiments':{'observer_current':item}}
(OUT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
print('Prepared isolated current-source overflow observer.')
