from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import hashlib,struct,pathlib,tempfile,subprocess
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);key=p/'test.pem';pub=p/'test.pub';head=p/'head';sig=p/'sig';pkg=p/'update.jwu'
 subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True,stdout=subprocess.DEVNULL)
 b=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER']);pub.write_bytes(b[-32:])
 payload=b'original test bundle';h=b'JWU1JWT31V1\0'+struct.pack('<II',2,len(payload))+hashlib.sha256(payload).digest();assert len(h)==52;head.write_bytes(h)
 subprocess.run(['openssl','pkeyutl','-sign','-inkey',str(key),'-rawin','-in',str(head),'-out',str(sig)],check=True);orig=h+sig.read_bytes()+payload;pkg.write_bytes(orig)
 def verify(v,ok=True):assert (subprocess.run([str(_TEST_BIN/'jw-ota-verify'),str(pkg),str(pub),str(v)],stdout=subprocess.PIPE).returncode==0)==ok
 verify(1);verify(2,False)
 for offset in (0,5,12,20,52,len(orig)-1):
  x=bytearray(orig);x[offset]^=1;pkg.write_bytes(x);verify(1,False)
 pkg.write_bytes(orig[:-1]);verify(1,False)
 print('PASS: independent OpenSSL Ed25519 signature accepted; rollback, target, header, signature, payload and truncation mutations rejected.')
