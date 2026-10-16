from pathlib import Path
import hashlib,html,json
OUT=Path(__file__).resolve().parent;P=OUT/'plots'
m=json.loads((OUT/'manifest.json').read_text());groups=json.loads((P/'groups.json').read_text())
names=[f'pixel{p}_{g}_{w}.png' for p in m['pixels'] for g in groups for w in ('full','final500','difference')]+['impact_final500.png','run_completion.png']
assert sorted(x.name for x in P.glob('*.png'))==sorted(names)
for name in names:assert (P/name).read_bytes().startswith(b'\x89PNG\r\n\x1a\n')
assert not list(P.glob('*.pdf'))
manifest=json.loads((P/'manifest.json').read_text());manifest['figures']=[{'name':name,'sha256':hashlib.sha256((P/name).read_bytes()).hexdigest()} for name in names];manifest['png_count']=len(names)
(P/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
page=['<!doctype html><html lang="en"><meta charset="utf-8"><title>R13 pulse runoff: three-pixel impact</title><style>body{font:16px system-ui;max-width:1450px;margin:2rem auto;padding:0 1rem;color:#18232f}img{width:100%;height:auto}figure{margin:1rem 0 2rem}summary{cursor:pointer;font-weight:600;padding:.8rem;background:#edf2f6}nav a{margin-right:1rem}.note{background:#edf5f8;padding:1rem}a{color:#00699b}</style><h1>R13: cumulative runoff across infiltration pulses</h1>',
'<p class="note">Matched baseline and corrected source; six strict cold starts with 4500 spinup years plus 1850. Only the corrected version removes the per-pulse lrunoff reset. Both include WA_MAX=5000 mm and the latest lateral-runoff output correction. Solid blue: baseline. Dashed orange: cumulative runoff. Every value uses whole-cell area.</p>',
'<p><a href="../REPORT.md">Report</a> · <a href="../comparison_final500.csv">Final-500 differences</a> · <a href="annual_series.csv">Annual data</a> · <a href="manifest.json">Plot provenance</a></p>',
'<figure><a href="impact_final500.png"><img src="impact_final500.png" alt="Final-500 impact overview"></a></figure>',
'<details><summary>Run completion</summary><img loading="lazy" src="run_completion.png" alt="All six runs passed"></details>',
'<nav>'+''.join(f'<a href="#pixel{p}">Pixel {p}</a>' for p in m['pixels'])+'</nav>']
for pixel in m['pixels']:
 page.append(f'<h2 id="pixel{pixel}">Pixel {pixel}</h2>')
 for group in groups:
  title=html.escape(group.replace('_',' ').title());page.append(f'<details><summary>{title}: full run, final 500 years, differences</summary>')
  for window in ('full','final500','difference'):
   name=f'pixel{pixel}_{group}_{window}.png';page.append(f'<figure><a href="{name}"><img loading="lazy" src="{name}" alt="{pixel} {title} {window}"></a><figcaption>{window}: <a href="{name}">open PNG</a></figcaption></figure>')
  page.append('</details>')
page.append('<p>Native monthly leaching, drainage and PERC outputs are summed into calendar years. PERC bands are separate layer-interface fluxes, not additive net profile export. Seepage is groundwater recharge. No daily water-table or stand-specific nitrate outputs were collected. These tests do not assess equilibrium.</p></html>')
(P/'index.html').write_text('\n'.join(page)+'\n')
print(f'Created gallery with {len(names)} PNG figures: {P/"index.html"}')
