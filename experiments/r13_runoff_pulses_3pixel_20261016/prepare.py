from pathlib import Path
import difflib,hashlib,io,json,shutil,subprocess,tarfile
ROOT=Path(__file__).resolve().parents[2]; OUT=Path(__file__).resolve().parent
assert not (OUT/'manifest.json').exists()
def git(*args):return subprocess.check_output(['git',*args],cwd=ROOT)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
# Pin the tested baseline so this can be reproduced after candidate integration.
commit='c886522e3ad0686e4580d67d51e950ea429c50b8'
before=git('show',commit+':src/soil/infil_perc.c').decode();after=(ROOT/'src/soil/infil_perc.c').read_text()
assert before.replace('          lrunoff[l]=0.0;\n','',1)==after
(OUT/'candidate.patch').write_text(''.join(difflib.unified_diff(before.splitlines(True),after.splitlines(True),fromfile='a/src/soil/infil_perc.c',tofile='b/src/soil/infil_perc.c')))
prior=ROOT/'experiments/r13_overflow_3pixel_20261016'
pm=json.loads((prior/'manifest.json').read_text())
variables=['leaching','runoff','runoff_surf','runoff_lat','seepage','gw_outflux','perc']
m={'source_commit':commit,'candidate_sha256':hashlib.sha256(after.encode()).hexdigest(),'pixels':[2016,57311,17726],'labels':['baseline','cumulative'],'compile_flags':pm['compile_flags'],'monthly_variables':variables,'experiments':{},'spinup':4500,'years':[-2650,1850],'final_window':[1351,1850],'observers_included':False}
archive=git('archive',commit,'src','include','par','Makefile','VERSION')
for label in m['labels']:
 build=OUT/'builds'/label;assert not build.exists();build.mkdir(parents=True)
 with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(build)
 shutil.copy2(ROOT/'Makefile.inc',build/'Makefile.inc');(build/'bin').mkdir(exist_ok=True)
 if label=='cumulative':(build/'src/soil/infil_perc.c').write_text(after)
 item={'source_sha256':sha(build/'src/soil/infil_perc.c'),'configs':{}}
 for pixel in m['pixels']:
  old=prior/'runs/observer_current'/f'pixel{pixel}';folder=OUT/'runs'/label/f'pixel{pixel}';folder.mkdir(parents=True)
  c=json.loads((old/'config.json').read_text())
  def redirect(v):
   if isinstance(v,dict):return {k:redirect(x) for k,x in v.items()}
   if isinstance(v,list):return [redirect(x) for x in v]
   return v.replace(str(old),str(folder)) if isinstance(v,str) else v
  c=redirect(c);c['sim_name']=f'R13 pulse runoff {label}, pixel {pixel}'
  c['output'] += [{'id':v,'file':{'fmt':'raw','name':str(folder/f'{v}.bin')}} for v in variables]
  assert c['fail_on_balance'] and c['nspinup']==4500 and c['random_seed']==2
  (folder/'config.json').write_text(json.dumps(c,indent=2)+'\n');item['configs'][str(pixel)]=sha(folder/'config.json')
 m['experiments'][label]=item
(OUT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
print('Prepared matched baseline/cumulative builds and six cold starts; only candidate removes the pulse reset.')
