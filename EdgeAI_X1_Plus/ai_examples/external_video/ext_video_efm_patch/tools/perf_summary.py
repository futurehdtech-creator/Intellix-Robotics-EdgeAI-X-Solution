#!/usr/bin/env python3
"""Summarize original or instrumented frames.jsonl; wall FPS requires wall seconds."""
import argparse,json,statistics
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('jsonl',type=Path);p.add_argument('--wall-seconds',type=float);a=p.parse_args()
rows=[json.loads(s) for s in a.jsonl.read_text().splitlines() if s.strip()]
if not rows:raise SystemExit('No frame records')
print('frames=',len(rows),'efm_submitted=',sum(r.get('efm_submitted',False) for r in rows))
if a.wall_seconds:
 if a.wall_seconds<=0:raise SystemExit('wall seconds must be positive')
 print('wall_s=',a.wall_seconds,'wall_fps=',len(rows)/a.wall_seconds)
span=(rows[-1]['source_pts_ns']-rows[0]['source_pts_ns'])/1e9
print('source_span_s=',span,'source_interval_fps=',(len(rows)-1)/span if span>0 else None)
def stats(name,v):
 v=sorted(v);print(name,'samples=',len(v),'avg_ms=',statistics.mean(v),'p50_ms=',statistics.median(v),'p95_ms=',v[max(0,int(.95*len(v)+.999999)-1)],'min_ms=',v[0],'max_ms=',v[-1])
for k in sorted({k for r in rows for k in r.get('timing_ms',{})}):stats(k,[r['timing_ms'][k] for r in rows if k in r.get('timing_ms',{})])
v=[r['process_ms'] for r in rows if 'process_ms' in r]
if v:
 stats('legacy_process_ms',v);print('reciprocal_process_interval_rate=',len(v)*1000/sum(v),'(not pipeline FPS or NVP FPS; parallel process interval includes queue latency)')
