"""Loopback RTSP/TCP with real H264 B frames, packet loss and delayed delivery.

This never connects to the user's board or LAN stream. All owned processes and
proxy sockets are closed in finally blocks. Pixel hashes are matched against
the full clean file decode, not judged by a grayscale heuristic.
"""
from pathlib import Path
import hashlib, json, os, re, socket, subprocess, threading, time

R=Path(__file__).resolve().parents[1]
OLD_VALUE=os.environ.get('REFERENCE_PACKAGE_ROOT')
SDK_VALUE=os.environ.get('SDK_ROOT') or os.environ.get('SDK')
HOST_VALUE=os.environ.get('GSTREAMER_HOST_ROOT')
if not OLD_VALUE or not SDK_VALUE or not HOST_VALUE:
    raise RuntimeError('Set REFERENCE_PACKAGE_ROOT, SDK_ROOT and GSTREAMER_HOST_ROOT (legacy SDK is also accepted)')
OLD=Path(OLD_VALUE);SDK=Path(SDK_VALUE);HOST=Path(HOST_VALUE)
GS=SDK/'out/global-sysroot/cortex-a76';LIB=HOST/'usr/lib/x86_64-linux-gnu'
OUT=R/'build/rtsp_integration';OUT.mkdir(parents=True,exist_ok=True)
ENV=os.environ.copy();ENV.update(LD_LIBRARY_PATH=str(LIB),GST_PLUGIN_PATH=str(LIB/'gstreamer-1.0'),
    GST_PLUGIN_SCANNER='/usr/lib/x86_64-linux-gnu/gstreamer1.0/gstreamer-1.0/gst-plugin-scanner',
    GST_DEBUG='rtspsrc:2,rtpjitterbuffer:3,rtph264depay:3,libav:3')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(args,**kw):
    p=subprocess.run(list(map(str,args)),capture_output=True,text=True,**kw)
    if p.returncode:raise RuntimeError(str(args)+'\n'+p.stdout+p.stderr)
    return p.stdout
def port():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
def stop(p):
    if p and p.poll() is None:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
def wait_port(n,p):
    for _ in range(100):
        if p.poll() is not None:raise RuntimeError('RTSP server exited')
        try:
            with socket.create_connection(('127.0.0.1',n),timeout=.1):return
        except OSError:time.sleep(.05)
    raise RuntimeError('RTSP server startup timeout')

class Proxy:
    def __init__(self,target,case):
        self.target=target;self.case=case;self.packets=0;self.dropped=0;self.stalls=0
        self.listener=socket.socket();self.listener.bind(('127.0.0.1',0));self.listener.listen(1)
        self.port=self.listener.getsockname()[1];self.sockets=[];self.done=threading.Event()
        self.thread=threading.Thread(target=self.accept,daemon=True);self.thread.start()
    def accept(self):
        try:
            client,_=self.listener.accept();up=socket.create_connection(('127.0.0.1',self.target))
            self.sockets=[client,up]
            def requests():
                try:
                    while not self.done.is_set():
                        data=client.recv(65536)
                        if not data:break
                        up.sendall(data)
                except OSError:pass
            thread=threading.Thread(target=requests,daemon=True);thread.start()
            buf=b''
            while not self.done.is_set():
                chunk=up.recv(65536)
                if not chunk:break
                buf+=chunk
                while buf:
                    if buf[0]==36:
                        if len(buf)<4:break
                        length=int.from_bytes(buf[2:4],'big')+4
                        if len(buf)<length:break
                        frame,buf=buf[:length],buf[length:]
                        if frame[1]==0:
                            self.packets+=1
                            if self.case=='packet_loss' and 90<=self.packets<96:
                                self.dropped+=1;continue
                            if self.case=='late_repeated_loss' and any(start<=self.packets<start+6 for start in [300,450,600]):
                                self.dropped+=1;continue
                            if self.case=='delivery_stall' and self.packets==90:
                                self.stalls+=1;time.sleep(.8)
                        client.sendall(frame)
                    else:
                        end=buf.find(b'\r\n\r\n')
                        if end<0:break
                        match=re.search(br'(?im)^Content-Length:\s*(\d+)',buf[:end])
                        length=end+4+(int(match[1]) if match else 0)
                        if len(buf)<length:break
                        client.sendall(buf[:length]);buf=buf[length:]
        except OSError:pass
    def close(self):
        self.done.set()
        for s in self.sockets:
            try:s.shutdown(socket.SHUT_RDWR)
            except OSError:pass
            s.close()
        self.listener.close();self.thread.join(timeout=3)

def compile_probe(include,label):
    exe=OUT/('probe_'+label)
    cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pthread','-I'+str(include),'-I'+str(OLD/'source')]
    cmd+=['-I'+str(GS/x) for x in ['usr/include/gstreamer-1.0','usr/include/glib-2.0','usr/lib64/glib-2.0/include']]
    cmd+=[R/'tests/rtsp_reader_probe.cpp',str(LIB/'libgstapp-1.0.so.0'),str(LIB/'libgstvideo-1.0.so.0')]
    cmd+=['/usr/lib/x86_64-linux-gnu/'+x for x in ['libgstbase-1.0.so.0','libgstreamer-1.0.so.0','libgobject-2.0.so.0','libglib-2.0.so.0']]
    cmd+=['-Wl,-rpath,'+str(LIB),'-Wl,-rpath-link,'+str(LIB),'-o',exe];run(cmd);return exe

def hashes(p):
    data=p.read_bytes();size=640*360*3//2
    assert len(data)%size==0
    return [hashlib.sha256(data[i:i+size]).hexdigest() for i in range(0,len(data),size)]

def main():
    report=R/'build/validation/rtsp_integration.json'
    report.write_text('{"passed":false}\n')
    mediamtx=Path(os.environ.get('MEDIAMTX_TEST_BINARY','/tmp/mediamtx_rtsp_test_20261125/mediamtx'))
    source=OUT/'source.mp4'
    if not source.exists():
        run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=640x360:rate=30','-t','8',
             '-c:v','libx264','-preset','veryfast','-g','60','-keyint_min','60','-sc_threshold','0','-bf','2',
             '-pix_fmt','yuv420p','-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',source])
    exes={'legacy':compile_probe(OLD/'source','legacy'),'fixed':compile_probe(R/'source','fixed')}
    run([exes['fixed'],source.as_uri(),OUT/'reference.nv12',OUT/'reference.pts','1000','640','360','0'],env=ENV,timeout=30)
    reference=set(hashes(OUT/'reference.nv12'));assert len(reference)>200
    server_port=port();cfg=OUT/'mediamtx.yml'
    cfg.write_text(f'rtsp: true\nrtspAddress: 127.0.0.1:{server_port}\nrtspTransports: [tcp]\nrtmp: false\nhls: false\nwebrtc: false\nsrt: false\nmoq: false\npaths:\n  fixture:\n    source: publisher\n')
    server=publisher=None;records=[]
    with (OUT/'server.log').open('w') as server_log,(OUT/'publisher.log').open('w') as publisher_log:
        try:
            server=subprocess.Popen([str(mediamtx),str(cfg)],stdout=server_log,stderr=subprocess.STDOUT)
            wait_port(server_port,server)
            publisher=subprocess.Popen(['ffmpeg','-v','error','-re','-stream_loop','-1','-i',str(source),'-map','0:v:0','-an','-c:v','copy','-f','rtsp','-rtsp_transport','tcp',f'rtsp://127.0.0.1:{server_port}/fixture'],stdout=publisher_log,stderr=subprocess.STDOUT)
            time.sleep(.7)
            for case in ['clean','packet_loss','delivery_stall','slow_consumer']:
                for label in ['legacy','fixed']:
                    proxy=Proxy(server_port,case);name=case+'_'+label
                    raw=OUT/(name+'.nv12');meta=OUT/(name+'.pts');count='60'
                    if case=='slow_consumer':count='40'
                    try:
                        output=run([exes[label],f'rtsp://127.0.0.1:{proxy.port}/fixture',raw,meta,count,'640','360','80' if case=='slow_consumer' else '0'],env=ENV,timeout=25)
                        (OUT/(name+'.log')).write_text(output)
                        digest=hashes(raw);bad=[i for i,h in enumerate(digest) if h not in reference]
                        pts=[int(s.split()[1]) for s in meta.read_text().splitlines()]
                        record={'case':case,'reader':label,'frames':len(digest),'not_in_clean_reference':len(bad),'bad_frame_indices':bad,
                                'strict_pts':all(a<b for a,b in zip(pts,pts[1:])),'proxy_rtp_packets':proxy.packets,'proxy_rtp_dropped':proxy.dropped,'proxy_stalls':proxy.stalls,
                                'stdout_health':[line for line in output.splitlines() if line.startswith(('RTSP_INPUT','RTSP_RECOVERY','RTSP_DEPAY','RTSP_HEALTH'))]}
                        records.append(record);print(json.dumps(record),flush=True)
                    finally:proxy.close()
        finally:stop(publisher);stop(server)
    result={'passed':False,'scope':'Loopback host RTSP/TCP, real H264 B frames; no board/NN/EFM access or target performance claims',
            'reference_frames':len(reference),'source_sha256':sha(source),'records':records,
            'source_hashes':{str(p.relative_to(R)):sha(p) for p in list((R/'source').glob('*'))+[R/'tests/rtsp_reader_probe.cpp',R/'tests/test_rtsp_policy.cpp'] if p.is_file()}}
    report.write_text(json.dumps(result,indent=2)+'\n')
    assert all(r['not_in_clean_reference']==0 and r['strict_pts'] for r in records if r['reader']=='fixed'), 'Fixed reader produced non-reference pixels'
    assert any(r['not_in_clean_reference']>0 for r in records if r['reader']=='legacy' and r['case']=='packet_loss'), 'Legacy corruption was not reproduced'
    result['passed']=True;report.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: reproduced legacy corruption; fixed raw frames match clean source under controlled loss/stall/slow consumption',flush=True)

if __name__=='__main__':main()
