"""Release helpers; explicit source inputs, no network or board actions."""
import hashlib,re,shlex,shutil,subprocess
from pathlib import Path
EXTERNAL={
 'libc.so.6','libm.so.6','libdl.so.2','libpthread.so.0','librt.so.1','ld-linux-aarch64.so.1',
 'libnnctrl.so.3','libvproc.so.3','libcavalry_mem.so.0','libiav_efm.so.1',
 'libgstapp-1.0.so.0','libgstvideo-1.0.so.0','libgstbase-1.0.so.0','libgstreamer-1.0.so.0',
 'libglib-2.0.so.0','libgobject-2.0.so.0','libgmodule-2.0.so.0','libgthread-2.0.so.0','libgio-2.0.so.0'}

def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def needed(p):return re.findall(r'Shared library: \[([^]]+)\]',subprocess.check_output(['readelf','-d',str(p)],text=True))
def copy(src,dst):
    dst=Path(dst);dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(Path(src).resolve(),dst)

def profile(p):
    args=['--task',p['task'],'--input',p['input'],'--size',str(p['size'])]
    for name,shape in p['outputs'].items():args+=['--output',name,'--shape',','.join(map(str,shape))]
    return '# Generated model/target contract. Do not hand-edit.\nMODEL_SHA256='+shlex.quote(p['model_sha256'])+'\nset -- "$@" '+' '.join(map(shlex.quote,args))+'\n'

def closure(package,search,tc):
    rt=package/'runtime';rt.mkdir(exist_ok=True)
    for compiler,name in [('g++','libstdc++.so.6'),('gcc','libgcc_s.so.1')]:
        f=subprocess.check_output([tc+compiler,'-print-file-name='+name],text=True).strip();copy(f,rt/name)
    queue=[package/'bin/ext_video_efm']+list(rt.iterdir());seen=set();versions=set();rows=[];external=set()
    while queue:
        p=queue.pop(0)
        if p in seen:continue
        seen.add(p)
        assert p.read_bytes()[:4]==b'\x7fELF',p
        assert 'AArch64' in subprocess.check_output(['readelf','-h',str(p)],text=True),p
        deps=needed(p)
        for name in deps:
            if name in EXTERNAL:external.add(name);continue
            dest=rt/name
            if not dest.exists():
                source=next((d/name for d in search if (d/name).is_file()),None)
                if not source:raise RuntimeError(f'Unresolved private dependency {name} of {p.name}')
                copy(source,dest)
            if dest not in seen:queue.append(dest)
        v=subprocess.check_output(['readelf','--version-info',str(p)],text=True)
        versions.update(re.findall(r'Name: GLIBC_(\d+\.\d+(?:\.\d+)?)',v))
        rows.append({'file':str(p.relative_to(package)),'sha256':sha(p),'needed':deps})
    return {'elf_files':rows,'external_platform_dependencies':sorted(external),'max_glibc_required':max(versions,key=lambda x:tuple(map(int,x.split('.')))),
            'application_isa':'-march=armv8-a; new executable cross-compiled for both targets',
            'private_library_isa':'Existing matching chip runtime reused; full CPU/ISA load validation pending on actual board',
            'gstreamer':'Board GStreamer >=1.22 plus actual source codec plugins. SDK cortex-a76 libraries are link inputs only, not shipped.',
            'efm':'Board libiav_efm.so.1 matching current firmware/SDK; DSPv6 EFM ABI requires board validation'}

def checksums(root):
    (root/'SHA256SUMS.txt').write_text(''.join(f'{sha(p)}  {p.relative_to(root)}\n' for p in sorted(root.rglob('*')) if p.is_file() and p.name!='SHA256SUMS.txt'))
