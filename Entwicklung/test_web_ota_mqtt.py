from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,socket,subprocess,tempfile,time,http.client,json,sys,shutil
sys.path.insert(0,str(pathlib.Path(__file__).parent/'firmware-build'))
from pack_update import build,NAMES
ROOT=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);base=p/'app';base.mkdir();conf=p/'conf';conf.mkdir(mode=0o700);sd=p/'sd';sd.mkdir();runtime=p/'runtime';runtime.mkdir();mnt=p/'mounts'
 mnt.write_text(f'/dev/mmcblk0p1 {sd} vfat rw,relatime 0 0\n')
 for name in ('ota-state','ota-verify','ota-copy'):
  shutil.copyfile(str(_TEST_BIN/('jw-'+name)),base/name);(base/name).chmod(0o700)
 for name in ('ota-apply.sh','ota-commit.sh','ota-rollback.sh'):
  s=(ROOT/'firmware-build/base'/name).read_text().replace('/app/jollywell',str(base)).replace('/conf/jollywell',str(conf)).replace('/mnt/sdcard/JollyWell',str(sd/'JollyWell')).replace('/mnt/sdcard ',str(sd)+' ').replace('/tmp/jollywell',str(runtime)).replace('/proc/mounts',str(mnt))
  (base/name).write_text(s);(base/name).chmod(0o700)
 key=p/'test.pem';subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True,stdout=subprocess.DEVNULL)
 (base/'trusted-key.bin').write_bytes(subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])[-32:])
 binaries=p/'bin';binaries.mkdir()
 for i,name in enumerate(NAMES):(binaries/name).write_bytes(b'\x7fELF'+bytes([i])*100)
 pkg=p/'update.jwu';build(binaries,2,key,pkg)
 def state(*a):return subprocess.check_output([str(base/'ota-state'),str(conf),*a]).decode().strip()
 state('init')
 subprocess.run([str(_TEST_BIN/'jw-auth-cli'),str(conf)],input=b'first-password\n',check=True)
 subprocess.run([str(_TEST_BIN/'jw-settings-cli'),str(conf),'init'],check=True)
 binary=p/'web'
 args=['cc','-std=c99','-O2','-Wno-misleading-indentation',f'-DJW_OTA_BASE="{base}"',f'-DJW_OTA_SD="{sd}"',f'-DJW_OTA_CONF="{conf}"',f'-DJW_OTA_MOUNTS="{mnt}"','jw_web_config.c','jw_config_store.c','jw_slot_config.c','jw_password.c','jw_crypto.c','jw_mqtt_settings.c','jw_ota_web.c','-o',str(binary)]
 subprocess.run(args,cwd=ROOT,check=True)
 sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
 app=subprocess.Popen([str(binary),'127.0.0.1',str(port),str(conf),'--password']);time.sleep(.12)
 def request(method,url,body=None,token=None):
  hdr={}
  if token:hdr['Authorization']='Bearer '+token
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=10);c.request(method,url,body,hdr);r=c.getresponse();data=r.read();c.close();return r.status,data
 def post(path,b,code=200):
  r=request('POST',path,b,token);assert r[0]==code,r;return r[1]
 try:
  assert request('POST','/api/ota/upload',pkg.read_bytes())[0]==401
  token=json.loads(request('POST','/api/login','first-password')[1])['token']
  st=json.loads(request('GET','/api/ota',token=token)[1]);assert st['available'] and 'active=0 version=1' in st['state']
  assert json.loads(post('/api/mqtt','192.168.10.2\n1883\nmy_cam\nuser\nprivate-pw'))['configured']
  assert b'private-pw' not in request('GET','/api/mqtt',token=token)[1]
  assert (conf/'mqtt-settings').stat().st_mode&0o777==0o600
  old=(conf/'mqtt-settings').read_bytes();post('/api/mqtt','8.8.8.8\n1883\nmy_cam\nuser\npw',400);assert (conf/'mqtt-settings').read_bytes()==old
  assert not json.loads(post('/api/mqtt','OFF'))['configured']
  assert json.loads(post('/api/ota/upload',pkg.read_bytes()))['version']==2
  out=sd/'JollyWell'/'update.jwu';assert out.read_bytes()==pkg.read_bytes()
  tampered=bytearray(pkg.read_bytes());tampered[-1]^=1;post('/api/ota/upload',bytes(tampered),400);assert out.read_bytes()==pkg.read_bytes()
  post('/api/ota/apply','NO',400);assert 'pending=0' in state('status')
  post('/api/ota/apply','CONFIRM');assert 'pending=1 pending_version=2' in state('status')
  assert (sd/'JollyWell'/'slot-a.jwu').read_bytes()==pkg.read_bytes()
  assert state('begin')=='trial 1 2';(runtime/'trial-info').write_text('1 2\n')
  post('/api/ota/commit','CONFIRM');assert state('begin')=='active 1 2'
  post('/api/ota/upload',pkg.read_bytes(),400)
  post('/api/ota/rollback','CONFIRM');assert state('begin')=='active 0 1'
  mnt.write_text('');assert not json.loads(request('GET','/api/ota',token=token)[1])['available']
  print('PASS: authenticated MQTT settings + secret redaction, signed SD upload, explicit apply, trial commit, rollback and no-card rejection.')
 finally:app.terminate();app.wait(5)
