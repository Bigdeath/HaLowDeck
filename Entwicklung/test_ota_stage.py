from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import hashlib,struct,pathlib,tempfile,subprocess,os,sys,stat
sys.path.insert(0,str(pathlib.Path(__file__).parent/'firmware-build'))
from pack_update import build,NAMES
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);key=p/'test.pem';pub=p/'test.pub';head=p/'head';pkg=p/'update.jwu'
 subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True,stdout=subprocess.DEVNULL)
 pub.write_bytes(subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])[-32:])
 binaries=p/'binaries';binaries.mkdir()
 for i,name in enumerate(NAMES):(binaries/name).write_bytes(b'\x7fELF'+bytes([i])*100)
 build(binaries,2,key,pkg)
 original=pkg.read_bytes()
 def verify(stage,ok=True,version=1):
  r=subprocess.run([str(_TEST_BIN/'jw-ota-verify'),str(pkg),str(pub),str(version),'--stage',str(stage)],stdout=subprocess.PIPE)
  assert (r.returncode==0)==ok,(r.returncode,r.stdout)
 def new_dir(n):
  d=p/n;d.mkdir(mode=0o700);return d
 def make(payload):
  h=b'JWU1JWT31V1\0'+struct.pack('<II',2,len(payload))+hashlib.sha256(payload).digest();head.write_bytes(h)
  sig=subprocess.check_output(['openssl','pkeyutl','-sign','-inkey',str(key),'-rawin','-in',str(head)])
  pkg.write_bytes(h+sig+payload)
 stage=new_dir('good');verify(stage);assert (stage/'VERSION').read_text()=='2\n'
 for name in NAMES:assert (stage/name).read_bytes()==(binaries/name).read_bytes() and stat.S_IMODE((stage/name).stat().st_mode)==0o700
 # Signed duplicate id, oversized record, malformed ELF, trailing data.
 payload=original[116:]
 for i,mutation in enumerate((payload[:8]+struct.pack('<II',99,104)+payload[16:],payload[:12]+struct.pack('<I',999999)+payload[16:],payload[:16]+b'BAD!'+payload[20:],payload+b'X')):
  make(mutation);bad=new_dir('bad'+str(i));verify(bad,False);assert list(bad.iterdir())==[]
 # Tampered content and rollback cannot create files.
 x=bytearray(original);x[-1]^=1;pkg.write_bytes(x);bad=new_dir('tampered');verify(bad,False);assert not list(bad.iterdir())
 pkg.write_bytes(original);bad=new_dir('rollback');verify(bad,False,2);assert not list(bad.iterdir())
 # Preexisting symlink is untouched; no partial stages escape.
 bad=new_dir('symlink');(bad/NAMES[2]).symlink_to(p/'outside');verify(bad,False);assert (bad/NAMES[2]).is_symlink() and not (p/'outside').exists() and len(list(bad.iterdir()))==1
 print('PASS: stage exact fixed executable set, signed malformed/oversize/unknown records, tampering, downgrade, and symlink rejected without leftovers.')
