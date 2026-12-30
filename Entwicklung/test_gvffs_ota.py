from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,socket,subprocess,tempfile,time,http.client,json,sys,hashlib
sys.path.insert(0,str(pathlib.Path(__file__).parent/'firmware-build'))
from pack_update import build,NAMES
ROOT=pathlib.Path(__file__).resolve().parent
def run(args,**kw):return subprocess.run(args,cwd=ROOT,check=True,**kw)
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);base=p/'app';base.mkdir();conf=p/'conf';conf.mkdir(mode=0o700);sd=p/'sd';sd.mkdir();runtime=p/'runtime';runtime.mkdir();mnt=p/'mounts'
 mnt.write_text(f'/dev/mmcblk0p1 {sd} gvffs rw,relatime 0 0\n')
 mock=p/'mock.so';run(['cc','-shared','-fPIC','test_gvffs_rename_mock.c','-ldl','-o',str(mock)])
 env=os.environ.copy();env['LD_PRELOAD']=str(mock)
 for name in ('ota-state','ota-verify','ota-copy'):
  (base/name).write_bytes(pathlib.Path(str(_TEST_BIN/('jw-'+name))).read_bytes());(base/name).chmod(0o700)
 for name in ('ota-apply.sh','ota-commit.sh','ota-rollback.sh'):
  s=(ROOT/'firmware-build/base'/name).read_text().replace('/app/jollywell',str(base)).replace('/conf/jollywell',str(conf)).replace('/mnt/sdcard/JollyWell',str(sd/'JollyWell')).replace('/mnt/sdcard ',str(sd)+' ').replace('/tmp/jollywell',str(runtime)).replace('/proc/mounts',str(mnt))
  (base/name).write_text(s);(base/name).chmod(0o700)
 key=p/'test.pem';run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)])
 (base/'trusted-key.bin').write_bytes(subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])[-32:])
 binaries=p/'bin';binaries.mkdir()
 for i,name in enumerate(NAMES):(binaries/name).write_bytes(b'\x7fELF'+bytes([i])*100)
 packages={}
 for version in (2,3,4,5):
  pkg=p/f'update{version}.jwu';build(binaries,version,key,pkg);packages[version]=pkg.read_bytes()
 def state(*a):return subprocess.check_output([str(base/'ota-state'),str(conf),*a]).decode().strip()
 state('init')
 run([str(_TEST_BIN/'jw-auth-cli'),str(conf)],input=b'first-password\n')
 run([str(_TEST_BIN/'jw-settings-cli'),str(conf),'init'])
 binary=p/'web'
 args=['cc','-std=c99','-O2','-Wno-misleading-indentation',f'-DJW_OTA_BASE="{base}"',f'-DJW_OTA_SD="{sd}"',f'-DJW_OTA_CONF="{conf}"',f'-DJW_OTA_MOUNTS="{mnt}"','jw_web_config.c','jw_config_store.c','jw_slot_config.c','jw_password.c','jw_crypto.c','jw_mqtt_settings.c','jw_ota_web.c','-o',str(binary)]
 run(args)
 sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
 app=subprocess.Popen([str(binary),'127.0.0.1',str(port),str(conf),'--password'],env=env);time.sleep(.12)
 def request(method,url,body=None,token=None):
  hdr={}
  if token:hdr['Authorization']='Bearer '+token
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=10);c.request(method,url,body,hdr);r=c.getresponse();data=r.read();c.close();return r.status,data
 def post(path,b,code=200):
  r=request('POST',path,b,token);assert r[0]==code,r;return r[1]
 def activate(version,slot):
  assert json.loads(post('/api/ota/upload',packages[version]))['version']==version
  assert (sd/'JollyWell'/'update.jwu').read_bytes()==packages[version]
  post('/api/ota/apply','CONFIRM')
  assert f'pending={slot} pending_version={version}' in state('status')
  expected='slot-a.jwu' if slot==1 else 'slot-b.jwu'
  assert (sd/'JollyWell'/expected).read_bytes()==packages[version]
  assert state('begin')==f'trial {slot} {version}'
  (runtime/'trial-info').write_text(f'{slot} {version}\n')
  post('/api/ota/commit','CONFIRM');assert state('begin')==f'active {slot} {version}'
 try:
  token=json.loads(request('POST','/api/login','first-password')[1])['token']
  activate(2,1);activate(3,2)
  # Simulate interruption after rotation and before immutable state prepare.
  directory=sd/'JollyWell';(directory/'slot-a.jwu').rename(directory/'slot-a.backup')
  (directory/'slot-a.jwu').write_bytes(packages[4])
  activate(4,1);activate(5,2)
  assert sorted(x.name for x in (sd/'JollyWell').iterdir())==['slot-a.jwu','slot-b.jwu','update.jwu']
  post('/api/ota/rollback','CONFIRM');assert state('begin')=='active 1 4'
  print('PASS: emulated GVFFS EEXIST: four consecutive OTA uploads, both A/B slot overwrites, rollback, no orphan archives.')
 finally:
  app.terminate();app.wait(timeout=5)
