#!/usr/bin/env python3
"""Seal new CV72/CV75 release candidates without touching existing releases."""
import json,os,shutil,tarfile,tempfile
from pathlib import Path
from release_utils import sha,copy,profile,closure,checksums
ROOT=Path(__file__).resolve().parents[1];REPO=ROOT.parents[2]
SDK_VALUE=os.environ.get('SDK_ROOT') or os.environ.get('SDK')
TC=os.environ.get('TOOLCHAIN_PREFIX') or os.environ.get('TC')
if not SDK_VALUE or not TC:
    raise RuntimeError('Set SDK_ROOT and TOOLCHAIN_PREFIX before packaging (legacy SDK and TC are also accepted)')
SDK=Path(SDK_VALUE)

def archive(folder,name):
    dest=ROOT/'archives'/name
    if dest.exists():raise RuntimeError('Refusing to overwrite sealed archive '+str(dest))
    with tarfile.open(dest,'w:gz') as tar:tar.add(folder,arcname=folder.name)
    dest.with_name(dest.name+'.sha256').write_text(f'{sha(dest)}  {dest.name}\n')
    # Check every regular member against the staged tree, not just the outer archive digest.
    with tarfile.open(dest) as tar:
        members=[m for m in tar.getmembers() if m.isfile()]
        import hashlib
        for m in members:
            relative=Path(m.name).relative_to(folder.name)
            assert hashlib.sha256(tar.extractfile(m).read()).hexdigest()==sha(folder/relative),m.name
    return {'file':dest.name,'bytes':dest.stat().st_size,'sha256':sha(dest),'verified_regular_members':len(members)}

def main():
    tests=json.loads((ROOT/'build/validation/host_tests.json').read_text());assert tests['passed']
    for name,digest in tests['source_hashes'].items():assert sha(ROOT/name)==digest,'Stale host tests: '+name
    assert sha(ROOT/'config/catalog.json')==tests['catalog_sha256'],'Stale catalog tests'
    for chip in ('cv72','cv75'):
        build=json.loads((ROOT/'build/validation'/('build_'+chip+'.json')).read_text())
        assert sha(ROOT/'build'/chip/'ext_video_efm')==build['application_sha256']
        for name,digest in build['source_hashes'].items():assert sha(ROOT/name)==digest,'Stale target build: '+name
    cat=json.loads((ROOT/'config/catalog.json').read_text());assert len(cat['profiles'])==16
    names={c:f'{c}_ext_video_efm_20261118_v1' for c in ('cv72','cv75')}
    for name in list(names.values())+['ext_video_efm_source_20261118_v1']:
        if (ROOT/'dist'/name).exists() or (ROOT/'archives'/(name+'.tar.gz')).exists():raise RuntimeError('Release exists: '+name)
    releases=[]
    staging=Path(tempfile.mkdtemp(prefix='release_stage_',dir=ROOT/'build'))
    folders=[]
    for chip,name in names.items():
        dest=staging/name;dest.mkdir(parents=True)
        rt=REPO/('deploy/yolo26s_416x416_cv72_cv75_bytetrack/08_board_packages/cv72_yolo26s_416x416/runtime_2.5.4' if chip=='cv72' else 'deploy/deploy_cv75/build/runtime')
        copy(ROOT/'build'/chip/'ext_video_efm',dest/'bin/ext_video_efm')
        copy(ROOT/'templates/run.sh',dest/'run.sh')
        for directory in ('source','docs','scripts','templates','tests'):
            shutil.copytree(ROOT/directory,dest/directory,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
        for lang in ('zh','en'):copy(ROOT/f'README_{lang}.md',dest/f'README_{lang}.md')
        copy(ROOT.parent/'tools/ext_video_efm_pipeline.py',dest/'tools/ext_video_efm_pipeline.py')
        copy(ROOT/'build/validation/host_tests.json',dest/'validation/host_tests.json')
        copy(ROOT/'build/validation'/('build_'+chip+'.json'),dest/'validation'/('build_'+chip+'.json'))
        copy(ROOT/'build/validation/user_recording_decode_bt709_20261118.jsonl',dest/'validation/user_recording_decode.jsonl')
        records=[p for p in cat['profiles'] if p['target']==chip]
        (dest/'config/profiles').mkdir(parents=True)
        for p in records:
            model=REPO/p['source'];assert sha(model)==p['model_sha256']
            copy(model,dest/p['model_file']);(dest/'config/profiles'/(p['id']+'.sh')).write_text(profile(p))
        data=dict(cat);data['profiles']=records;(dest/'config/catalog.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n')
        (dest/'runtime').mkdir()
        for lib in ['libeazyai.so.0','libeazyai_postprocess.so.0']:copy(rt/lib,dest/'runtime'/lib)
        compat=closure(dest,[rt,SDK/'out/amba_out/cv72_gage/sysroot/usr/lib',SDK/'out/global-sysroot/cortex-a76/usr/lib64',SDK/'out/global-sysroot/cortex-a76/lib64'],TC)
        (dest/'runtime_compatibility.json').write_text(json.dumps(compat,indent=2)+'\n')
        manifest={'release':name,'target':chip,'arch':8 if chip=='cv72' else 9,'date':'2026-11-18',
                  'status':'host validated and cross-built; board integration candidate','board_tested':False,'board_connection_available':False,
                  'default_output':[1920,1080],'models':records,'source_timestamp':'GStreamer segment running-time ns; preserved interval; EFM 90kHz hardware-clock anchor',
                  'resource_policy':'Attach configured spare EFM encoder; no camera/encoder/RTSP-server/resource reconfiguration',
                  'external_platform_dependencies':compat['external_platform_dependencies'],'max_glibc_required':compat['max_glibc_required'],
                  'pending_adapters':cat['pending_adapters'],'host_tests':tests,'runtime_absolute_project_paths':False}
        (dest/'manifest.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n');checksums(dest)
        folders.append(dest);print('Staged',name,flush=True)
    src=staging/'ext_video_efm_source_20261118_v1';src.mkdir()
    for directory in ('source','scripts','templates','tests','config','docs'):
        shutil.copytree(ROOT/directory,src/directory,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
    for lang in ('zh','en'):copy(ROOT/f'README_{lang}.md',src/f'README_{lang}.md')
    copy(ROOT.parent/'tools/ext_video_efm_pipeline.py',src/'tools/ext_video_efm_pipeline.py')
    for p in (ROOT/'build/validation').iterdir():
        if p.is_file():copy(p,src/'validation'/p.name)
    (src/'manifest.json').write_text(json.dumps({'release':src.name,'scope':'CV72/CV75 only','board_tested':False,'host_tests_passed':True,'source_tree':'source, templates, scripts, tests, config, bilingual docs; models/runtime only in target archives'},indent=2)+'\n')
    checksums(src);folders.append(src)
    for folder in folders:
        final=ROOT/'dist'/folder.name
        folder.rename(final)
        releases.append(archive(final,final.name+'.tar.gz'));print('Sealed',final.name,flush=True)
    staging.rmdir()
    (ROOT/'archives/manifest.json').write_text(json.dumps({'date':'2026-11-18','board_tested':False,'releases':releases},indent=2)+'\n');print(json.dumps(releases,indent=2))
if __name__=='__main__':main()
