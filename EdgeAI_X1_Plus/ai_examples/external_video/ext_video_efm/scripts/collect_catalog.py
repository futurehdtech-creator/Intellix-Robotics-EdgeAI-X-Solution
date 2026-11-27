#!/usr/bin/env python3
"""Collect immutable model contracts; server paths are provenance, never runtime lookups."""
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
REPO=ROOT.parents[2]
SUITE=REPO/'deploy/deploy_cv75/dist/cv75_1080p_model_suite_20261102/single'

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def collect():
    result=[]
    names={'yolo26s_det_416':('det','yolo26s_det_416'), 'yolo26n_det_416':('det','yolo26n_det_track_416'),
           'yolo26s_seg_416':('seg','yolo26s_seg_416'), 'yolo26s_pose_416':('pose','yolo26s_pose_416'),
           'yolo26n_pose_416':('pose','yolo26n_pose_416'), 'yolo26s_face_mosaic_416':('face','yolo26s_face_mosaic_416'),
           'yolov8n_face_mosaic_416':('face','yolov8n_face_mosaic_416'), 'depth_anything_vits14_224':('depth','depth_anything_vits14_224')}
    for ident,(task,baseline) in names.items():
        manifest=json.loads((SUITE/baseline/'manifest.json').read_text())
        for chip in ('cv72','cv75'):
            if chip=='cv75':
                model=SUITE/baseline/'model/model.bin'
                assert sha(model)==manifest['model_sha256']
            elif ident=='yolo26s_seg_416':
                model=REPO/'deploy/yolo26s_seg_416x416_cv72/06_board_package/cv72_yolo26s_seg_416x416/cavalry/cv72_cavalry3.0.4_yolo26s_seg_416x416_cv72.bin'
            elif task=='face':
                model=REPO/('deploy/face_mask_efm_cv72/model/face_detector.bin' if ident.startswith('yolo26s') else 'deploy/yolov8n_face_mask_efm_cv72/model/face_detector.bin')
            else:
                family=ident.split('_')[0]
                if task=='det': project=f'{family}_416x416_cv72_cv75_bytetrack'; package=f'cv72_{family}_416x416'
                elif task=='pose': project=f'{family}_pose_416x416_cv72_cv75'; package=f'cv72_{family}_pose_416x416'
                else: project='depth_anything_vits14_224_cv72_cv75'; package='cv72_depth_anything_vits14_224'
                stage='06_board_packages' if task=='depth' else '08_board_packages'
                candidates=list((REPO/'deploy'/project/stage/package/'cavalry').glob('*.bin'))
                assert len(candidates)==1, candidates
                model=candidates[0]
            if not model.is_file():
                raise FileNotFoundError(model)
            row={'id':ident,'target':chip,'arch':8 if chip=='cv72' else 9,'task':task,
                 'model_file':'models/'+ident+'.bin','model_sha256':sha(model),
                 'source':str(model.relative_to(REPO)), 'source_manifest':str((SUITE/baseline/'manifest.json').relative_to(REPO)),
                 'input':manifest['input_name'], 'size':manifest['inference_size'][0], 'outputs':manifest['outputs'],
                 'input_color':'RGB planar','decoded_nv12_color':'SDR NV12 BT709 limited, MPEG2 chroma siting, progressive, square pixels','color_conversion':'CPU GstVideoConverter BT709 limited NV12 to full-range RGB; resize to letterbox content','float_normalization':'imagenet' if task=='depth' else 'RGB/255',
                 'resize':'stretch to network' if task=='depth' else 'center letterbox; RGB pad 114',
                 'u8_normalization':'mean/std already compiled into model',
                 'output_float':'native FP16/FP32 validated; pitch-aware conversion to compact FP32',
                 'coordinates':'visible output NV12 pixels; inverse model letterbox',
                 'output_row_layout':'cx,cy,w,h,score; before NMS' if task=='face' else 'xyxy,score,class,17x(x,y,conf)' if task=='pose' else 'SDK YOLO26 raw boxes/prototype' if task in ('det','seg') else 'relative depth NCHW',
                 'tracking':False,'board_validated_in_this_pipeline':False}
            result.append(row)
    for ident in names:
        hashes=[r['model_sha256'] for r in result if r['id']==ident]
        assert len(hashes)==2 and hashes[0]!=hashes[1], 'Targets must have genuinely different compiled binaries: '+ident
    return {'version':1,'scope':'CV72 ARCH8 / CV75 ARCH9 only','profiles':result,
            'pending_adapters':[
                {'id':'yolo_world','reason':'Requires text_feature input and task-specific postprocess; not a single-input YOLO26 contract'},
                {'id':'vehicle_speed','reason':'Existing calibrated speed package remains separate; needs MOT association, measured homography and source PTS adapter'},
                {'id':'field_projection','reason':'Requires field calibration/keypoints and tracking; no completed board model contract yet'}]}
if __name__=='__main__':
    data=collect()
    (ROOT/'config/catalog.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n')
    print('Collected',len(data['profiles']),'target-specific profiles')
