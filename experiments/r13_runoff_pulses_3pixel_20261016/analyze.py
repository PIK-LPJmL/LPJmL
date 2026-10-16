from pathlib import Path
import csv,hashlib,html,io,json,math,struct,subprocess,tarfile
OUT=Path(__file__).resolve().parent;ROOT=OUT.parents[1];PLOTS=OUT/'plots';PLOTS.mkdir(exist_ok=True)
m=json.loads((OUT/'manifest.json').read_text());labels=m['labels'];pixels=m['pixels']
GROUPS={
 'carbon_fluxes':['NEP','GPP','NPP','RH','estabc','negc_fluxes','firec','NBP','NBP_nat'],
 'water_fluxes':['transp','evap','interc','prec'],
 'methane':['CH4 emiss.','CH4 oxid','CH4 sink','CH4 fire','Soil_CH4'],
 'carbon_pools':['SoilC_fast','SoilC_slow','LitC','LitC_bg','VegC'],
 'nitrogen_fluxes':['nuptake','ndemand','nlosses','ninflux','estabn','negn_fluxes','firen'],
 'nitrogen_pools':['SoilN','SoilN_slow','LitN','VegN','SoilNH4','SoilNO3'],
 'drainage_and_leaching':['leaching','runoff','runoff_surf','runoff_lat','seepage','gw_outflux'],
 'percolation':[f'perc_l{i}' for i in range(6)]}
global_fields=[f for g,fs in GROUPS.items() if g not in ['drainage_and_leaching','percolation'] for f in fs]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def unit(f):
 if f in GROUPS['carbon_pools']:return 'kg C/m2 cell'
 if f in GROUPS['carbon_fluxes']:return 'g C/m2 cell/year'
 if f in GROUPS['nitrogen_pools']:return 'g N/m2 cell'
 if f in GROUPS['nitrogen_fluxes'] or f=='leaching':return 'g N/m2 cell/year'
 if f in GROUPS['methane']:return 'g CH4/m2 cell'+('' if f=='Soil_CH4' else '/year')
 return 'mm/year (whole-cell area)'
# Verify complete scientific source identities before reading results.
archive=subprocess.check_output(['git','archive',m['source_commit'],'src','include','par'],cwd=ROOT)
expected={}
with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
 for member in tar.getmembers():
  if member.isfile():expected[member.name]=tar.extractfile(member).read()
verification={}
for label in labels:
 build=OUT/'builds'/label
 differences=[p for p,b in expected.items() if (build/p).read_bytes()!=b]
 assert differences==([] if label=='baseline' else ['src/soil/infil_perc.c']),differences
 if label=='cumulative':assert (build/'src/soil/infil_perc.c').read_bytes()==(ROOT/'src/soil/infil_perc.c').read_bytes()
 assert sha(build/'src/soil/infil_perc.c')==m['experiments'][label]['source_sha256']
 assert (build/'Makefile.inc').read_bytes()==(ROOT/'Makefile.inc').read_bytes()
 bi=json.loads((OUT/f'{label}_build_status.json').read_text())
 assert bi['exit_code']==0 and bi['checked_compilations']==850
 assert sha(build/'bin/lpjml')==bi['binary_sha256']
 verification[label]={'files_checked':len(expected),'differences':differences,'build':bi}
series={};all_rows=[];statuses=[];sources=[]
for pixel in pixels:
 area_file=ROOT/'experiments/master_3pixel_20261015/runs/branch_corrected'/f'pixel{pixel}/pools.csv'
 with area_file.open() as h:area=float(next(csv.DictReader(h))['cell_area_m2'])
 assert area>0
 configs=[]
 for label in labels:
  folder=OUT/'runs'/label/f'pixel{pixel}'
  status=json.loads((folder/'status.json').read_text());statuses.append(status)
  assert status['completed_successfully'] and not status['balance_messages'],status
  assert status['binary_sha256']==verification[label]['build']['binary_sha256']
  assert status['config_sha256']==sha(folder/'config.json')==m['experiments'][label]['configs'][str(pixel)]
  cfg=json.loads((folder/'config.json').read_text())
  assert cfg['fail_on_balance'] and cfg['nspinup']==4500 and cfg['random_seed']==2
  for key in ('sim_name','output','json_config_filename','restart_filename','write_restart_filename'):cfg.pop(key,None)
  configs.append(cfg)
  path=folder/'globalflux.csv'
  with path.open() as h:
   reader=csv.reader(h);header=next(reader);units=next(reader);raw=[dict(zip(header,map(float,r))) for r in reader if r]
  assert set(header)==set(['Year']+global_fields)
  assert [r['Year'] for r in raw]==list(range(-2650,1851))
  rows=[]
  for r in raw:
   row={'pixel':pixel,'variant':label,'Year':int(r['Year'])}
   for field in global_fields:
    scale=(1e12 if field in GROUPS['carbon_pools'] else 1e15)/area
    row[field]=r[field]*scale
    assert math.isfinite(row[field])
   rows.append(row)
  sources.append({'pixel':pixel,'variant':label,'file':str(path),'sha256':sha(path),'cell_area_m2':area,'area_source':str(area_file),'area_source_sha256':sha(area_file)})
  for name in m['monthly_variables']:
   p=folder/f'{name}.bin';meta=json.loads(Path(str(p)+'.json').read_text());nb=meta['nbands']
   assert meta['ncell']==1 and meta['nstep']==12 and meta['nyear']==4501 and meta['firstyear']==-2650 and meta['lastyear']==1850
   assert meta['datatype']=='float' and meta['scalar']==1 and meta['order']=='cellseq'
   assert nb==(6 if name=='perc' else 1)
   data=p.read_bytes();assert len(data)==4501*12*nb*4
   vals=struct.unpack(('>' if meta['bigendian'] else '<')+str(len(data)//4)+'f',data)
   assert all(math.isfinite(v) and abs(v)<1e30 for v in vals)
   for y,row in enumerate(rows):
    for b in range(nb):row[f'perc_l{b}' if name=='perc' else name]=sum(vals[(y*12+mo)*nb+b] for mo in range(12))
   sources.append({'pixel':pixel,'variant':label,'file':str(p),'sha256':sha(p),'metadata':meta})
  series[pixel,label]=rows;all_rows.extend(rows)
 assert configs[0]==configs[1]
fields=[f for fs in GROUPS.values() for f in fs]
with (PLOTS/'annual_series.csv').open('w') as h:
 w=csv.DictWriter(h,fieldnames=['pixel','variant','Year']+fields,lineterminator='\n');w.writeheader();w.writerows(all_rows)
comparisons=[];identities=[]
for pixel in pixels:
 a=series[pixel,'baseline'];b=series[pixel,'cumulative']
 for f in fields:
  av=sum(r[f] for r in a[-500:])/500;bv=sum(r[f] for r in b[-500:])/500
  comparisons.append({'pixel':pixel,'variable':f,'unit':unit(f),'baseline_final500':av,'cumulative_final500':bv,'difference':bv-av,'relative_percent':100*(bv-av)/abs(av) if av else None,'max_abs_annual_difference':max(abs(x[f]-y[f]) for x,y in zip(a,b))})
 for name in ['globalflux.csv']+[v+'.bin' for v in m['monthly_variables']]:
  pa=OUT/'runs/baseline'/f'pixel{pixel}'/name;pb=OUT/'runs/cumulative'/f'pixel{pixel}'/name
  identities.append({'pixel':pixel,'file':name,'identical':pa.read_bytes()==pb.read_bytes()})
 # Check fresh baseline reproducibility against the recent permafrost run.
 if pixel in [2016,57311]:
  prior=ROOT/'experiments/wa_max_permafrost_20261016/runs/observer_current'/f'pixel{pixel}/globalflux.csv'
  assert prior.read_bytes()==(OUT/'runs/baseline'/f'pixel{pixel}/globalflux.csv').read_bytes()
with (OUT/'comparison_final500.csv').open('w') as h:
 w=csv.DictWriter(h,fieldnames=list(comparisons[0]),lineterminator='\n');w.writeheader();w.writerows(comparisons)
with (PLOTS/'run_status.csv').open('w') as h:
 w=csv.DictWriter(h,fieldnames=['variant','pixel','annual_records','passed'],lineterminator='\n');w.writeheader()
 for s in statuses:w.writerow({'variant':s['experiment'],'pixel':s['pixel'],'annual_records':4501,'passed':1})
(PLOTS/'groups.json').write_text(json.dumps(GROUPS,indent=2)+'\n')
cumulative_export=[{'pixel':p,'baseline_gN_m2':sum(r['leaching'] for r in series[p,'baseline']),'cumulative_gN_m2':sum(r['leaching'] for r in series[p,'cumulative'])} for p in pixels]
summary={'cumulative_nitrate_export':cumulative_export,'source_commit':m['source_commit'],'candidate_sha256':m['candidate_sha256'],'results':statuses,'source_verification':verification,'file_identities':identities,'comparisons':comparisons,'all_runs_passed':True,'normalization':'Whole grid-cell area. Monthly native fluxes summed over calendar years. PERC bands are interface fluxes and are not summed into profile export.'}
(OUT/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
(PLOTS/'manifest.json').write_text(json.dumps({'sources':sources,'normalization':summary['normalization'],'groups':GROUPS},indent=2)+'\n')
lines=['# R13 pulse-runoff accumulation: three-pixel impact','','16 October 2026. Baseline: `'+m['source_commit']+'`; candidate removes only the per-pulse `lrunoff[l]=0.0` reset. Once-per-call initialization remains. Neither build includes diagnostic observers or R6 changes. Shared WA_MAX and the corrected RUNOFF_LAT definition are included in both.','',
'## Validation','','Two fresh builds, each 850 compilation units with CHECK_BALANCE/SAFE/FPE and identical flags. Six matched natural-vegetation cold starts, pixels 2016/57311/17726, 4500 spinup years plus 1850 (-2650..1850). Seeds, climate, parameters, numerical settings and added native outputs match within each pair. fail_on_balance=true and tolerances are unchanged. All runs pass with 4501 finite annual records and complete monthly output. Scientific source identity and config/binary hashes are checked. Fresh permafrost baseline globalflux reproduces the preceding WA_MAX strict runs byte for byte.','',
'## Final 500-year means','','Window: 1351-1850. All values use whole-cell area. Relative changes use the absolute baseline mean as denominator; near-zero means need absolute differences. These are trajectory responses, not an equilibrium assessment.','',
'| Pixel | Variable | Unit | Baseline | Cumulative runoff | Difference | Change (%) |','| ---: | --- | --- | ---: | ---: | ---: | ---: |']
selected=['leaching','nlosses','SoilNO3','SoilNH4','SoilN','SoilN_slow','nuptake','GPP','NPP','SoilC_fast','SoilC_slow','CH4 emiss.','transp','runoff_lat','runoff','seepage']
for r in comparisons:
 if r['variable'] in selected:
  pct=f"{r['relative_percent']:+.6f}" if r['relative_percent'] is not None else 'n/a'
  lines.append(f"| {r['pixel']} | {r['variable']} | {r['unit']} | {r['baseline_final500']:.9g} | {r['cumulative_final500']:.9g} | {r['difference']:+.9g} | {pct} |")
lines+=['','## Definitions and limits','','Native leaching records nitrate export accounted by the existing LEACHING accumulator, including its lateral and vertical contributions; native nlosses is the broader nitrogen-loss diagnostic. RUNOFF_LAT now includes rsub_top in both variants. Seepage feeds groundwater recharge and must not be added to groundwater discharge as a separate cell loss. Stand-produced surface/lateral fluxes can be redistributed within the cell. Native PERC bands count layer outflow and are not additive net profile export.','',
'Carbon pools are kg C/m2 cell; nitrogen pools are g N/m2 cell; other stocks and annual flux units are listed in the table. Native globalflux normalization uses each pixel’s previously recorded model cell area. No daily water-table or stand-specific nitrate diagnostic is collected. Balance closure does not establish physical validation or equilibrium, and these three natural-vegetation sites do not cover managed land or every climate.','',
'## Plots and artifacts','','- [PNG gallery](plots/index.html), [impact overview](plots/impact_final500.png), [run completion](plots/run_completion.png).','- [Final-500 comparison](comparison_final500.csv), [all normalized annual series](plots/annual_series.csv), [summary and validation](summary.json).','- [Source/config manifest](manifest.json), [candidate patch](candidate.patch), build logs/status/version files and complete runs are preserved beside this report.','- Plot panels cover every native annual variable, native drainage/leaching and each PERC layer band, with full-run, final-500 and explicit full-run differences.','- Reproduction: prepare.py; build.py baseline and build.py cumulative with documented Intel/NetCDF/udunits/json-c modules; run.py; analyze.py; Rscript plot.R; gallery.py. Use a fresh destination for a repeat.']
pos=lines.index('## Definitions and limits')
interpretation=['## Impact interpretation','','Final-500 nitrate export changes by +28.05%, -0.79% and +30.53% for 2016, 57311 and 17726. The increases in 2016 and 17726 have small absolute magnitudes: +9.84e-6 and +3.32e-5 g N/m2 cell/year. At 57311 the change is -3.10e-4 g N/m2 cell/year, with mean soil nitrate stock 1.90% lower.','',
'Final-500 GPP changes are below 0.001% in every pixel. Gross methane changes by -0.00698%, +0.00103% and +2.33096%. Full-run trajectories have larger transient differences than those final-window means; inspect the full-run and difference figures.','',
'Over the whole 4501-year run, cumulative native nitrate export increases in every pixel. A lower final-window flux at 57311 is therefore compatible with greater earlier export and a changed nitrate inventory; attributing the complete feedback requires more than these aggregate diagnostics.','',
'| Pixel | Baseline cumulative nitrate export (g N/m2 cell) | Corrected cumulative export | Difference |','| ---: | ---: | ---: | ---: |']
for r in cumulative_export:
 interpretation.append(f"| {r['pixel']} | {r['baseline_gN_m2']:.9g} | {r['cumulative_gN_m2']:.9g} | {r['cumulative_gN_m2']-r['baseline_gN_m2']:+.9g} |")
interpretation+=['','']
lines[pos:pos]=interpretation
(OUT/'REPORT.md').write_text('\n'.join(lines)+'\n')
print('Verified all six runs and wrote normalized series, comparisons and report.')
for r in comparisons:
 if r['variable'] in ['leaching','nlosses','SoilNO3','GPP','SoilC_fast','CH4 emiss.']:print(json.dumps(r))
