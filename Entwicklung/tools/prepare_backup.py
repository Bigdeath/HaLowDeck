#!/usr/bin/env python3
"""Validate two owner-provided camera backups; extract private partition copies."""
import argparse,hashlib,json,pathlib,subprocess,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
PARTS={"uboot":(0,0x40000),"kernel":(0x40000,0x1c0000),"rootfs":(0x200000,0xf0000),"app":(0x2f0000,0x5d0000),"config":(0x8c0000,0x60000),"music":(0x920000,0x6e0000)}
def sha(data):return hashlib.sha256(data).hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument("--first",type=pathlib.Path,required=True);p.add_argument("--second",type=pathlib.Path,required=True);p.add_argument("--output",type=pathlib.Path,default=ROOT/".halowdeck-private"/"backup");p.add_argument("--extract",action="store_true");a=p.parse_args()
 try:
  if a.first.resolve()==a.second.resolve():raise ValueError("Provide two independent reads, not the same file.")
  for file in (a.first,a.second):
   if file.is_symlink() or file.stat().st_size!=0x1000000:raise ValueError("Expected two regular, exact 16-MiB camera dumps.")
  data=a.first.read_bytes()
  if data!=a.second.read_bytes():raise ValueError("Independent dumps differ. Stop and resolve before writing.")
  if sha(data[0x2f0000:0x8c0000])!="577d4f138fa6d32698bc8f68c02c3da5527763e0ca113852f7d8316910c8cbf3":raise ValueError("OEM application partition is not the verified hardware revision. Stop.")
  dest=a.output.absolute()
  if dest.is_relative_to(ROOT) and not dest.is_relative_to(ROOT/'.halowdeck-private'):raise ValueError("Use private output outside source or .halowdeck-private.")
  dest.mkdir(mode=0o700,parents=True,exist_ok=False);dest.chmod(0o700)
  manifest={}
  for n,(off,size) in PARTS.items():
   out=dest/(n+".bin");b=data[off:off+size];out.write_bytes(b);out.chmod(0o600)
   manifest[n]={"offset":hex(off),"bytes":size,"sha256":sha(b)}
  m=dest/"private-backup-manifest.json";m.write_text(json.dumps({"full_sha256":sha(data),"partitions":manifest},indent=2)+"\n");m.chmod(0o600)
  if a.extract:
   for n in ("rootfs","app"):
    subprocess.run(["unsquashfs","-no-xattrs","-d",str(dest/("oem-"+n)),str(dest/(n+".bin"))],check=True)
  print("PASS: verified matching full backups and known OEM app revision; private partitions extracted.")
 except (ValueError,OSError,subprocess.CalledProcessError) as e:sys.exit(str(e))
if __name__=="__main__":main()
