#!/usr/bin/env python3
"""Offline summary of the six normal-operation board A/B logs."""
import argparse,json,re,statistics
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('results',type=Path);p.add_argument('--max-regression-percent',type=float,default=3.0);a=p.parse_args()
if not 0<=a.max_regression_percent<100:p.error('regression percent must be 0..<100')
rows=[]
for version in ['v18','v19']:
 for repeat in [1,2,3]:
  file=a.results/f'{version}_{repeat}.log';text=file.read_text()
  final=[x for x in text.splitlines() if x.startswith('PERF phase=final ')]
  if len(final)!=1:raise SystemExit(f'{file}: require one final PERF record')
  values=dict(re.findall(r'([a-zA-Z0-9_]+)=([0-9.]+)',final[0]))
  if not re.search(r'completed frames=[1-9][0-9]* efm=1',text):raise SystemExit(f'{file}: not a completed EFM run')
  expected='v1.8' if version=='v18' else 'v1.10'
  if f'APP_VERSION unified-efm={expected}' not in text:raise SystemExit(f'{file}: application version mismatch')
  if 'EFM_AUDIT ' in text or 'DIAGNOSTICS ' in text:raise SystemExit(f'{file}: diagnostics enabled; invalid speed comparison')
  rows.append({'version':version,'repeat':repeat,'fps':float(values['pipeline_fps']),'frames':int(values['frames']),
               'stages_ms':{k:float(v) for k,v in values.items() if k.startswith('avg_')}})
med={v:statistics.median(x['fps'] for x in rows if x['version']==v) for v in ['v18','v19']}
ratio=med['v19']/med['v18']
result={'scope':'user-supplied board A/B logs; equal source/model/resources/load must be checked by operator',
        'medians_fps':med,'v19_over_v18':ratio,'regression_limit_percent':a.max_regression_percent,
        'passed':ratio>=1-a.max_regression_percent/100,'runs':rows}
print(json.dumps(result,indent=2));raise SystemExit(0 if result['passed'] else 1)
