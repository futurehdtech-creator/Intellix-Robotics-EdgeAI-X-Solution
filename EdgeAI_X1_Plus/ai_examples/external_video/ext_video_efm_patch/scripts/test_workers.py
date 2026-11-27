#!/usr/bin/env python3
"""Check worker races and actual ARM64 pixel instructions; no hardware claims."""
import hashlib,json,os,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def run(cmd,**kwargs):
 p=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=60,**kwargs)
 if p.returncode:raise RuntimeError(str(cmd)+'\n'+p.stdout+p.stderr)
 return p

def main():
 for d in ['build/host','build/logs','build/validation']:(R/d).mkdir(parents=True,exist_ok=True)
 report=R/'build/validation/worker_sanitizers.json';report.write_text('{"passed":false}\n')
 env=os.environ.copy();env['TSAN_OPTIONS']='halt_on_error=1'
 runs=[]
 for test in ['test_pipeline','test_prefetch','test_h264_guard']:
  exe=R/'build/host'/(test+'_tsan_nopie')
  cmd=['c++','-std=c++17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=thread','-fno-pie','-no-pie','-pthread','-I'+str(R/'source'),R/'tests'/(test+'.cpp'),'-o',exe]
  run(cmd)
  # Per-process setarch -R avoids sanitizer startup address conflicts without
  # changing host-wide settings. Some container ASLR mappings conflict with TSan before main. Retry only
  # that exact runtime startup failure; never retry a detected data race.
  for attempt in range(8):
   p=subprocess.run(['setarch','x86_64','-R',str(exe)],env=env,capture_output=True,text=True,timeout=20)
   if p.returncode and 'FATAL: ThreadSanitizer: unexpected memory mapping' in p.stderr:continue
   break
  (R/'build/logs'/(test+'_tsan.log')).write_text(p.stdout+p.stderr)
  if p.returncode:raise RuntimeError(p.stdout+p.stderr)
  runs.append({'test':test,'process_aslr_disabled':True,'attempts':attempt+1,'stdout':p.stdout.strip(),'stderr':p.stderr,'elf_sha256':sha(exe)})
 files=[p for d in ['source','tests'] for p in (R/d).glob('*') if p.is_file()]
 report.write_text(json.dumps({'passed':True,'scope':'host worker concurrency with ThreadSanitizer, no target NN or IAV hardware','runs':runs,'source_hashes':{str(p.relative_to(R)):sha(p) for p in files}},indent=2)+'\n')
 report=R/'build/validation/neon_emulation.json';report.write_text('{"passed":false}\n')
 tc=os.environ.get('TOOLCHAIN_PREFIX') or os.environ.get('TC')
 qemu=os.environ.get('QEMU_AARCH64')
 if not tc or not qemu:raise RuntimeError('Set TOOLCHAIN_PREFIX and QEMU_AARCH64 (legacy TC is also accepted)')
 runs=[]
 for test in ['test_fast_pixels','test_efm_pixels','test_rgbx_pack','test_fast_tensor']:
  exe=R/'build/host'/(test+'_arm64')
  run([tc+'g++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-march=armv8-a','-static','-I'+str(R/'source'),R/'tests'/(test+'.cpp'),'-o',exe])
  p=run([qemu,'-cpu','cortex-a53',exe])
  runs.append({'test':test,'test_elf_sha256':sha(exe),'stdout':p.stdout})
 files=[R/'tests/test_fast_tensor.cpp',R/'tests/test_fast_pixels.cpp',R/'tests/test_efm_pixels.cpp',R/'tests/test_rgbx_pack.cpp']+list((R/'source').glob('*.hpp'))
 report.write_text(json.dumps({'passed':True,'scope':'ARM64 executables under QEMU cortex-a53; not board testing or a hardware speed measurement','command':'qemu-aarch64 -cpu cortex-a53 build/host/TEST_arm64','runs':runs,'source_hashes':{str(p.relative_to(R)):sha(p) for p in files}},indent=2)+'\n')
 print('PASS: host worker ThreadSanitizer and actual ARM64 NEON cached/mapped EFM correctness')
if __name__=='__main__':main()
