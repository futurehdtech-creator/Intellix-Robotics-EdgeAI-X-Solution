#!/usr/bin/env python3
"""Hardware-free regression: actual EFM guard with wrapped I/O, shell propagation, patch launch."""
import hashlib,json,os,shutil,subprocess,tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1]
BASE_VALUE=os.environ.get('BASE_PACKAGE_ROOT')
SDK_VALUE=os.environ.get('SDK_ROOT') or os.environ.get('SDK')
if not BASE_VALUE or not SDK_VALUE:raise RuntimeError('Set BASE_PACKAGE_ROOT and SDK_ROOT before regression testing (legacy SDK is also accepted)')
BASE=Path(BASE_VALUE);SDK=Path(SDK_VALUE)
REPO=R.parents[2]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def run(cmd,**kw):
 p=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,**kw)
 if p.returncode:raise RuntimeError(str(cmd)+'\n'+p.stdout+'\n'+p.stderr)
 return p

def main():
 for d in ['build/host','build/logs','build/validation']:(R/d).mkdir(parents=True,exist_ok=True)
 report=R/'build/validation/regression.json';report.write_text('{"passed":false}\n')
 ea=SDK/'packages/eazyai';sys=SDK/'out/amba_out/cv72_gage/sysroot/usr/include'
 inc=[R/'source',ea/'inc',ea/'postprocess/inc',ea/'io/inc',ea/'inference/inc',sys,sys/'generic-header',sys/'ambvideo-header',sys/'board',sys/'libiav-efm']
 exe=R/'build/host/test_efm_attach'
 run(['c++','-std=c++17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-D__fp16=_Float16']+['-I'+str(p) for p in inc]+[R/'tests/test_efm_attach.cpp','-Wl,--wrap=open','-Wl,--wrap=ioctl','-o',exe])
 p=run([exe]);(R/'build/logs/efm_attach_test.log').write_text(p.stdout+p.stderr)
 result={'efm_guard':p.stdout.strip(),'hardware_io':'wrapped open(/dev/iav)->/dev/null and mocked SDK/ioctl; no board access','board_tested':False}
 with tempfile.TemporaryDirectory(prefix='efm_env_test_') as tmp:
  root=Path(tmp);pkg=root/'pkg';(pkg/'config').mkdir(parents=True);(pkg/'resources').mkdir()
  source=REPO/'deploy/deploy_cv75/dist/cv75_1080p_model_suite_20261102/single/yolo26s_face_mosaic_416'
  shutil.copy2(source/'prepare_video.sh',pkg/'prepare_video.sh');shutil.copy2(source/'config/video.env',pkg/'config/video.env')
  (pkg/'resources/video.lua').write_text('-- fake default resource for shell test\n');(pkg/'resources/custom.lua').write_text('-- fake custom resource\n')
  (pkg/'preflight.sh').write_text('#!/bin/sh\nexit 0\n');(pkg/'preflight.sh').chmod(0o755)
  stubs=root/'bin';stubs.mkdir();log=root/'commands.jsonl'
  for name in ['id','test_encode','test_mempart']:
   path=stubs/name
   path.write_text('#!/usr/bin/python3\nimport os,sys,json\nif os.path.basename(sys.argv[0])=="id":print(0)\nelse:\n with open(os.environ["TRACE_LOG"],"a") as f:f.write(json.dumps([os.path.basename(sys.argv[0])]+sys.argv[1:])+"\\n")\n');path.chmod(0o755)
  env=os.environ.copy();env.pop('RESOURCE_CFG',None);env.pop('RAW_PASSTHROUGH',None);env['PATH']=str(stubs)+':'+env['PATH'];env['TRACE_LOG']=str(log)
  run(['/bin/sh','-c','RESOURCE_CFG=./resources/custom.lua RAW_PASSTHROUGH=1\n./prepare_video.sh --takeover'],cwd=pkg,env=env)
  separate=[json.loads(s) for s in log.read_text().splitlines()];log.write_text('')
  run(['/bin/sh','-c','RESOURCE_CFG=./resources/custom.lua RAW_PASSTHROUGH=1 ./prepare_video.sh --takeover'],cwd=pkg,env=env)
  inline=[json.loads(s) for s in log.read_text().splitlines()]
  assert not any('-B' in c for c in separate) and any('-B' in c for c in inline)
  assert any('./resources/custom.lua' in c for c in inline)
  result['environment_propagation']={'separate_unexported_assignment_starts_B':False,'inline_assignment_starts_B':True,'all_resource_commands_stubbed':True}
 with tempfile.TemporaryDirectory(prefix='efm_patch_launch_') as tmp:
  tmp=Path(tmp);root=tmp/'patch';(root/'bin').mkdir(parents=True);(root/'config').mkdir()
  shutil.copy2(R/'templates/run_patch.sh',root/'run.sh')
  for name in ['ext_video_efm','probe_efm']:
   f=root/'bin'/name;f.write_text('#!/usr/bin/python3\nimport json,sys\nprint(json.dumps(sys.argv[1:]))\n');f.chmod(0o755)
  for chip in ['cv72','cv75']:
   original=BASE/'dist'/f'{chip}_ext_video_efm_20261118_v1';base=tmp/chip;shutil.copytree(original/'config',base/'config');shutil.copy2(original/'manifest.json',base/'manifest.json')
   (root/'config/platform.env').write_text('BASE_MANIFEST_SHA256='+sha(base/'manifest.json')+'\n')
   assert json.loads(run([root/'run.sh','--base-package',base,'probe','--stream','1']).stdout)==['--stream','1']
   actual=json.loads(run([root/'run.sh','--base-package',base,'run','--model','yolo26s_det_416','--source','rtsp://example.invalid/test','--stream','1','--frames','2','--save-decoded-nv12','--save-nv12','--efm-verify-copy','1','--decode-ahead','0','--color-format','rgb','--copy-mode','bulk','--efm-me','cached','--pipeline','serial','--queue-depth','2','--out-dir',tmp/(chip+'_out'),'--model-file',original/'models/yolo26s_det_416.bin']).stdout.splitlines()[-1])
   assert '--decoded-output' in actual and '--decoded-metadata' in actual and '--raw-output' in actual and actual[actual.index('--efm-verify-copy')+1]=='1'
   assert actual[actual.index('--efm')+1]=='1' and actual[actual.index('--stream')+1]=='1' and '--task' in actual and actual[actual.index('--pipeline')+1]=='serial' and actual[actual.index('--queue-depth')+1]=='2' and actual[actual.index('--efm-me')+1]=='cached' and actual[actual.index('--copy-mode')+1]=='bulk' and actual[actual.index('--decode-ahead')+1]=='0' and actual[actual.index('--color-format')+1]=='rgb'
  (root/'config/platform.env').write_text('BASE_MANIFEST_SHA256='+'0'*64+'\n')
  p=subprocess.run([str(root/'run.sh'),'--base-package',str(base),'list'],capture_output=True,text=True);assert p.returncode!=0 and 'target or version mismatch' in p.stderr
 result['patch_launcher']={'targets':2,'probe_forwarded':True,'efm_args_forwarded':True,'wrong_base_rejected':True}
 changed=[p.name for p in (R/'source').glob('*') if not (BASE/'source'/p.name).exists() or sha(p)!=sha(BASE/'source'/p.name)]
 assert set(changed)=={'main.cpp','efm_sink.hpp','efm_state.hpp','probe_efm.cpp','model.hpp','perf.hpp','color_resize.hpp','fast_pixels.hpp','gst_reader.hpp','pipeline.hpp','prepared_input.hpp','render.hpp','result.hpp','efm_pixels.hpp','frame_prefetch.hpp','fast_tensor.hpp','software_decoder.hpp','rtsp_input.hpp','h264_guard.hpp','h264_buffer.hpp','h264_slice.hpp'},changed
 result['changed_source_files']=changed;result['algorithm_change']='Cached-source two-stage EFM ME generation, contiguous copy, detailed wall/CPU timing; v1.4 pipeline and contracts retained; v1.10 adds a minimal SPS/PPS/slice-header reader that proves reference-picture frame_num continuity before the decoder'
 result['source_hashes']={str(p.relative_to(R)):sha(p) for d in ['source','templates','tests'] for p in sorted((R/d).glob('*')) if p.is_file()}
 result['passed']=True;report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
