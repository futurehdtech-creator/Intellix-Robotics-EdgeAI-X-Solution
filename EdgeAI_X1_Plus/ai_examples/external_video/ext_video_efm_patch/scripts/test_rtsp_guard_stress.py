"""Late/repeated RTP loss on real baseline and B-frame streams; loopback only."""
from test_rtsp_integration import *

# Reuse the framing-aware TCP proxy with a case-local loss pattern.
# This is fault injection, never used by the application.

def main():
    report=R/'build/validation/rtsp_guard_stress.json';report.write_text('{"passed":false}\n')
    binaries={'v18':compile_probe(R.parent/'unified_efm_20261125_v1_8/source','stress_v18'),
              'v19':compile_probe(R/'source','stress_v19')}
    binary=binaries['v19']
    mediamtx=Path(os.environ.get('MEDIAMTX_TEST_BINARY','/tmp/mediamtx_rtsp_test_20261125/mediamtx'))
    records=[]
    for profile in ['baseline','bframes']:
        source=OUT/('stress_'+profile+'.mp4')
        if not source.exists():
            run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=640x360:rate=30','-t','10',
                 '-c:v','libx264','-preset','veryfast','-profile:v','baseline' if profile=='baseline' else 'high',
                 '-g','30','-keyint_min','30','-sc_threshold','0','-bf','0' if profile=='baseline' else '2',
                 '-pix_fmt','yuv420p','-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',source])
        reference=OUT/('stress_'+profile+'_reference.nv12')
        run([binary,source.as_uri(),reference,OUT/('stress_'+profile+'_reference.pts'),'1000','640','360','0'],env=ENV,timeout=30)
        clean=set(hashes(reference));assert len(clean)==300
        for label,test_binary in binaries.items():
            server=publisher=proxy=None;server_port=port();cfg=OUT/('stress_'+profile+'.yml')
            cfg.write_text(f'rtsp: true\nrtspAddress: 127.0.0.1:{server_port}\nrtspTransports: [tcp]\nrtmp: false\nhls: false\nwebrtc: false\nsrt: false\nmoq: false\npaths:\n  fixture:\n    source: publisher\n')
            with (OUT/('stress_'+profile+'_server.log')).open('w') as sl,(OUT/('stress_'+profile+'_publisher.log')).open('w') as pl:
                try:
                    server=subprocess.Popen([str(mediamtx),str(cfg)],stdout=sl,stderr=subprocess.STDOUT);wait_port(server_port,server)
                    publisher=subprocess.Popen(['ffmpeg','-v','error','-re','-stream_loop','-1','-i',str(source),'-an','-c:v','copy','-f','rtsp','-rtsp_transport','tcp',f'rtsp://127.0.0.1:{server_port}/fixture'],stdout=pl,stderr=subprocess.STDOUT)
                    time.sleep(.7);proxy=Proxy(server_port,'late_repeated_loss');raw=OUT/('stress_'+profile+'_'+label+'.nv12');meta=OUT/('stress_'+profile+'_'+label+'.pts')
                    output=run([test_binary,f'rtsp://127.0.0.1:{proxy.port}/fixture',raw,meta,'240','640','360','0'],env=ENV,timeout=30)
                    (OUT/('stress_'+profile+'_'+label+'.log')).write_text(output)
                    digest=hashes(raw);bad=[i for i,h in enumerate(digest) if h not in clean]
                    pts=[int(x.split()[1]) for x in meta.read_text().splitlines()]
                    missing=[int(x) for x in re.findall(r'h264_rtp_missing=(\d+)',output)]
                    row={'reader':label,'profile':profile,'frames':len(digest),'non_reference_frames':len(bad),'bad_indices':bad,
                         'strict_pts':all(a<b for a,b in zip(pts,pts[1:])),'rtp_injected_loss':proxy.dropped,
                         'guard_observed_missing':max(missing,default=0),'first_loss_after_packet':300,
                         'source_sha256':sha(source),'health':[x for x in output.splitlines() if x.startswith(('H264_GUARD','RTSP_HEALTH'))]}
                    records.append(row);print(json.dumps(row),flush=True)
                    assert len(digest)==240 and proxy.dropped==18,row
                    if label=='v19':assert not bad and row['strict_pts'] and row['guard_observed_missing']>=18,row
                finally:
                    if proxy:proxy.close()
                    stop(publisher);stop(server)
    result={'passed':True,'scope':'host real RTSP/TCP late repeated packet loss baseline and B frames; no board/EFM or target speed claim',
            'records':records,'source_hashes':{str(p.relative_to(R)):sha(p) for p in list((R/'source').glob('*'))+[R/'tests/rtsp_reader_probe.cpp',R/'scripts/test_rtsp_integration.py',R/'scripts/test_rtsp_guard_stress.py'] if p.is_file()}}
    report.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: v1.8 control recorded; 480 v1.9 decoded frames match clean source after late repeated loss, independent RTP gap counters active')

if __name__=='__main__':main()
