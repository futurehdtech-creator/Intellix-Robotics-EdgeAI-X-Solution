"""Paired host RTP/decode performance comparison; not NN/EFM/board FPS."""
from test_rtsp_integration import R,SDK,GS,LIB,ENV,run,sha
from pathlib import Path
import json,os,statistics,subprocess

OUT=R/'build/performance';OUT.mkdir(exist_ok=True)
def compile_bench(include,label):
    binary=OUT/('decode_'+label)
    cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pthread','-I'+str(include)]
    cmd+=['-I'+str(GS/x) for x in ['usr/include/gstreamer-1.0','usr/include/glib-2.0','usr/lib64/glib-2.0/include']]
    cmd+=[R/'tests/rtp_decode_benchmark.cpp',str(LIB/'libgstapp-1.0.so.0'),str(LIB/'libgstvideo-1.0.so.0')]
    cmd+=['/usr/lib/x86_64-linux-gnu/'+x for x in ['libgstbase-1.0.so.0','libgstreamer-1.0.so.0','libgobject-2.0.so.0','libglib-2.0.so.0']]
    cmd+=['-Wl,-rpath,'+str(LIB),'-Wl,-rpath-link,'+str(LIB),'-o',binary];run(cmd);return binary

def main():
    report=R/'build/validation/performance.json';report.write_text('{"passed":false}\n')
    clip=OUT/'1080p30_baseline.mp4'
    if not clip.exists():
        run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=1920x1080:rate=30','-t','8',
             '-c:v','libx264','-preset','veryfast','-crf','23','-profile:v','baseline','-bf','0','-g','30',
             '-keyint_min','30','-sc_threshold','0','-pix_fmt','yuv420p',clip])
    binaries={name:compile_bench(include,name) for name,include in {
        'v18':R.parent/'unified_efm_20261125_v1_8/source','v110':R/'source'}.items()}
    # Same allowed CPU for both versions; no host-wide affinity/settings change.
    cpu=max(os.sched_getaffinity(0));records=[]
    for repeat in range(9):
        for label in (['v18','v110'] if repeat%2==0 else ['v110','v18']):
            output=run(['taskset','-c',str(cpu),binaries[label],clip],env=ENV,timeout=30)
            (OUT/f'{repeat}_{label}.log').write_text(output)
            data=json.loads(next(line.removeprefix('BENCH ') for line in output.splitlines() if line.startswith('BENCH ')))
            assert data['frames']==240 and data['packets']>1000,data
            data.update(version=label,repeat=repeat,warmup=repeat==0)
            data['cpu_ms_per_frame']=data['cpu_ms']/data['frames'];data['wall_ms_per_frame']=data['wall_ms']/data['frames']
            records.append(data);print(json.dumps(data),flush=True)
    measured=[row for row in records if not row['warmup']]
    median={label:{key:statistics.median(row[key] for row in measured if row['version']==label)
                   for key in ['cpu_ms_per_frame','wall_ms_per_frame']} for label in binaries}
    cpu_ratio=median['v110']['cpu_ms_per_frame']/median['v18']['cpu_ms_per_frame']
    wall_ratio=median['v110']['wall_ms_per_frame']/median['v18']['wall_ms_per_frame']
    result={'passed':False,'date':'2026-11-25','scope':'host same-CPU unpaced 1080p H264 RTP depay/software decode; excludes NN/EFM/network waits; not target throughput guarantee',
            'cpu_affinity':cpu,'rounds':8,'warmups_per_version':1,'frames_per_run':240,'records':records,'medians':median,
            'v110_over_v18_cpu_ratio':cpu_ratio,'v110_over_v18_wall_ratio':wall_ratio,
            'cpu_regression_limit':1.03,'wall_regression_limit':1.05,'source_sha256':sha(clip),
            'source_hashes':{str(p.relative_to(R)):sha(p) for p in list((R/'source').glob('*'))+[R/'tests/rtp_decode_benchmark.cpp',R/'scripts/test_performance.py'] if p.is_file()},
            'target_no_regression_verified':False}
    report.write_text(json.dumps(result,indent=2)+'\n')
    assert cpu_ratio<=1.03 and wall_ratio<=1.05,('host regression gate failed',median,cpu_ratio,wall_ratio)
    result['passed']=True;report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'medians':median,'cpu_ratio':cpu_ratio,'wall_ratio':wall_ratio}),flush=True)

if __name__=='__main__':main()
