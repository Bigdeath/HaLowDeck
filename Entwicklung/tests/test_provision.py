import os,pathlib,tempfile,sys,hashlib,hmac,re
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from provision import make_config
from monitor_slots import patch
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d)
 macs=make_config(p/"private","fixture-only-password","123456")
 assert len(set(macs))==3 and all(re.fullmatch(r"02(?::[0-9a-f]{2}){5}",m) for m in macs)
 a=(p/"private"/"web-auth").read_bytes()
 assert a[:4]==b"JWA1" and len(a)==52
 assert hmac.compare_digest(a[20:],hashlib.pbkdf2_hmac("sha256",hashlib.sha256(b"fixture-only-password").digest(),a[4:20],60000))
 assert (p/"private").stat().st_mode&0o777==0o700
 for f in (p/"private").iterdir():assert f.stat().st_mode&0o777==0o600
 data=b"[device]\r\ndevice0 = 02:00:00:00:00:01\r\ndevice1 = \r\ndevice2 =\r\ndevice3 = \r\n[other]\r\nkey = unchanged\r\n"
 out=patch(data,p/"private"/"slot-identities")
 assert b"device0 = 02:00:00:00:00:01\r\n" in out and b"[other]\r\nkey = unchanged\r\n" in out
 for n,m in enumerate(macs,1):assert re.search(rb"device"+str(n).encode()+rb" =[ ]*"+m.upper().encode()+rb"\r\n",out)
 try:patch(out,p/"private"/"slot-identities")
 except ValueError:pass
 else:raise AssertionError("existing slots must not be overwritten")
 assert b"rtsp://" not in (p/"private"/"settings").read_bytes()
 assert b"fixture-only-password" not in a
 print("PASS: random private identities and hashed password; monitor slot 1 and unrelated fields preserved, nonempty slots refused.")
