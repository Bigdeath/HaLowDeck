#!/usr/bin/env python3
"""Build a signed extension-only update. No device writes, no vendor binaries."""
import argparse,hashlib,struct,subprocess,pathlib,tempfile,os,lzma
NAMES=("settings-cli","web-config","mqtt-config","slot-runtime","live-source","supervisor")
def build(root,version,key,output,compressed=False):
    if not 1<=version<=2**32-1:raise ValueError("version out of range")
    payload=bytearray(b"JWB1"+struct.pack("<I",len(NAMES)))
    for i,name in enumerate(NAMES):
        p=root/name
        if p.is_symlink() or not p.is_file():raise ValueError("missing regular file: "+name)
        b=p.read_bytes()
        if not b.startswith(b"\x7fELF") or not 4<=len(b)<=256*1024:raise ValueError("invalid binary: "+name)
        payload+=struct.pack("<II",i,len(b))+b
    if len(payload)>1024*1024:raise ValueError("payload too large")
    magic=b"JWU1"
    if compressed:
        payload=lzma.compress(payload,format=lzma.FORMAT_XZ,check=lzma.CHECK_CRC32,filters=[{"id":lzma.FILTER_LZMA2,"dict_size":512*1024,"preset":3}])
        if len(payload)+116>128*1024:raise ValueError("compressed package exceeds safe internal package size")
        magic=b"JWU2"
    head=magic+b"JWT31V1\0"+struct.pack("<II",version,len(payload))+hashlib.sha256(payload).digest()
    with tempfile.TemporaryDirectory() as d:
        h=pathlib.Path(d)/"head";h.write_bytes(head)
        sig=subprocess.check_output(["openssl","pkeyutl","-sign","-inkey",str(key),"-rawin","-in",str(h)])
    if len(sig)!=64:raise ValueError("not an Ed25519 signature")
    with output.open("xb") as f:f.write(head+sig+payload)
    print(f"Signed extension-only release {version}, {output.stat().st_size} bytes")
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("--binaries",type=pathlib.Path,required=True);p.add_argument("--version",type=int,required=True);p.add_argument("--key",type=pathlib.Path,required=True);p.add_argument("--output",type=pathlib.Path,required=True);p.add_argument("--compressed",action="store_true");a=p.parse_args()
    build(a.binaries,a.version,a.key,a.output,a.compressed)
