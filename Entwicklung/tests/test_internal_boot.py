"""Execute the new immutable loader against a real signed compressed internal
package and genuine state/verification helpers, with fake mount table.
No SD, no device access. Host test executable substitutes for MIPS services."""
from pathlib import Path
import tempfile,subprocess,os,time,shutil,signal,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'integration/firmware-build'));from pack_update import build,NAMES
def script(p,s):p.write_text('#!/bin/sh\n'+s+'\n');p.chmod(0o700)
def wait_until(f,limit=4):
 end=time.monotonic()+limit
 while time.monotonic()<end:
  if f():return True
  time.sleep(.025)
 return False
with tempfile.TemporaryDirectory() as d:
 p=Path(d);base=p/'app';base.mkdir();(base/'bin').mkdir();cm=p/'internal';cm.mkdir();conf=cm/'jollywell';conf.mkdir(mode=0o700);internal=conf/'ota-internal';internal.mkdir(mode=0o700);r=p/'run';tools=p/'tools';tools.mkdir();mnt=p/'mounts';log=p/'calls.log'
 for name in ('ota-state','ota-verify','ota-copy'):
  shutil.copyfile(ROOT/'build/host'/('jw-'+name),base/name);(base/name).chmod(0o700)
 key=p/'test.pem';subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True)
 (base/'trusted-key.bin').write_bytes(subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])[-32:])
 bins=p/'binaries';bins.mkdir()
 c=p/'mock.c';c.write_text('#include <stdlib.h>\n#include <stdio.h>\n#include <unistd.h>\nint main(void){FILE*f=fopen(getenv("TEST_LOG"),"a");if(f){fputs("STAGED9\\n",f);fclose(f);}for(;;)sleep(1);}')
 subprocess.run(['cc','-Os',str(c),'-o',str(bins/'web-config')],check=True)
 for name in NAMES:
  if name!='web-config':shutil.copyfile(bins/'web-config',bins/name)
 pkg=internal/'slot-a.jwu';build(bins,9,key,pkg,compressed=True);original=pkg.read_bytes()
 def state(*a):return subprocess.check_output([str(base/'ota-state'),str(conf),*a],text=True).strip()
 for a in [('init',),('prepare','1','9'),('begin',),('commit','1','9')]:state(*a)
 committed=state('status')
 (conf/'web-auth').write_text('fixture');(conf/'settings').write_text('disabled\n')
 script(base/'bin/settings-cli','exit 0')
 script(base/'bin/web-config',f'echo BASE8 >> "{log}"; trap "exit 0" TERM INT; while true; do /bin/sleep .05; done')
 script(tools/'ifconfig','echo "wlan0   inet addr:192.168.10.8"')
 script(tools/'sleep','/bin/sleep .025')
 mnt.write_text(f'/dev/mtdblock4 {cm} jffs2 rw,sync 0 0\ntmpfs {p} tmpfs rw,relatime 0 0\n')
 src=(ROOT/'integration/firmware-build/base/boot.sh').read_text().replace('/app/jollywell',str(base)).replace('/conf/jollywell',str(conf)).replace('/tmp/jollywell',str(r)).replace('/proc/mounts',str(mnt)).replace(' /conf jffs2 ',f' {cm} jffs2 ').replace(' /tmp tmpfs ',f' {p} tmpfs ')
 boot=p/'boot.sh';boot.write_text(src);boot.chmod(0o700)
 env=os.environ.copy();env['PATH']=str(tools)+':'+env.get('PATH','');env['TEST_LOG']=str(log)
 def start():return subprocess.Popen([str(boot)],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,start_new_session=True)
 def stop(proc):
  proc.terminate()
  try:proc.communicate(timeout=3)
  except subprocess.TimeoutExpired:os.killpg(proc.pid,signal.SIGKILL);raise
  shutil.rmtree(r)
 def seen(x):return log.exists() and x in log.read_text().splitlines()
 proc=start()
 try:
  assert wait_until(lambda:seen('STAGED9'));assert not seen('BASE8')
  assert (r/'selected-info').read_text()=='1 9\n';assert state('status')==committed
 finally:stop(proc)
 log.unlink();bad=bytearray(original);bad[-1]^=1;pkg.write_bytes(bad)
 proc=start()
 try:
  assert wait_until(lambda:seen('BASE8'));assert not seen('STAGED9')
  assert (r/'selected-info').read_text()=='0 8\n';assert state('status')==committed
  pkg.write_bytes(original)
  assert wait_until(lambda:seen('STAGED9'));assert (r/'selected-info').read_text()=='1 9\n'
 finally:stop(proc)
 print('PASS: confirmed internal build starts with no SD mount; tampering falls back to immutable build 8; corrected package loads and state stays intact.')
