from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,subprocess,tempfile,time,signal,shutil
ROOT=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);base=p/'app';base.mkdir();bindir=base/'bin';bindir.mkdir();conf=p/'conf';conf.mkdir(mode=0o700);r=p/'run';sd=p/'sd';sd.mkdir();mounts=p/'mounts';tools=p/'tools';tools.mkdir();log=p/'calls.log'
 mounts.write_text(f'/dev/mtdblock4 {conf} jffs2 rw,sync 0 0\ntmpfs {p} tmpfs rw,relatime 0 0\n')
 def copy_binary(src,dst):shutil.copyfile(src,dst);dst.chmod(0o700)
 copy_binary(str(_TEST_BIN/'jw-settings-cli'),bindir/'settings-cli');copy_binary(str(_TEST_BIN/'jw-ota-state'),base/'ota-state');copy_binary(str(_TEST_BIN/'jw-ota-verify'),base/'ota-verify')
 src=(ROOT/'firmware-build/base/boot.sh').read_text().replace('/app/jollywell',str(base)).replace('/conf/jollywell',str(conf)).replace('/tmp/jollywell',str(r)).replace('/mnt/sdcard/JollyWell',str(sd/'JollyWell')).replace('/proc/mounts',str(mounts)).replace(' /conf jffs2 ',f' {conf} jffs2 ').replace(' /tmp tmpfs ',f' {p} tmpfs ')
 boot=p/'boot.sh';boot.write_text(src);boot.chmod(0o700)
 def script(path,s):path.write_text('#!/bin/sh\n'+s+'\n');path.chmod(0o700)
 script(tools/'ifconfig','echo "wlan0   inet addr:192.168.10.8"')
 script(tools/'sleep','/bin/sleep 0.02')
 for n in ('web-config','mqtt-config'):
  script(bindir/n,f'echo "{n} $*" >> "{log}"; trap "exit 0" TERM INT; while true; do /bin/sleep .02; done')
 script(base/'run-slots.sh',f'echo "slots $*" >> "{log}"; trap "exit 0" TERM INT; while true; do /bin/sleep .02; done')
 env=os.environ.copy();env['PATH']=str(tools)+':'+env.get('PATH','')
 def execute(duration=.25):
  proc=subprocess.Popen([str(boot)],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,start_new_session=True)
  time.sleep(duration);proc.terminate()
  try:_,err=proc.communicate(timeout=3)
  except subprocess.TimeoutExpired:os.killpg(proc.pid,signal.SIGKILL);raise
  # Runtime lock persists in /tmp after stopping, normal device reboot clears it.
  shutil.rmtree(r)
 execute();assert not log.exists(),'unconfigured system must not start network services'
 subprocess.run([str(_TEST_BIN/'jw-auth-cli'),str(conf)],input=b'first-password\n',check=True)
 subprocess.run([str(_TEST_BIN/'jw-settings-cli'),str(conf),'endpoint','0','192.168.10.2:8554'],check=True)
 for field,value in [('url','rtsp://192.168.10.2:8554/test'),('enabled','ON')]:
  subprocess.run([str(_TEST_BIN/'jw-settings-cli'),str(conf),'set',f'slot/2/{field}/set',value],check=True)
 execute();s=log.read_text();assert 'web-config 192.168.10.8 8765' in s and 'slots' in s and 'mqtt-config' not in s
 log.unlink()
 # Trial package unavailable: pending flag cleared, optional service falls back.
 subprocess.run([str(base/'ota-state'),str(conf),'prepare','1','2'],check=True)
 execute();assert 'active=0 version=1' in subprocess.check_output([str(base/'ota-state'),str(conf),'status']).decode() and 'pending=0' in subprocess.check_output([str(base/'ota-state'),str(conf),'status']).decode()
 assert 'web-config' in log.read_text()
 print('PASS: unconfigured boot starts no network service; configured boot starts only selected services; missing SD trial fails back to base.')
