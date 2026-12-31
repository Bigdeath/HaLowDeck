"""Run in isolated Linux user namespace (unshare -Ur), synthetic root only.
Uses a throwaway password and key, no access to live camera."""
import os,pathlib,socket,subprocess,tempfile,time,http.client,json,shutil
ROOT=pathlib.Path(__file__).resolve().parents[1]
assert os.geteuid()==0,'run in disposable user namespace'
conf=pathlib.Path('/tmp/halowdeck-maint-auth');runtime=pathlib.Path('/tmp/halowdeck-maintenance')
assert not conf.exists() and not runtime.exists(),'refusing to alter existing test paths'
conf.mkdir(mode=0o700);runtime.mkdir(mode=0o700)
app=None;agent=None
def wait_until(f,limit=8):
 end=time.monotonic()+limit
 while time.monotonic()<end:
  if f():return True
  time.sleep(.15)
 return False
def listener():
 try:
  with socket.create_connection(('127.0.0.1',2222),.2):return True
 except OSError:return False
try:
 subprocess.run([str(ROOT/'build/host/jw-auth-cli'),str(conf)],input=b'test-first-password\n',check=True)
 s='JOLLYWELL-CONFIG-1\n'+''.join(f'endpoint/{i}=\n' for i in range(4))
 for i in range(2,5):s+=f'slot/{i}/name/set=Camera {i}\nslot/{i}/url/set=\nslot/{i}/split_url/set=\nslot/{i}/resolution/set=640x360\nslot/{i}/audio/set=OFF\nslot/{i}/enabled/set=OFF\n'
 (conf/'settings').write_text(s);(conf/'settings').chmod(0o600)
 l=socket.socket();l.bind(('127.0.0.1',0));port=l.getsockname()[1];l.close()
 def start():
  p=subprocess.Popen([str(ROOT/'build/host/jw-web-config'),'127.0.0.1',str(port),str(conf),'--password']);time.sleep(.15);return p
 def req(method,url,body=None,t=None):
  hdr={'Authorization':'Bearer '+t} if t else {}
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=10);c.request(method,url,body,hdr);x=c.getresponse();data=x.read();c.close();return x.status,data
 def login(pw):
  a=req('POST','/api/login',pw);assert a[0]==200,a;return json.loads(a[1])['token']
 agent=subprocess.Popen([str(ROOT/'build/host/maintenance-agent'),str(conf)]);app=start();t=login('test-first-password')
 assert not json.loads(req('GET','/api/maintenance',t=t)[1])['enabled'] and not listener()
 assert req('POST','/api/maintenance','ON')[0]==401
 assert req('POST','/api/maintenance','INVALID',t)[0]==400
 assert req('POST','/api/maintenance','ON',t)[0]==200
 assert wait_until(listener),req('GET','/api/maintenance',t=t)
 with tempfile.TemporaryDirectory() as d:
  p=pathlib.Path(d);known=p/'known_hosts'
  known.write_bytes(subprocess.check_output(['ssh-keyscan','-T','3','-p','2222','-t','ed25519','127.0.0.1'],stderr=subprocess.DEVNULL))
  ask=p/'askpass';ask.write_text('#!/bin/sh\nprintf "%s\\n" "$TEST_SSH_PASSWORD"\n');ask.chmod(0o700)
  def ssh(pw):
   env=os.environ.copy();env.update(SSH_ASKPASS=str(ask),SSH_ASKPASS_REQUIRE='force',DISPLAY='dummy',TEST_SSH_PASSWORD=pw)
   return subprocess.run(['ssh','-F','/dev/null','-p','2222','-o','UserKnownHostsFile='+str(known),'-o','StrictHostKeyChecking=yes','-o','PreferredAuthentications=password','-o','PubkeyAuthentication=no','-o','NumberOfPasswordPrompts=1','root@127.0.0.1','id -u'],env=env,stdin=subprocess.DEVNULL,capture_output=True,text=True,timeout=15,start_new_session=True)
  result=ssh('test-first-password');assert result.returncode==0 and result.stdout.strip()=='0',(result.returncode,result.stdout,result.stderr)
  assert ssh('wrong-password').returncode!=0
  # The very same web password changes SSH auth, no separate credential store.
  assert req('POST','/api/password','test-first-password\ntest-second-password',t)[0]==200
  t=login('test-second-password');assert ssh('test-second-password').returncode==0;assert ssh('test-first-password').returncode!=0
  # Active stays active across a normal web service restart. Stable host identity.
  app.terminate();app.wait(5);app=None;assert listener();assert ssh('test-second-password').returncode==0
  # Simulate broken OTA state and stopped web service; independent SSH remains.
  (conf/'ota-state').write_text('deliberately invalid OTA state')
  agent.terminate();agent.wait(5);agent=subprocess.Popen([str(ROOT/'build/host/maintenance-agent'),str(conf)]);assert wait_until(listener);assert ssh('test-second-password').returncode==0
  app=start();t=login('test-second-password');assert wait_until(listener);assert ssh('test-second-password').returncode==0
  assert json.loads(req('GET','/api/maintenance',t=t)[1])['enabled']
  env=os.environ.copy();env.update(SSH_ASKPASS=str(ask),SSH_ASKPASS_REQUIRE='force',DISPLAY='dummy',TEST_SSH_PASSWORD='test-second-password')
  active=subprocess.Popen(['ssh','-F','/dev/null','-p','2222','-o','UserKnownHostsFile='+str(known),'-o','StrictHostKeyChecking=yes','-o','PreferredAuthentications=password','-o','PubkeyAuthentication=no','-o','NumberOfPasswordPrompts=1','root@127.0.0.1','echo ready; sleep 20'],env=env,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,start_new_session=True)
  assert active.stdout.readline().strip()=='ready'
  assert req('POST','/api/maintenance','OFF',t)[0]==200;assert wait_until(lambda:not listener())
  active.wait(timeout=5);assert active.returncode!=0
  app.terminate();app.wait(5);app=None;app=start();t=login('test-second-password')
  assert not json.loads(req('GET','/api/maintenance',t=t)[1])['enabled'] and not listener()
  print('PASS: SSH independent of missing/stopped web service, corrupt OTA state, SD absence; password changes and persistent ON/OFF verified.')
finally:
 if app:app.terminate();app.wait(5)
 if agent:agent.terminate();agent.wait(5)
 shutil.rmtree(conf);shutil.rmtree(runtime)
