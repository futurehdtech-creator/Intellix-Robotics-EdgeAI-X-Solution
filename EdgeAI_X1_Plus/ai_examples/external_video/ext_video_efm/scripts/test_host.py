#!/usr/bin/env python3
"""Host validation only; no IAV/NVP/EFM/RTSP-output claims."""
import hashlib,json,os,subprocess,tempfile,shutil
from release_utils import profile as render_profile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SDK_VALUE=os.environ.get('SDK_ROOT') or os.environ.get('SDK')
HOST_VALUE=os.environ.get('GSTREAMER_HOST_ROOT')
if not SDK_VALUE or not HOST_VALUE:
    raise RuntimeError('Set SDK_ROOT and GSTREAMER_HOST_ROOT before running host validation (legacy SDK is also accepted)')
SDK=Path(SDK_VALUE)
HOST=Path(HOST_VALUE)
OUT=ROOT/'build/host';OUT.mkdir(parents=True,exist_ok=True)

def run(cmd,**kwargs):
    return subprocess.run(list(map(str,cmd)),check=True,text=True,capture_output=True,**kwargs)

def main():
    report=ROOT/'build/validation/host_tests.json'
    report.write_text(json.dumps({'passed':False,'status':'running'})+'\n')
    result={'scope':'host only','target_inference':False,'efm_hardware':False,'rtsp_input':False,'rtsp_output':False}
    core=run(['c++','-std=c++17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(ROOT/'source'),ROOT/'tests/test_core.cpp','-o',OUT/'test_core'])
    result['core']=run([OUT/'test_core']).stdout.strip()
    gs=SDK/'out/global-sysroot/cortex-a76';lib=HOST/'usr/lib/x86_64-linux-gnu'
    cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-DHOST_DECODE_ONLY', '-I'+str(gs/'usr/include/gstreamer-1.0'),'-I'+str(gs/'usr/include/glib-2.0'),'-I'+str(gs/'usr/lib64/glib-2.0/include'),str(ROOT/'source/main.cpp')]
    cmd += [str(lib/'libgstapp-1.0.so.0'),str(lib/'libgstvideo-1.0.so.0')]
    cmd += ['/usr/lib/x86_64-linux-gnu/'+x for x in ['libgstbase-1.0.so.0','libgstreamer-1.0.so.0','libgobject-2.0.so.0','libglib-2.0.so.0']]
    cmd += ['-Wl,-rpath,'+str(lib),'-Wl,-rpath-link,'+str(lib),'-o',str(OUT/'decode_smoke')]
    run(cmd)
    color_cmd=cmd[:]
    color_cmd[color_cmd.index(str(ROOT/'source/main.cpp'))]=str(ROOT/'tests/test_color.cpp')
    color_cmd.insert(1,'-I'+str(ROOT/'source'))
    color_cmd[-1]=str(OUT/'test_color')
    run(color_cmd)
    env=os.environ.copy();env['LD_LIBRARY_PATH']=str(lib);env['GST_PLUGIN_PATH']=str(lib/'gstreamer-1.0');env['GST_PLUGIN_SCANNER']='/usr/lib/x86_64-linux-gnu/gstreamer1.0/gstreamer-1.0/gst-plugin-scanner'
    result['color_conversion']=run([OUT/'test_color'],env=env).stdout.strip()
    with tempfile.TemporaryDirectory(prefix='gst_efm_test_') as tmp:
        tmp=Path(tmp);env['GST_REGISTRY']=str(tmp/'registry.bin')
        fixture=tmp/'sample with spaces.mp4';meta=tmp/'frames.jsonl';raw=tmp/'decoded.nv12'
        run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=320x180:rate=10','-t','0.6','-c:v','libx264','-pix_fmt','yuv420p','-bf','2',fixture])
        p=run([OUT/'decode_smoke','--source',fixture,'--decode-only','1','--efm','0','--width','320','--height','180','--metadata',meta,'--raw-output',raw],env=env)
        rows=[json.loads(s) for s in meta.read_text().splitlines()]
        assert len(rows)==6 and all(b['source_pts_ns']>a['source_pts_ns'] for a,b in zip(rows,rows[1:]))
        assert [r['source_pts_ns'] for r in rows]==[i*100000000 for i in range(6)]
        assert raw.stat().st_size==6*320*180*3//2
        result['mp4_decode']={'passed':True,'codec':'H264, B frames','frames':len(rows),'source_pts_ns':[r['source_pts_ns'] for r in rows],'nv12_bytes':raw.stat().st_size,'stdout':p.stdout.strip()}
        # Repeat write is rejected before decoding; existing metadata must remain intact.
        p=subprocess.run([str(OUT/'decode_smoke'),'--source',str(fixture),'--decode-only','1','--efm','0','--metadata',str(meta)],env=env,capture_output=True,text=True)
        assert p.returncode==2 and len(meta.read_text().splitlines())==6
        result['overwrite_guard']=True
    data=json.loads((ROOT/'config/catalog.json').read_text());assert len(data['profiles'])==16
    repo=ROOT.parents[2]
    for profile in data['profiles']:
        assert hashlib.sha256((repo/profile['source']).read_bytes()).hexdigest()==profile['model_sha256']
        assert profile['arch']=={'cv72':8,'cv75':9}[profile['target']]
    result['catalog_profiles_verified']=16
    with tempfile.TemporaryDirectory(prefix='efm_launcher_') as tmp:
        pkg=Path(tmp);(pkg/'bin').mkdir();(pkg/'config/profiles').mkdir(parents=True)
        shutil.copy2(ROOT/'templates/run.sh',pkg/'run.sh')
        exe=pkg/'bin/ext_video_efm';exe.write_text('#!/usr/bin/python3\nimport sys,json\nprint(json.dumps(sys.argv[1:]))\n');exe.chmod(0o755)
        clip=pkg/"clip ' $(not_a_command).mp4";clip.write_bytes(b'fake source for argv test')
        for index,p in enumerate(data['profiles']):
            (pkg/'config/profiles'/(p['id']+'.sh')).write_text(render_profile(p))
            call=[pkg/'run.sh','run','--mode','infer','--model',p['id'],'--model-file',repo/p['source'],'--source',clip,'--out-dir',pkg/('out_'+str(index))]
            actual=json.loads(run(call).stdout.splitlines()[-1])
            assert actual[actual.index('--source')+1]==str(clip)
            assert actual[actual.index('--task')+1]==p['task']
            assert actual.count('--output')==len(p['outputs'])
            assert [actual[i+1] for i,x in enumerate(actual) if x=='--output']==list(p['outputs'])
        bad=pkg/'wrong_model.bin';bad.write_bytes(b'wrong arch/unknown model')
        call[call.index('--model-file')+1]=bad
        rejected=subprocess.run(list(map(str,call)),capture_output=True,text=True)
        assert rejected.returncode!=0 and 'hash/target contract mismatch' in rejected.stderr
    result['launcher_profiles_tested']=16
    result['wrong_model_rejected']=True
    result['source_hashes']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for d in ['source','templates','tests'] for p in sorted((ROOT/d).glob('*')) if p.is_file()}
    result['catalog_sha256']=hashlib.sha256((ROOT/'config/catalog.json').read_bytes()).hexdigest()
    for path in ROOT.glob('templates/*.sh'):run(['bash','-n',path])
    result['passed']=True
    report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
