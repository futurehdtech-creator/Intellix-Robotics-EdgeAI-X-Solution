#!/usr/bin/env python3
"""Seal small chip-pinned patches; no models/runtime and no old release mutations."""
import hashlib,json,os,re,shutil,subprocess,tarfile,tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1]
BASE_VALUE=os.environ.get('BASE_PACKAGE_ROOT')
if not BASE_VALUE:raise RuntimeError('Set BASE_PACKAGE_ROOT to the extracted base package directory')
BASE=Path(BASE_VALUE)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def needed(p):return re.findall(r'Shared library: \[([^]]+)\]',subprocess.check_output(['readelf','-d',str(p)],text=True))
def checksums(root):
 (root/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+str(p.relative_to(root))+'\n' for p in sorted(root.rglob('*')) if p.is_file() and p.name!='SHA256SUMS.txt'))
def seal(folder):
 out=R/'archives'/(folder.name+'.tar.gz')
 if out.exists():raise RuntimeError('Sealed archive already exists: '+str(out))
 with tarfile.open(out,'w:gz') as t:t.add(folder,arcname=folder.name)
 with tarfile.open(out) as t:
  count=0
  for m in t.getmembers():
   if m.isfile():
    count+=1;assert hashlib.sha256(t.extractfile(m).read()).hexdigest()==sha(folder/Path(m.name).relative_to(folder.name)),m.name
 out.with_name(out.name+'.sha256').write_text(sha(out)+'  '+out.name+'\n')
 return {'file':out.name,'bytes':out.stat().st_size,'sha256':sha(out),'regular_members_verified':count}
def main():
 tests=json.loads((R/'build/validation/regression.json').read_text());assert tests['passed']
 for name in ['rtsp_integration.json','rtsp_ablation.json','rtsp_guard_stress.json','rtsp_refchain.json','performance.json','performance_tools.json']:
  evidence=json.loads((R/'build/validation'/name).read_text());assert evidence['passed'],name
  for file,digest in evidence.get('source_hashes',{}).items():assert sha(R/file)==digest,'stale RTSP integration '+file
 host=json.loads((R/'build/validation/host_tests.json').read_text());assert host['passed']
 neon=json.loads((R/'build/validation/neon_emulation.json').read_text());assert neon['passed']
 workers=json.loads((R/'build/validation/worker_sanitizers.json').read_text());assert workers['passed']
 for evidence in [neon,workers]:
  for name,digest in evidence['source_hashes'].items():assert sha(R/name)==digest,'stale worker/NEON check: '+name
 for name,digest in host['source_hashes'].items():assert sha(R/name)==digest,'stale host tests: '+name
 for name,digest in tests['source_hashes'].items():assert sha(R/name)==digest,'stale regression: '+name
 names={c:f'{c}_ext_video_efm_patch_20261125_v1_10_refguard1' for c in ['cv72','cv75']};source_name='ext_video_efm_patch_source_20261125_v1_10_refguard1'
 for name in list(names.values())+[source_name]:
  if (R/'dist'/name).exists() or (R/'archives'/(name+'.tar.gz')).exists():raise RuntimeError('Release exists: '+name)
 stage=Path(tempfile.mkdtemp(prefix='patch_stage_',dir=R/'build'));folders=[]
 for chip,name in names.items():
  build=json.loads((R/'build/validation'/('build_'+chip+'.json')).read_text())
  for filename,digest in build['source_hashes'].items():assert sha(R/filename)==digest,'stale cross-build: '+filename
  base=BASE/'dist'/f'{chip}_ext_video_efm_20261118_v1';dest=stage/name;dest.mkdir()
  (dest/'bin').mkdir();(dest/'config').mkdir();(dest/'validation').mkdir()
  for exe in ['ext_video_efm','probe_efm']:
   p=R/'build'/chip/exe;assert 'AArch64' in subprocess.check_output(['readelf','-h',str(p)],text=True)
   shutil.copy2(p,dest/'bin'/exe)
  assert sha(dest/'bin/ext_video_efm')==build['application_sha256']
  assert sha(dest/'bin/probe_efm')==build['probe_sha256']
  assert needed(dest/'bin/ext_video_efm')==needed(base/'bin/ext_video_efm'),'new worker dependencies changed'
  baseline_runtime=json.loads((base/'runtime_compatibility.json').read_text())
  versions=re.findall(r'GLIBC_([0-9]+(?:\.[0-9]+)+)',subprocess.check_output(['readelf','--version-info',str(dest/'bin/ext_video_efm')],text=True))
  max_glibc=max(versions,key=lambda s:tuple(map(int,s.split('.'))))
  required=str(baseline_runtime['max_glibc_required']).removeprefix('GLIBC_')
  assert tuple(map(int,max_glibc.split('.')))<=tuple(map(int,required.split('.'))),(max_glibc,required)
  allowed=set(baseline_runtime['external_platform_dependencies'])|{p.name for p in (base/'runtime').iterdir()}
  for exe in (dest/'bin').iterdir():assert set(needed(exe))<=allowed,needed(exe)
  shutil.copy2(R/'templates/run_patch.sh',dest/'run.sh')
  (dest/'config/platform.env').write_text(f'TARGET={chip}\nBASE_MANIFEST_SHA256={sha(base/"manifest.json")}\n')
  for directory in ['source','scripts','templates','tests','docs','tools']:
   shutil.copytree(R/directory,dest/directory,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
  for lang in ['zh','en']:shutil.copy2(R/f'README_{lang}.md',dest/f'README_{lang}.md')
  for evidence in ['regression.json','host_tests.json','neon_emulation.json','worker_sanitizers.json','rtsp_integration.json','rtsp_ablation.json','rtsp_guard_stress.json','rtsp_refchain.json','performance.json','performance_tools.json']:shutil.copy2(R/'build/validation'/evidence,dest/'validation'/evidence)
  shutil.copy2(R/'build/validation'/('build_'+chip+'.json'),dest/'validation'/('build_'+chip+'.json'))
  manifest={'release':name,'target':chip,'arch':8 if chip=='cv72' else 9,'date':'2026-11-25','board_tested':False,'release_status':'H264 reference-chain (frame_num) guard in addition to RTP sequence/framing/IDR recovery; residual target fault requires board retest',
   'decoder_default':'software','hardware_decode_enabled':False,'rtsp_latency_ms_default':500,'rtsp_drop_on_latency':False,'rtsp_raw_queue_buffers':2,'pipeline_default':'parallel','queue_depth_default':1,'frame_slots_default':5,'decode_ahead_default':0,'decode_frame_slots_default':0,'color_format_default':'rgb','efm_me_default':'mapped','copy_mode_default':'row','efm_me_comparison':'cached','live_drop_policy':'bounded raw queue/appsink/ready queue only; no jitterbuffer latency dropping; counters are local observations','base_release':base.name,'base_manifest_sha256':sha(base/'manifest.json'),'models_included':False,'runtime_included':False,
   'models_recompiled':False,'performance_report':'validation/performance.json','target_no_regression_verified':False,'diagnostics_default':False,'h264_reference_guard':True,'h264_reference_chain_guard':True,'decoded_capture_optional':True,'efm_cpu_readback_optional':True,'fix':'Add an independent reference-picture frame_num continuity guard to the v1.9 RTP sequence/framing/IDR guard: a whole encoded reference frame dropped without an RTP sequence hole (publisher/relay or re-sequencing proxy) is rejected before the decoder, and dependent AUs stay closed until a clean IDR. Non-reference B pictures, gaps_in_frame_num_allowed, interlaced streams and unprovable parameter sets pass unchecked. Retain v1.8/v1.9: disable RTSP pre-decode latency dropping;500ms jitter budget, bounded decoded-raw isolation, supported H264/H265 keyframe recovery, refuse flagged corrupt output and nonincreasing decoded PTS; software/hw1 NEON and original tensor/model/EFM contracts',
   'new_probe':'Only GET/QUERY IAV ioctls, no EFM init/get/feed or encoder mutations',
   'application_max_glibc_symbol':'GLIBC_'+max_glibc,'max_glibc_required':baseline_runtime['max_glibc_required'],'external_platform_dependencies':baseline_runtime['external_platform_dependencies'],
   'evidence':'Historical v1.7 output.zip proves CPU NV12 corruption. v1.9 local output hashes match clean reference in legacy regression and late repeated loss; independent RTP counter sees18 missing while the Gst loss event counter stays0. New v1.10 whole-reference-frame drop with continuous (renumbered) RTP sequence: v1.9 decodes 46 corrupt frames with every sequence counter0; v1.10 emits0 non-reference pixels, reports h264_ref_missing1 and drops46 AUs until IDR; clean High/B run reports0 gaps. v1.8/v1.9 controls also pass the new pixel cases; the remaining v1.9 field fault is not reproduced or closed. No new board access',
   'validation':'Host ASan/UBSan pixel-oracle and real EfmSink mocked feed comparisons, worker TSan, H264 B-frame decode and CPU fields, fake high-rank hardware decoder rejection; ARM64 NEON QEMU YUV/ME and all65536 FP16 encoding/pitched-row checks; strict ARMv8-A builds. RTSP loss/stall/slow-consumer pixel oracle, single-setting ablation, and whole-reference-frame drop with continuous sequence; v1.10 NN/EFM/RTSP/output/throughput pending board',
   'elf_files':[{'file':str(p.relative_to(dest)),'sha256':sha(p),'needed':needed(p)} for p in sorted((dest/'bin').iterdir())]}
  (dest/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');checksums(dest);folders.append(dest)
 src=stage/source_name;src.mkdir()
 for d in ['source','scripts','templates','tests','docs','config','tools']:
  shutil.copytree(R/d,src/d,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
 for lang in ['zh','en']:shutil.copy2(R/f'README_{lang}.md',src/f'README_{lang}.md')
 shutil.copytree(R/'build/validation',src/'validation')
 (src/'manifest.json').write_text(json.dumps({'release':source_name,'board_tested':False,'weights_and_runtime_included':False,'original_v1_unchanged':True},indent=2)+'\n');checksums(src);folders.append(src)
 records=[]
 for folder in folders:
  final=R/'dist'/folder.name;folder.rename(final);records.append(seal(final));print('Sealed',final.name,flush=True)
 stage.rmdir();(R/'archives/manifest.json').write_text(json.dumps({'date':'2026-11-25','board_tested':False,'archives':records},indent=2)+'\n');print(json.dumps(records,indent=2))
if __name__=='__main__':main()
