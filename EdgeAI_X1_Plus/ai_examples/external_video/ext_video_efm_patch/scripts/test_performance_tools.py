"""Validate board speed runner/summary with argv stubs only, no board access."""
from pathlib import Path
import hashlib,json,os,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
def run(args,**kw):
 p=subprocess.run(list(map(str,args)),capture_output=True,text=True,**kw)
 if p.returncode:raise RuntimeError(p.stdout+p.stderr)
 return p.stdout

def main():
 report=R/'build/validation/performance_tools.json';report.write_text('{"passed":false}\n')
 with tempfile.TemporaryDirectory(prefix='speed_tools_') as tmp:
  tmp=Path(tmp)
  for label in ['v18','v19']:
   pkg=tmp/label;pkg.mkdir();exe=pkg/'run.sh'
   exe.write_text('''#!/usr/bin/python3
import json,sys
from pathlib import Path
a=sys.argv[1:]
assert '--save-nv12' not in a and '--save-decoded-nv12' not in a and '--efm-verify-copy' not in a
assert a[a.index('--pipeline')+1]=='parallel' and a[a.index('--frames')+1]=='60'
v=Path(sys.argv[0]).parent.name
out=Path(a[a.index('--out-dir')+1]);out.mkdir()
print('APP_VERSION unified-efm='+('v1.8-rtspfix1' if v=='v18' else 'v1.10-refguard1'))
print('PERF phase=final frames=60 wall_s=2.5 pipeline_fps='+('23' if v=='v18' else '23.1'))
print('PIPELINE prepared=60 inferred=60 output=60 dropped_pre_infer=0 slots=5')
print('completed frames=60 efm=1')
''');exe.chmod(0o755)
  results=tmp/'results'
  args=['sh',R/'tools/compare_board_speed.sh',tmp/'v18',tmp/'v19','BASE','rtsp://example.invalid/test','1',results,'60']
  run(args)
  result=json.loads(run(['python3',R/'tools/compare_board_speed.py',results]));assert result['passed'] and len(result['runs'])==6
  duplicate=subprocess.run(list(map(str,args)),capture_output=True,text=True);assert duplicate.returncode
  for i in [1,2,3]:
   p=results/f'v19_{i}.log';p.write_text(p.read_text().replace('pipeline_fps=23.1','pipeline_fps=20'))
  fail=subprocess.run(['python3',str(R/'tools/compare_board_speed.py'),str(results)],capture_output=True,text=True)
  assert fail.returncode==1 and not json.loads(fail.stdout)['passed']
  p=results/'v19_1.log';p.write_text(p.read_text()+'EFM_AUDIT verified=1\n')
  fail=subprocess.run(['python3',str(R/'tools/compare_board_speed.py'),str(results)],capture_output=True,text=True)
  assert fail.returncode and 'diagnostics enabled' in fail.stderr
 report.write_text(json.dumps({'passed':True,'board_access':False,'normal_flags_verified':True,'six_run_summary_verified':True,
  'overwrite_rejected':True,'regression_and_diagnostic_runs_rejected':True,
  'source_hashes':{str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [R/'tools/compare_board_speed.sh',R/'tools/compare_board_speed.py',R/'scripts/test_performance_tools.py']}},indent=2)+'\n')
 print('PASS: six normal-run argv stubs, no diagnostics, median summary, overwrite/regression/diagnostics rejection')
if __name__=='__main__':main()
