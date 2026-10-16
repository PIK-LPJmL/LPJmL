from pathlib import Path
import csv,hashlib,io,json,math,re,subprocess,tarfile
OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[1]
m=json.loads((OUT/'manifest.json').read_text())
build=OUT/'builds/observer_current'
archive=subprocess.check_output(['git','archive',m['source_commit'],'src','include','par'],cwd=ROOT)
expected={}
with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
 for member in tar.getmembers():
  if member.isfile():expected[member.name]=tar.extractfile(member).read()
differences=[p for p,d in expected.items() if (build/p).read_bytes()!=d]
assert differences==['src/soil/infil_perc.c'],differences
active=(ROOT/'src/soil/infil_perc.c').read_text()
observed=(build/'src/soil/infil_perc.c').read_text()
stripped='\n'.join(l for l in observed.splitlines() if 'r13_' not in l)
assert re.sub(r'\s+','',stripped)==re.sub(r'\s+','',active)
assert hashlib.sha256(active.encode()).hexdigest()==m['active_infil_perc_sha256']
assert (build/'Makefile.inc').read_bytes()==(ROOT/'Makefile.inc').read_bytes()
assert (build/'src/soil/r13_observer.h').read_bytes()==(OUT/'observer.h').read_bytes()
verification={'files_compared_to_commit':len(expected),'differences':differences,'observer_removal_preserves_scientific_source':True,'same_numerical_configs':True,'binary_sha256':hashlib.sha256((build/'bin/lpjml').read_bytes()).hexdigest(),'observer_header_sha256':hashlib.sha256((OUT/'observer.h').read_bytes()).hexdigest()}
assert verification['binary_sha256']==m['experiments']['observer_current']['binary_sha256']
results=[];stats=[]
for pixel in m['pixels']:
 f=OUT/'runs/observer_current'/f'pixel{pixel}'
 status=json.loads((f/'status.json').read_text())
 assert status['completed_successfully'] and not status['balance_messages'],status
 assert status['binary_sha256']==verification['binary_sha256']
 assert status['config_sha256']==m['experiments']['observer_current']['configs'][str(pixel)]
 config=json.loads((f/'config.json').read_text())
 old=json.loads((ROOT/'experiments/r10_runoff_neg_20261015/runs/observer_current'/f'pixel{pixel}/config.json').read_text())
 for c in (config,old):
  for key in ('sim_name','output','json_config_filename','restart_filename','write_restart_filename'):c.pop(key,None)
 assert config==old
 lines=(f/'run.log').read_text().splitlines()
 calls=[x.split() for x in lines if x.startswith('R13_CALLS ')]
 assert len(calls)==1
 parsed=[]
 for line in lines:
  if not line.startswith('R13_LAYER '):continue
  parts=line.split()
  assert len(parts)==13,parts
  _,layer,entries,above,above6,positive,negative,excess,wexcess,maxexcess,transferred,wtransfer,maxtransfer=parts
  r={'pixel':pixel,'layer':int(layer),'destination':f'layer{int(layer)+1}' if int(layer)<4 else 'runoff_out','branch_entries':int(entries),'entries_above_epsilon':int(above),'entries_above_1e_6_mm':int(above6),'positive_transfers':int(positive),'negative_transfers':int(negative),'excess_sum_stand_mm':float(excess),'excess_sum_cell_mm':float(wexcess),'max_excess_stand_mm':float(maxexcess),'transferred_sum_stand_mm':float(transferred),'transferred_sum_cell_mm':float(wtransfer),'max_transfer_stand_mm':float(maxtransfer)}
  assert r['negative_transfers']==0
  assert r['excess_sum_stand_mm']+1e-7>=r['transferred_sum_stand_mm']
  parsed.append(r);stats.append(r)
 assert [r['layer'] for r in parsed]==list(range(6))
 with (f/'globalflux.csv').open() as h:
  reader=csv.reader(h);header=next(reader);units=next(reader)
  rows=[list(map(float,r)) for r in reader if r]
 assert [r[0] for r in rows]==list(range(-2650,1851))
 assert all(math.isfinite(v) for r in rows for v in r)
 initial=[x.split() for x in lines if x.startswith('R13_INITIAL_WA ')]
 assert len(initial)==1 and float(initial[0][1])==5000
 assert not any(x.startswith('R13_SAMPLE ') for x in lines)
 result={'initial_wa_mm':float(initial[0][1]),'pixel':pixel,'annual_records':len(rows),'infil_perc_calls':int(calls[0][1]),'calls_with_overflow':int(calls[0][2]),'layer_events':sum(r['branch_entries'] for r in parsed),'above_epsilon_events':sum(r['entries_above_epsilon'] for r in parsed),'downward_cell_mm':sum(r['transferred_sum_cell_mm'] for r in parsed if r['layer']<4),'runoff_out_cell_mm':sum(r['transferred_sum_cell_mm'] for r in parsed if r['layer']>=4),'layers':parsed}
 result['downward_mean_cell_mm_per_year']=result['downward_cell_mm']/4501
 result['runoff_out_mean_cell_mm_per_year']=result['runoff_out_cell_mm']/4501
 result['overflow_call_percent']=100*result['calls_with_overflow']/result['infil_perc_calls']
 results.append(result)
with (OUT/'events.csv').open('w') as h:
 writer=csv.DictWriter(h,fieldnames=list(stats[0]),lineterminator="\n");writer.writeheader();writer.writerows(stats)
(OUT/'source_verification.json').write_text(json.dumps(verification,indent=2)+'\n')
(OUT/'summary.json').write_text(json.dumps({'source_commit':m['source_commit'],'epsilon_mm':1e-7,'results':results},indent=2)+'\n')

prior=ROOT/'experiments/r13_overflow_3pixel_20261016'
old=json.loads((prior/'summary.json').read_text())
comparison=[]
for r in results:
 b=next(x for x in old['results'] if x['pixel']==r['pixel'])
 assert r['above_epsilon_events']==0
 assert r['downward_cell_mm']==0
 paths=[prior/'runs/observer_current'/f"pixel{r['pixel']}"/'globalflux.csv', OUT/'runs/observer_current'/f"pixel{r['pixel']}"/'globalflux.csv']
 series=[]
 for path in paths:
  with path.open() as h:
   reader=csv.reader(h);columns=next(reader);next(reader)
   series.append([list(map(float,row)) for row in reader if row])
 assert len(series[0])==len(series[1])==4501
 final500=[]
 for i,name in enumerate(columns[1:],1):
  before=sum(row[i] for row in series[0][-500:])/500
  after=sum(row[i] for row in series[1][-500:])/500
  final500.append({'variable':name,'before_mean':before,'after_mean':after,'difference':after-before,'relative_percent':100*(after-before)/abs(before) if before else None})
 comparison.append({'pixel':r['pixel'],'before_overflow_entries':b['layer_events'],'after_overflow_entries':r['layer_events'],'before_above_epsilon':b['above_epsilon_events'],'after_above_epsilon':r['above_epsilon_events'],'before_runoff_out_cell_mm':b['runoff_out_cell_mm'],'after_runoff_out_cell_mm':r['runoff_out_cell_mm'],'max_after_transfer_stand_mm':max(x['max_transfer_stand_mm'] for x in r['layers']),'native_globalflux_byte_identical':paths[0].read_bytes()==paths[1].read_bytes(),'final500':final500})
(OUT/'comparison.json').write_text(json.dumps(comparison,indent=2)+'\n')
lines=['# Shared WA_MAX: permafrost overflow repeat','','16 October 2026. Scientific source commit: `'+m['source_commit']+'`.','',
'## Change','','WA_MAX=5000.0 mm is defined in include/soil.h and used by initsoil and both aquifer-overflow branches. Stand aquifer initialization now starts at its runtime capacity rather than 6000 mm. The separate cell groundwater stores and their initialization remain unchanged. This changes initial water inventory by -1000 stand mm, rather than exporting that water after initialization. Existing restart inventories are not rewritten.','',
'## Test protocol','','Fresh isolated observer build, 850 compilation units with CHECK_BALANCE/SAFE/FPE, fail_on_balance=true, unchanged tolerances. Pixels 2016 and 57311 each run 4500 spinup years plus 1850 (-2650 through 1850). Numerical configurations, forcing and seeds match the previous three-pixel overflow experiment. All 4501 annual records per pixel are checked for calendar and finite values. The observer records wa at the first infil_perc call, overflow branch entries, excess before deficit repair and actual transfer afterwards.','',
'All other scientific files match the recorded commit. Removing observer lines reconstructs active infil_perc token for token. No observer-off matched trajectory repeat is included. These are natural-vegetation cold starts, not restart migration, rice or a global test.','',
'## Results','','Both runs pass all strict checks. First-call wa is exactly 5000 mm in both pixels. Neither run has an overflow event above epsilon=1e-7 mm, and neither transfers water between layers through the final correction.','',
'| Pixel | Initial wa (mm) | Before entries | After entries | Events > 1e-7 mm, before → after | To runoff_out before (cell mm) | To runoff_out after (cell mm) | Maximum after transfer (stand mm) |','| ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |']
for r,c in zip(results,comparison):
 lines.append(f"| {r['pixel']} | {r['initial_wa_mm']:g} | {c['before_overflow_entries']:,} | {c['after_overflow_entries']:,} | {c['before_above_epsilon']} → {c['after_above_epsilon']} | {c['before_runoff_out_cell_mm']:.12g} | {c['after_runoff_out_cell_mm']:.12g} | {c['max_after_transfer_stand_mm']:.12g} |")
lines+=['','Entries include roundoff-scale excesses. Amounts are sums over all 4501 years, weighted by stand fraction for cell mm. The correction contribution to runoff_out is groundwater recharge, not immediate cell discharge. Before results come from the previous preserved overflow experiment at scientific commit 293092675.','',
'The initial large excess is eliminated. This does not disable the correction: subsequent physical aquifer overflow can still be routed when wa exceeds WA_MAX. Balance passes verify the changed cold starts; they do not establish equilibrium or a complete storage/head closure. The initial water table convention remains unchanged.','',
'## Native output comparison','','The initial water inventory changes, so byte-identical trajectories are not required. The companion comparison.json contains byte identity and final-500 means for every native annual variable; units are those of globalflux.csv.','',
'## Artifacts','','- [Summary](summary.json), [per-layer counters](events.csv), [before/after comparison](comparison.json).','- [Manifest](manifest.json), [source verification](source_verification.json), [build status](observer_current_build_status.json).','- [Observer patch](observer.patch), [observer helper](observer.h); complete logs, native annual outputs and configurations are preserved under runs/observer_current/pixel*/.','- Reproduce in a fresh directory with prepare.py, build.py observer_current, run.py observer_current and report.py, using the documented Intel/NetCDF/udunits/json-c modules.']
pos=lines.index('## Artifacts')
response=['Final-500 mean changes relative to the previous cold starts:','','| Pixel | GPP | Transpiration | Fast soil C | Slow soil C | Gross CH4 emissions |','| ---: | ---: | ---: | ---: | ---: | ---: |']
for c in comparison:
 values={v['variable']:v['relative_percent'] for v in c['final500']}
 response.append('| '+str(c['pixel'])+' | '+' | '.join(f"{values[k]:+.6f}%" for k in ['GPP','transp','SoilC_fast','SoilC_slow','CH4 emiss.'])+' |')
response+=['','These are whole-trajectory responses to changed initialization, not evidence of equilibrium.','']
lines[pos:pos]=response
(OUT/'REPORT.md').write_text('\n'.join(lines)+'\n')
for r,c in zip(results,comparison):
 print(json.dumps({k:v for k,v in r.items() if k!='layers'}))
 print(json.dumps({k:v for k,v in c.items() if k!='final500'}))
