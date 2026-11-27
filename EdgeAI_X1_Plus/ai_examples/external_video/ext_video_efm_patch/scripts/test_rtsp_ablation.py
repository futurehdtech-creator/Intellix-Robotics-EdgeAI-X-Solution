"""Isolate the old pre-decode dropping setting from the full fix."""
from test_rtsp_integration import *

def main():
    report=R/'build/validation/rtsp_ablation.json'
    report.write_text('{"passed":false}\n')
    folder=OUT/'ablation_drop_disabled';folder.mkdir(exist_ok=True)
    original=(OLD/'source/gst_reader.hpp').read_text()
    modified=original.replace('g_object_set(src, "drop-on-latency", TRUE, nullptr);',
                              'g_object_set(src, "drop-on-latency", FALSE, nullptr);')
    assert original!=modified
    (folder/'gst_reader.hpp').write_text(modified)
    binaries={'legacy':compile_probe(OLD/'source','ablation_legacy'),
              'drop_disabled_only':compile_probe(folder,'drop_disabled_only')}
    mediamtx=Path(os.environ.get('MEDIAMTX_TEST_BINARY','/tmp/mediamtx_rtsp_test_20261125/mediamtx'))
    reference=set(hashes(OUT/'reference.nv12'));source=OUT/'source.mp4';records=[]
    for label,exe in binaries.items():
        server=publisher=None;proxy=None;server_port=port()
        cfg=OUT/('ablation_'+label+'.yml')
        cfg.write_text(f'rtsp: true\nrtspAddress: 127.0.0.1:{server_port}\nrtspTransports: [tcp]\nrtmp: false\nhls: false\nwebrtc: false\nsrt: false\nmoq: false\npaths:\n  fixture:\n    source: publisher\n')
        with (OUT/('ablation_'+label+'_server.log')).open('w') as sl,(OUT/('ablation_'+label+'_publisher.log')).open('w') as pl:
            try:
                server=subprocess.Popen([str(mediamtx),str(cfg)],stdout=sl,stderr=subprocess.STDOUT)
                wait_port(server_port,server)
                publisher=subprocess.Popen(['ffmpeg','-v','error','-re','-stream_loop','-1','-i',str(source),'-map','0:v:0','-an','-c:v','copy','-f','rtsp','-rtsp_transport','tcp',f'rtsp://127.0.0.1:{server_port}/fixture'],stdout=pl,stderr=subprocess.STDOUT)
                time.sleep(1.1)
                proxy=Proxy(server_port,'clean');raw=OUT/('ablation_'+label+'.nv12')
                stdout=run([exe,f'rtsp://127.0.0.1:{proxy.port}/fixture',raw,OUT/('ablation_'+label+'.pts'),'120','640','360','0'],env=ENV,timeout=20)
                (OUT/('ablation_'+label+'.log')).write_text(stdout)
                digest=hashes(raw);bad=[i for i,h in enumerate(digest) if h not in reference]
                first=next((i for i,h in enumerate(digest) if h in reference),None)
                # Three following reordered pictures may still reference an
                # incomplete prior GOP; compare the later sustained decode.
                tail=[i for i in bad if first is not None and i>first+3]
                row={'reader':label,'frames':len(digest),'non_reference_frames':len(bad),
                     'first_reference_frame':first,'bad_after_recovery_grace':len(tail),
                     'proxy_dropped':proxy.dropped,'source_change':'only drop-on-latency TRUE->FALSE' if label!='legacy' else 'unchanged v1.7'}
                records.append(row);print(json.dumps(row),flush=True)
            finally:
                if proxy:proxy.close()
                stop(publisher);stop(server)
    result={'passed':False,'scope':'controlled local RTSP; single-setting ablation, no board','records':records,
            'legacy_header_sha256':sha(OLD/'source/gst_reader.hpp'),
            'variant_header_sha256':sha(folder/'gst_reader.hpp')}
    report.write_text(json.dumps(result,indent=2)+'\n')
    assert records[1]['bad_after_recovery_grace']==0 and records[0]['bad_after_recovery_grace']>0
    result['passed']=True;report.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: disabling pre-decode latency dropping eliminates sustained corruption in single-setting control')

if __name__=='__main__':main()
