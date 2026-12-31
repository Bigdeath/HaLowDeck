#!/usr/bin/env python3
"""Generate owner-specific config files locally, never transmit plaintext password."""
import argparse,getpass,hashlib,os,pathlib,re,secrets,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
def choose_dir(path):
    path=path.absolute()
    if path.exists():raise ValueError("Output directory exists, will not overwrite.")
    # Keep generated secrets outside tracked files by default.
    if path.is_relative_to(ROOT) and not path.is_relative_to(ROOT/'.halowdeck-private'):
        raise ValueError("Use .halowdeck-private or a directory outside the source tree.")
    path.mkdir(mode=0o700,parents=True,exist_ok=False)
    path.chmod(0o700)
    return path
def write_private(path,data):
    with os.fdopen(os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"wb") as f:f.write(data)
def make_config(path,password,pin):
    raw=password.encode("utf-8")
    if not 8<=len(raw)<=128 or any(c<32 or c==127 for c in raw):raise ValueError("Password must have 8–128 UTF-8 bytes without control characters.")
    if not re.fullmatch(r"[0-9]{6}",pin):raise ValueError("Virtual LDT PIN must have six digits.")
    salt=secrets.token_bytes(16)
    auth=b"JWA1"+salt+hashlib.pbkdf2_hmac("sha256",hashlib.sha256(raw).digest(),salt,60000)
    macs=[]
    while len(macs)<3:
        mac="02:"+":".join(f"{i:02x}" for i in secrets.token_bytes(5))
        if mac not in macs:macs.append(mac)
    lines=["JOLLYWELL-CONFIG-1"]+[f"endpoint/{i}=" for i in range(4)]
    for slot in (2,3,4):
        for field,val in (("name",f"Kamera {slot}"),("url",""),("split_url",""),("resolution","640x360"),("audio","OFF"),("enabled","OFF")):
            lines.append(f"slot/{slot}/{field}/set={val}")
    path=choose_dir(path)
    write_private(path/"settings",("\n".join(lines)+"\n").encode())
    write_private(path/"web-auth",auth)
    write_private(path/"slot-identities",(" ".join([pin,*macs])+"\n").encode("ascii"))
    return macs
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=pathlib.Path,default=ROOT/".halowdeck-private"/"provision")
    args=parser.parse_args()
    pw=getpass.getpass("Local web password (8+ characters): ")
    if pw!=getpass.getpass("Repeat password: "):sys.exit("Passwords do not match.")
    pin=getpass.getpass("Six-digit LDT PIN for the virtual devices (your compatible monitor): ")
    try:macs=make_config(args.output,pw,pin)
    except (ValueError,OSError) as exc:sys.exit(str(exc))
    del pw,pin
    print("Private files prepared. No plaintext web password saved.")
    print("Virtual camera MAC addresses to assign to monitor slots 2–4:")
    for i,mac in enumerate(macs,2):print(i,mac)
    print("RTSP sources are intentionally blank and disabled until configured in the UI.")
if __name__=="__main__":main()
