#!/usr/bin/env python3
"""Inspect/plan/launch the common CV72/CV75 external-video EFM package.
Board run.sh is also usable without Python. No automatic board connection or resource takeover.
"""
import argparse
import hashlib
import json
import os
import subprocess
from pathlib import Path

BASE=Path(__file__).resolve().parents[1]
SOURCE=Path(os.environ.get('BASE_PACKAGE_ROOT', BASE))
if not (SOURCE/'config/catalog.json').exists():
    raise RuntimeError('Set BASE_PACKAGE_ROOT to a package containing config/catalog.json')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest='command',required=True)
    listing=sub.add_parser('list');listing.add_argument('--target',choices=['cv72','cv75'])
    for mode in ('plan','run'):
        p=sub.add_parser(mode);p.add_argument('--package',type=Path,required=True);p.add_argument('--model',required=True)
        p.add_argument('--source',required=True,help='Path as seen by the board, or RTSP URI')
        p.add_argument('--stream',type=int);p.add_argument('--mode',choices=['decode','infer','efm'],default='efm')
        p.add_argument('--frames',type=int,default=0);p.add_argument('--width',type=int,default=1920);p.add_argument('--height',type=int,default=1080)
        p.add_argument('--out-dir');p.add_argument('--output-url')
    args=parser.parse_args()
    if args.command=='list':
        data=json.loads((SOURCE/'config/catalog.json').read_text())
        print(json.dumps({'profiles':[p for p in data['profiles'] if not args.target or p['target']==args.target], 'pending_adapters':data['pending_adapters']},indent=2,ensure_ascii=False));return
    package=args.package.resolve();manifest=json.loads((package/'manifest.json').read_text());catalog=json.loads((package/'config/catalog.json').read_text())
    if manifest['target'] not in ('cv72','cv75'):raise SystemExit('Only CV72/CV75 packages supported')
    profile=next((p for p in catalog['profiles'] if p['id']==args.model and p['target']==manifest['target']),None)
    if not profile:raise SystemExit('No registered task adapter for requested model/target')
    if hashlib.sha256((package/profile['model_file']).read_bytes()).hexdigest()!=profile['model_sha256']:raise SystemExit('Model hash mismatch')
    if args.mode=='efm' and args.stream not in range(8):raise SystemExit('--stream 0..7 required for EFM attach')
    cmd=[str(package/'run.sh'),'run','--model',args.model,'--source',args.source,'--mode',args.mode,'--frames',str(args.frames),'--width',str(args.width),'--height',str(args.height)]
    if args.stream is not None:cmd+=['--stream',str(args.stream)]
    if args.out_dir:cmd+=['--out-dir',args.out_dir]
    if args.output_url:cmd+=['--output-url',args.output_url]
    if args.command=='plan':
        safe=cmd[:];safe[safe.index('--source')+1]='<RTSP URI redacted>' if '://' in args.source else args.source
        print(json.dumps({'target':manifest['target'],'arch':profile['arch'],'task':profile['task'],'argv_on_board':safe,'board_tested':False,'dependencies':manifest['external_platform_dependencies']},indent=2,ensure_ascii=False))
    else:
        if not Path('/dev/iav').exists():raise SystemExit('Run this command on the target board; /dev/iav is absent here')
        raise SystemExit(subprocess.call(cmd))
if __name__=='__main__':main()
