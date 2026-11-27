"""Whole reference-picture drop with continuous RTP sequence numbers.

A relay that drops an already-encoded frame before RTP packetization (or a
re-sequencing proxy) leaves h264_rtp_missing=0 while the H.264 frame_num chain
is broken. v1.9 decodes corrupt frames; v1.10 rejects dependent AUs and resumes
only at the next clean IDR. Loopback only: no user LAN/board access.

Two clips are used:
  * High profile with B frames: clean control for the minimal frame_num reader
    (non-reference B pictures must not create false gaps).
  * Baseline without B frames: a dropped P picture is deterministically a
    missing reference, so the corruption/recovery comparison is stable.
"""
from test_rtsp_integration import *

MEDIAMTX = Path(os.environ.get('MEDIAMTX_TEST_BINARY',
                               '/tmp/mediamtx_rtsp_test_20261125/mediamtx'))


class SeqRenumberProxy:
    """Forward RTSP/TCP, drop one whole reference frame, renumber RTP seq."""

    def __init__(self, target, drop_reference):
        self.target = target
        self.drop_reference = drop_reference
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.listener.listen(1)
        self.port = self.listener.getsockname()[1]
        self.sockets = []
        self.done = threading.Event()
        self.forwarded = 0
        self.drop_ts = None
        self.dropped_packets = 0
        self.dropped = None
        self.seq_base = None
        self.out_seq = 0
        self.thread = threading.Thread(target=self.accept, daemon=True)
        self.thread.start()

    def accept(self):
        try:
            client, _ = self.listener.accept()
            upstream = socket.create_connection(('127.0.0.1', self.target))
            self.sockets = [client, upstream]

            def requests():
                try:
                    while not self.done.is_set():
                        data = client.recv(65536)
                        if not data:
                            break
                        upstream.sendall(data)
                except OSError:
                    pass

            threading.Thread(target=requests, daemon=True).start()
            buf = b''
            while not self.done.is_set():
                chunk = upstream.recv(65536)
                if not chunk:
                    break
                buf += chunk
                while buf:
                    if buf[0] == 36:  # interleaved '$'
                        if len(buf) < 4:
                            break
                        length = int.from_bytes(buf[2:4], 'big') + 4
                        if len(buf) < length:
                            break
                        frame, buf = buf[:length], buf[length:]
                        if frame[1] == 0:
                            self.on_rtp(frame, client)
                        else:
                            client.sendall(frame)
                    else:
                        end = buf.find(b'\r\n\r\n')
                        if end < 0:
                            break
                        match = re.search(br'(?im)^Content-Length:\s*(\d+)',
                                          buf[:end])
                        length = end + 4 + (int(match[1]) if match else 0)
                        if len(buf) < length:
                            break
                        client.sendall(buf[:length])
                        buf = buf[length:]
        except OSError:
            pass

    @staticmethod
    def nal_type(rtp):
        if len(rtp) < 14:
            return None
        kind = rtp[12] & 31
        if kind == 28:
            return rtp[13] & 31
        return kind if kind in (1, 5, 6, 7, 8, 9) else None

    def on_rtp(self, frame, client):
        rtp = bytearray(frame[4:])
        if len(rtp) < 12 or (rtp[0] >> 6) != 2:
            client.sendall(frame)
            return
        if self.seq_base is None:
            self.seq_base = int.from_bytes(rtp[2:4], 'big')
            self.out_seq = self.seq_base
        timestamp = int.from_bytes(rtp[4:8], 'big')
        if self.drop_reference and self.drop_ts is None and self.forwarded >= 120:
            # Baseline has no B pictures, so any non-IDR reference VCL frame is
            # a P picture mid-GOP at this packet offset (GOP 60).
            if self.nal_type(rtp) == 1 and ((rtp[12] >> 5) & 3) != 0:
                self.drop_ts = timestamp
                self.dropped = {'rtp_timestamp': timestamp,
                                'nal_ref_idc': (rtp[12] >> 5) & 3,
                                'first_seq': int.from_bytes(rtp[2:4], 'big')}
        if self.drop_ts is not None and timestamp == self.drop_ts:
            self.dropped_packets += 1
            self.forwarded += 1
            return
        rtp[2:4] = (self.out_seq & 0xffff).to_bytes(2, 'big')
        self.out_seq = (self.out_seq + 1) & 0xffff
        self.forwarded += 1
        client.sendall(frame[:4] + bytes(rtp))

    def close(self):
        self.done.set()
        for sock in self.sockets:
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            sock.close()
        self.listener.close()
        self.thread.join(timeout=3)


def health(output):
    fields = {}
    for line in output.splitlines():
        if line.startswith('RTSP_HEALTH'):
            for key in ('h264_rtp_missing', 'h264_au_dropped', 'h264_idrs',
                        'h264_ref_missing', 'h264_ref_checked',
                        'h264_ref_unchecked', 'nonincreasing_raw_pts_dropped',
                        'packet_loss_events'):
                match = re.search(key + r'=(\d+)', line)
                fields[key] = int(match.group(1)) if match else 0
    return fields


def clip(path, profile):
    if path.exists():
        return
    baseline = profile == 'baseline'
    run(['ffmpeg', '-v', 'error', '-f', 'lavfi',
         '-i', 'testsrc2=size=640x360:rate=30', '-t', '8',
         '-c:v', 'libx264', '-preset', 'veryfast',
         '-profile:v', profile, '-g', '60', '-keyint_min', '60',
         '-sc_threshold', '0', '-bf', '0' if baseline else '2',
         '-pix_fmt', 'yuv420p', '-color_range', 'tv',
         '-colorspace', 'bt709', '-color_primaries', 'bt709',
         '-color_trc', 'bt709', path])


def main():
    (R / 'build/validation').mkdir(parents=True, exist_ok=True)
    report = R / 'build/validation/rtsp_refchain.json'
    report.write_text('{"passed":false}\n')
    OUT.mkdir(parents=True, exist_ok=True)
    clip_b = OUT / 'refchain_b.mp4'
    clip_p = OUT / 'refchain_p.mp4'
    clip(clip_b, 'high')
    clip(clip_p, 'baseline')
    probes = {'v19': compile_probe(R.parent / 'unified_efm_20261125_v1_9' / 'source',
                                  'refchain_v19'),
              'v110': compile_probe(R / 'source', 'refchain_v110')}
    references = {}
    for tag, source in (('b', clip_b), ('p', clip_p)):
        raw = OUT / f'refchain_{tag}_reference.nv12'
        run([probes['v110'], source.as_uri(), raw,
             OUT / f'refchain_{tag}_reference.pts', '1000', '640', '360', '0'],
            env=ENV, timeout=30)
        references[tag] = set(hashes(raw))
        assert len(references[tag]) == 240, (tag, len(references[tag]))

    server_port = port()
    cfg = OUT / 'refchain_mediamtx.yml'
    cfg.write_text(f'rtsp: true\nrtspAddress: 127.0.0.1:{server_port}\n'
                   'rtspTransports: [tcp]\nrtmp: false\nhls: false\nwebrtc: false\n'
                   'srt: false\nmoq: false\npaths:\n  fixture:\n    source: publisher\n')
    server = None
    records = []
    try:
        server = subprocess.Popen([str(MEDIAMTX), str(cfg)],
                                  stdout=(OUT / 'refchain_server.log').open('w'),
                                  stderr=subprocess.STDOUT)
        wait_port(server_port, server)

        def capture(tag, source, reader, case):
            name = f'{case}_{tag}_{reader}'
            publisher = None
            proxy = SeqRenumberProxy(server_port, case == 'drop_reference')
            raw, meta = OUT / (name + '.nv12'), OUT / (name + '.pts')
            try:
                publisher = subprocess.Popen(
                    ['ffmpeg', '-v', 'error', '-re', '-stream_loop', '-1',
                     '-i', str(source), '-map', '0:v:0', '-an', '-c:v', 'copy',
                     '-f', 'rtsp', '-rtsp_transport', 'tcp',
                     f'rtsp://127.0.0.1:{server_port}/fixture'],
                    stdout=(OUT / (name + '_publisher.log')).open('w'),
                    stderr=subprocess.STDOUT)
                time.sleep(.7)
                output = run([probes[reader],
                              f'rtsp://127.0.0.1:{proxy.port}/fixture',
                              raw, meta, '240', '640', '360', '0'],
                             env=ENV, timeout=60)
                (OUT / (name + '.log')).write_text(output)
                digest = hashes(raw)
                bad = [i for i, h in enumerate(digest)
                       if h not in references[tag]]
                pts = [int(x.split()[1]) for x in meta.read_text().splitlines()]
                record = {'case': case, 'clip': tag, 'reader': reader,
                          'frames': len(digest),
                          'not_in_clean_reference': len(bad),
                          'bad_indices': bad[:40],
                          'strict_pts': all(a < b for a, b in zip(pts, pts[1:])),
                          'proxy_forwarded_packets': proxy.forwarded,
                          'proxy_dropped_packets': proxy.dropped_packets,
                          'proxy_dropped_frame': proxy.dropped,
                          'health': health(output)}
                records.append(record)
                print(json.dumps(record, sort_keys=True), flush=True)
            finally:
                proxy.close()
                stop(publisher)

        # High/B clean control: frame_num reader must not invent gaps.
        capture('b', clip_b, 'v110', 'clean')
        # Baseline clean control for both readers.
        capture('p', clip_p, 'v19', 'clean')
        capture('p', clip_p, 'v110', 'clean')
        # Whole P-picture drop with continuous sequence numbers.
        capture('p', clip_p, 'v19', 'drop_reference')
        capture('p', clip_p, 'v110', 'drop_reference')
    finally:
        stop(server)

    def get(case, tag, reader):
        return next(r for r in records
                    if r['case'] == case and r['clip'] == tag and r['reader'] == reader)

    clean_b = get('clean', 'b', 'v110')
    clean19 = get('clean', 'p', 'v19')
    clean110 = get('clean', 'p', 'v110')
    drop19 = get('drop_reference', 'p', 'v19')
    drop110 = get('drop_reference', 'p', 'v110')
    assert clean_b['not_in_clean_reference'] == 0 and clean_b['strict_pts'], clean_b
    assert clean_b['health']['h264_ref_missing'] == 0, clean_b
    assert clean_b['health']['h264_ref_checked'] > 0, clean_b
    assert clean19['not_in_clean_reference'] == 0 and clean19['strict_pts']
    assert clean110['not_in_clean_reference'] == 0 and clean110['strict_pts']
    assert clean110['health']['h264_ref_missing'] == 0
    assert drop19['not_in_clean_reference'] > 0 and drop19['strict_pts'], drop19
    assert drop110['not_in_clean_reference'] == 0 and drop110['strict_pts'], drop110
    assert drop110['health']['h264_ref_missing'] >= 1, drop110
    assert drop110['health']['h264_au_dropped'] > 0, drop110
    assert drop110['health']['h264_rtp_missing'] == 0, drop110
    result = {'passed': True,
              'scope': 'loopback RTSP/TCP whole encoded reference-frame drop with '
                       'continuous (renumbered) RTP sequence; real x264 High/B and '
                       'Baseline; no board/NN/EFM/output claims',
              'source_sha256': {'refchain_b': sha(clip_b), 'refchain_p': sha(clip_p)},
              'reference_frames': 240,
              'records': records,
              'conclusion': 'v1.9 decodes corrupt pictures with all sequence counters zero; '
                            'v1.10 detects the frame_num gap before the decoder, drops '
                            'dependent AUs and resumes only at the next clean IDR; '
                            'clean High/B frames are not flagged by the new reader',
              'source_hashes': {str(p.relative_to(R)): sha(p)
                                for d in ('source', 'tests', 'scripts')
                                for p in sorted((R / d).glob('*')) if p.is_file()}}
    report.write_text(json.dumps(result, indent=2) + '\n')
    print('PASS: v1.9 reproduces continuous-sequence reference-loss corruption; '
          'v1.10 output frames all match clean decode')


if __name__ == '__main__':
    main()
