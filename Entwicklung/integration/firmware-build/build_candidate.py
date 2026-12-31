#!/usr/bin/env python3
"""Build a private app-partition review image from the exact owner's backup.
No hardware access, no firmware flashing, no vendor data exported separately.
Requires the verified squashfs tools and owner-selected raw public key for OTA.
"""
import argparse,hashlib,json,os,pathlib,re,shutil,stat,subprocess,tempfile
ROOT=pathlib.Path(__file__).resolve().parent
# OEM application-partition compatibility fingerprint, NOT a full flash backup or personal configuration.
ORIGINAL_SHA="577d4f138fa6d32698bc8f68c02c3da5527763e0ca113852f7d8316910c8cbf3"
PART_SIZE=0x5D0000
EPOCH=1640995200
HOOK=b'\n# Optional JollyWell service; OEM daemon remains independent.\nif [ -x /app/jollywell/maintenance-watch.sh ]; then\n    /app/jollywell/maintenance-watch.sh </dev/null >/dev/null 2>&1 &\nfi\nif [ -x /app/jollywell/boot.sh ]; then\n    /app/jollywell/boot.sh </dev/null >/tmp/halowdeck-start.log 2>&1 &\nfi\n'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(tool,*args,**kwargs):
    env=os.environ.copy();env['LC_ALL']='C';env['TZ']='UTC';env.pop('SOURCE_DATE_EPOCH',None)
    bindir=os.environ.get('SQUASHFS_BIN_DIR')
    executable=str(pathlib.Path(bindir)/tool) if bindir else tool
    return subprocess.run([executable,*map(str,args)],env=env,check=True,**kwargs)
def tree(root):
    result={}
    for p in (root,*sorted(root.rglob('*'))):
        n='.' if p==root else str(p.relative_to(root))
        st=p.lstat();kind='dir' if stat.S_ISDIR(st.st_mode) else 'link' if stat.S_ISLNK(st.st_mode) else 'file' if stat.S_ISREG(st.st_mode) else 'unsupported'
        if kind=='unsupported':raise ValueError("unsupported OEM inode "+n)
        result[n]=(kind,stat.S_IMODE(st.st_mode),int(st.st_mtime),os.readlink(p) if kind=='link' else sha(p) if kind=='file' else None)
    return result
def native_meta(img):
    lines=run('unsquashfs','-lln',img,capture_output=True,text=True).stdout.splitlines()
    result={}
    for line in lines:
        # mode, numeric uid/gid, size, date, time, path
        m=re.fullmatch(r'([drl-][rwxstST-]{9})\s+(\d+/\d+)\s+(\d+)\s+(\d{4}-\d{2}-\d{2})\s+(\d{2}:\d{2})\s+squashfs-root(?:/(.*))?',line)
        if not m:raise ValueError("unexpected native listing: "+line)
        path=m[6] or '.'
        if ' -> ' in path:path=path.split(' -> ',1)[0]
        if path in result:raise ValueError("duplicate native path")
        result[path]=(m[1],m[2],m[4],m[5])
    return result
def build(original,out,key,extension,shim):
    if shim.is_symlink() or not shim.is_file() or not shim.read_bytes().startswith(b"\x7fELF"): raise ValueError("invalid local stream compatibility module")
    if original.stat().st_size!=PART_SIZE or sha(original)!=ORIGINAL_SHA:raise ValueError("wrong original app partition")
    if out.exists():raise ValueError("output exists; refuse overwrite")
    if key.is_symlink() or key.stat().st_size!=32:raise ValueError("owner trusted raw Ed25519 public key must have 32 bytes")
    orig_meta=native_meta(original);assert all(v[1]=='0/0' for v in orig_meta.values())
    with tempfile.TemporaryDirectory(dir=ROOT,prefix='image-build-') as d:
        d=pathlib.Path(d);treepath=d/'orig';newfs=d/'new.squashfs';verify=d/'verify'
        run('unsquashfs','-processors','1','-no-xattrs','-d',treepath,original,stdout=subprocess.DEVNULL)
        old=tree(treepath);assert len(old)==len(orig_meta)
        init=treepath/'init/app_init.sh';orig_init=init.read_bytes()
        marker=b'/tmp/daemon @ipc\n'
        if orig_init.count(marker)!=1:raise ValueError("unexpected OEM init")
        init.write_bytes(orig_init.replace(marker,HOOK+marker,1))
        dest=treepath/'jollywell'
        allowed={"boot.sh","run-slots.sh","dhcp.sh","ota-apply.sh","ota-commit.sh","ota-rollback.sh","auth-cli","maintenance-agent","maintenance-watch.sh","ota-state","ota-copy","ota-verify","bin/settings-cli","bin/web-config","bin/mqtt-config","bin/slot-runtime","bin/live-source","bin/supervisor"}
        paths=list(extension.rglob("*"))
        if any(p.is_symlink() or not (p.is_file() or p.is_dir()) for p in paths):raise ValueError("extension contains unexpected file type")
        if {str(p.relative_to(extension)) for p in paths if p.is_file()}!=allowed:raise ValueError("extension contains missing or unexpected files")
        dest.mkdir();(dest/"bin").mkdir()
        module=treepath/"lib/libgv_onvif_rtsp.so"
        if module.exists() or module.is_symlink(): raise ValueError("original ONVIF library already exists; refuse overwrite")
        shutil.copyfile(shim,module);module.chmod(0o644);os.utime(module,(EPOCH,EPOCH))
        for name in sorted(allowed):
            shutil.copy2(extension/name,dest/name);(dest/name).chmod(0o755)
        shutil.copyfile(key,dest/"trusted-key.bin");(dest/"trusted-key.bin").chmod(0o644)
        # Keep new material deterministic, and preserve original inode metadata.
        for p in [dest,*dest.rglob('*')]:
            if p.is_symlink():raise ValueError("extension must not contain links")
            os.utime(p,(EPOCH,EPOCH))
        for path,meta in old.items():
            p=treepath if path=='.' else treepath/path
            # Directory and modified init timestamps restored; unchanged bytes never touched.
            if meta[0]=='dir' or path=='init/app_init.sh':os.utime(p,(meta[2],meta[2]),follow_symlinks=False)
            if meta[0]!='link':p.chmod(meta[1])
        run('mksquashfs',treepath,newfs,'-noappend','-comp','xz','-b','65536','-all-root','-no-xattrs','-processors','1','-mkfs-time',str(EPOCH),'-no-progress',stdout=subprocess.DEVNULL)
        if newfs.stat().st_size>PART_SIZE:raise ValueError("app partition overflow")
        run('unsquashfs','-processors','1','-no-xattrs','-d',verify,newfs,stdout=subprocess.DEVNULL)
        result=tree(verify);new_meta=native_meta(newfs)
        for path,meta in old.items():
            if path=='init/app_init.sh':
                assert result[path][:3]==meta[:3] and (verify/path).read_bytes()==orig_init.replace(marker,HOOK+marker,1)
            else:assert result[path]==meta,(path,meta,result.get(path))
            assert new_meta[path]==orig_meta[path],(path,orig_meta[path],new_meta[path])
        additions={n for n in result if n not in old};assert all(n=='lib/libgv_onvif_rtsp.so' or n=='jollywell' or n.startswith('jollywell/') for n in additions)
        for n in additions:
            assert new_meta[n][1]=='0/0'
            if n.startswith('jollywell/') and result[n][0]=='file' and n!='jollywell/trusted-key.bin':assert new_meta[n][0]=='-rwxr-xr-x',(n,new_meta[n])
            if result[n][0]=='file':assert (verify/n).read_bytes()==(treepath/n).read_bytes()
        assert (verify/'lib/libgv_onvif_rtsp.so').read_bytes()==shim.read_bytes()
        with out.open('xb') as f:
            data=newfs.read_bytes();f.write(data);f.write(b'\xff'*(PART_SIZE-len(data)))
        stats={'original_sha256':ORIGINAL_SHA,'output_sha256':sha(out),'partition_bytes':PART_SIZE,'squashfs_bytes':newfs.stat().st_size,'free_partition_bytes':PART_SIZE-newfs.stat().st_size,'unchanged_oem_paths':len(old)-1,'changed_oem_paths':['init/app_init.sh'],'added_paths':sorted(additions),'trusted_ota_key':key is not None,'hardware_validation':False,'flash_authorized':False}
        out.with_suffix(out.suffix+'.report.json').write_text(json.dumps(stats,indent=2)+'\n')
        print(json.dumps({k:v for k,v in stats.items() if k!='added_paths'},indent=2))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--original',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);p.add_argument('--trusted-key',type=pathlib.Path,required=True);p.add_argument('--extension',type=pathlib.Path,default=ROOT.parent/'build/extension');p.add_argument('--shim',type=pathlib.Path,required=True);a=p.parse_args()
    build(a.original.resolve(),a.output.resolve(),a.trusted_key.absolute(),a.extension.absolute(),a.shim.resolve())
