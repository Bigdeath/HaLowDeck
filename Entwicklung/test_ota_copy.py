from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,tempfile,subprocess
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);a=p/'src';b=p/'dst';a.mkdir();b.mkdir();data=b'A'*200;(a/'update.jwu').write_bytes(data)
 def cp(s='update.jwu',t='slot-a.jwu',ok=True):
  r=subprocess.run([str(_TEST_BIN/'jw-ota-copy'),str(a),s,str(b),t]);assert (r.returncode==0)==ok
 cp();assert (b/'slot-a.jwu').read_bytes()==data
 cp('../update.jwu',ok=False)
 (b/'slot-b.jwu').symlink_to(p/'outside');cp(t='slot-b.jwu',ok=False);assert not (p/'outside').exists()
 (a/'update.jwu').unlink();(a/'update.jwu').symlink_to(p/'outside');cp(ok=False);assert (b/'slot-a.jwu').read_bytes()==data
 (a/'update.jwu').unlink();(a/'update.jwu').write_bytes(b'A'*(1024*1024+117));cp(ok=False);assert (b/'slot-a.jwu').read_bytes()==data
 print('PASS: bounded atomic OTA copy, traversal, symlink, oversized and preexisting destination safeguards.')
