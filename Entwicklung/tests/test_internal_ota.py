"""Full host OTA workflow on a simulated internal filesystem. Real Ed25519
verification, real compressed package parser, real state/copy helpers, real
HTTP server, no SD path. No hardware operations."""
from pathlib import Path
import tempfile,subprocess,os,time,shutil,socket,http.client,json,sys,struct,hashlib,lzma
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'integration/firmware-build'))
from pack_update import build,NAMES
with tempfile.TemporaryDirectory() as d:
 p=Path(d);base=p/'app';base.mkdir();cm=p/'internal-mount';cm.mkdir();conf=cm/'jollywell';conf.mkdir(mode=0o700)
 internal=conf/'ota-internal';internal.mkdir(mode=0o700)
 r=p/'runtime';r.mkdir(mode=0o700);upload=r/'ota-upload';upload.mkdir(mode=0o700)
 mnt=p/'mounts';mnt.write_text(f'/dev/mtdblock4 {cm} jffs2 rw,sync 0 0\n')
 for name in ('ota-state','ota-verify','ota-copy'):
  shutil.copyfile(ROOT/'build/host'/('jw-'+name),base/name);(base/name).chmod(0o700)
 for name in ('ota-apply.sh','ota-commit.sh','ota-rollback.sh'):
  s=(ROOT/'integration/firmware-build/base'/name).read_text().replace('/app/jollywell',str(base)).replace('/conf/jollywell',str(conf)).replace('/tmp/jollywell',str(r)).replace('/proc/mounts',str(mnt)).replace(' /conf jffs2 ',f' {cm} jffs2 ')
  (base/name).write_text(s);(base/name).chmod(0o700)
 key=p/'test-private.pem';subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True)
 pub=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])[-32:];(base/'trusted-key.bin').write_bytes(pub)
 # Reproduce exact legacy user's confirmed base7 state and migrate only a strictly newer installed base.
 (conf/'ota-state').write_text('JWS1 0 0 0 0 7 7 0 7\n');(conf/'ota-state').chmod(0o600)
 def state(*a):return subprocess.check_output([str(base/'ota-state'),str(conf),*a],text=True).strip()
 state('init');assert state('status')=='active=0 version=8 previous=0 previous_version=8 pending=0 pending_version=0 attempted=0 floor=8'
 subprocess.run([str(ROOT/'build/host/jw-auth-cli'),str(conf)],input=b'first-password\n',check=True)
 # Use the actual newly built MIPS binaries, never execute them on the host.
 binaries=ROOT/'build/ota-bin'
 pkg=p/'update9.jwu';build(binaries,9,key,pkg,compressed=True);assert pkg.stat().st_size<=128*1024
 raw=p/'legacy.jwu';build(binaries,9,key,raw,compressed=False)
 assert subprocess.run([str(base/'ota-verify'),str(raw),str(base/'trusted-key.bin'),'8','--inspect-internal'],capture_output=True).returncode!=0
 stage=p/'staged';stage.mkdir(mode=0o700)
 assert subprocess.run([str(base/'ota-verify'),str(pkg),str(base/'trusted-key.bin'),'8','--stage',str(stage)],capture_output=True).returncode==0
 for n in NAMES:assert (stage/n).read_bytes()==(binaries/n).read_bytes()
 # Signed malicious XZ expansion beyond the 1 MiB output bound is refused.
 compressed=lzma.compress(b'Z'*(1024*1024+1),format=lzma.FORMAT_XZ,check=lzma.CHECK_CRC32)
 head=b'JWU2JWT31V1\0'+struct.pack('<II',9,len(compressed))+hashlib.sha256(compressed).digest()
 (p/'head').write_bytes(head);sig=subprocess.check_output(['openssl','pkeyutl','-sign','-inkey',str(key),'-rawin','-in',str(p/'head')])
 bomb=p/'bomb.jwu';bomb.write_bytes(head+sig+compressed)
 assert subprocess.run([str(base/'ota-verify'),str(bomb),str(base/'trusted-key.bin'),'8','--inspect-internal'],capture_output=True).returncode!=0
 # Fake storage mount table, actual helpers and file I/O, no SD mount.
 web=p/'web';inc=ROOT/'integration';src=ROOT/'src'
 args=['cc','-std=gnu11','-O2','-DJW_RTSP_EMBED',f'-I{inc}',f'-I{src}',
 f'-DJW_OTA_BASE="{base}"',f'-DJW_OTA_CONF="{conf}"',f'-DJW_OTA_CONF_MOUNT="{cm}"',f'-DJW_OTA_RUNTIME="{r}"',f'-DJW_OTA_MOUNTS="{mnt}"']
 args += [str(inc/x) for x in ('jw_web_config.c','jw_config_store.c','jw_slot_config.c','jw_password.c','jw_crypto.c','jw_mqtt_settings.c','jw_ota_web.c')]
 args += [str(src/x) for x in ('native_service.c','mdq.c','rtsp.c','maintenance_client.c')]
 xz=inc/'third_party/xz';args+=['-DXZ_DEC_SINGLE',f'-I{xz}']+[str(xz/x) for x in ('xz_crc32.c','xz_dec_lzma2.c','xz_dec_stream.c')];subprocess.run(args+['-o',str(web)],check=True)
 sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
 app=subprocess.Popen([str(web),'127.0.0.1',str(port),str(conf),'--password']);time.sleep(.12)
 def request(method,url,body=None,t=None):
  hdr={'Authorization':'Bearer '+t} if t else {}
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=10);c.request(method,url,body,hdr);x=c.getresponse();data=x.read();c.close();return x.status,data
 try:
  assert request('POST','/api/ota/upload',b'unauthorized')[0]==401
  t=json.loads(request('POST','/api/login','first-password')[1])['token']
  def post(path,b,code=200):
   res=request('POST',path,b,t);assert res[0]==code,res;return res[1]
  assert json.loads(request('GET','/api/ota',t=t)[1])['storage']=='internal'
  assert json.loads(post('/api/ota/upload',pkg.read_bytes()))['version']==9
  assert (upload/'update.jwu').read_bytes()==pkg.read_bytes()
  bad=bytearray(pkg.read_bytes());bad[-1]^=1;post('/api/ota/upload',bytes(bad),400);assert (upload/'update.jwu').read_bytes()==pkg.read_bytes()
  post('/api/ota/apply','NO',400);assert 'pending=0' in state('status')
  post('/api/ota/apply','CONFIRM');assert 'pending=1 pending_version=9' in state('status')
  assert (internal/'slot-a.jwu').read_bytes()==pkg.read_bytes()
  assert state('begin')=='trial 1 9';(r/'trial-info').write_text('1 9\n')
  post('/api/ota/commit','CONFIRM');assert state('begin')=='active 1 9'
  # Reboot: delete temporary upload + stage, internal package still verifies.
  (upload/'update.jwu').unlink();assert state('begin')=='active 1 9'
  assert subprocess.check_output([str(base/'ota-verify'),str(internal/'slot-a.jwu'),str(base/'trusted-key.bin'),'8','--inspect-internal'],text=True).strip()=='9'
  p8=p/'update10.jwu';build(binaries,10,key,p8,compressed=True)
  post('/api/ota/upload',p8.read_bytes());post('/api/ota/apply','CONFIRM');assert state('begin')=='trial 2 10'
  (r/'trial-info').write_text('2 10\n');post('/api/ota/commit','CONFIRM');assert state('begin')=='active 2 10'
  post('/api/ota/rollback','CONFIRM');assert state('begin')=='active 1 9'
  # New trial retires only inactive previous image; failure returns to current active.
  p9=p/'update11.jwu';build(binaries,11,key,p9,compressed=True)
  post('/api/ota/upload',p9.read_bytes());post('/api/ota/apply','CONFIRM');assert state('begin')=='trial 2 11'
  assert state('begin')=='active 1 9';assert (internal/'slot-a.jwu').read_bytes()==pkg.read_bytes()
  print('PASS: new base migration, compressed Ed25519 package, bounded signed XZ, HTTP/RAM upload, internal A/B adoption, simulated reboot without SD, rollback and trial interruption; active package retained.')
 finally:app.terminate();app.wait(5)
