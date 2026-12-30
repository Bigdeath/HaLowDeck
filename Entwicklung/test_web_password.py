from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,socket,subprocess,tempfile,time,http.client,json
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);s='JOLLYWELL-CONFIG-1\n'+''.join(f'endpoint/{i}=\n' for i in range(4))
 for i in range(2,5):s+=f'slot/{i}/name/set=Camera {i}\nslot/{i}/url/set=\nslot/{i}/split_url/set=\nslot/{i}/resolution/set=640x360\nslot/{i}/audio/set=OFF\nslot/{i}/enabled/set=OFF\n'
 (p/'settings').write_text(s);os.chmod(p/'settings',0o600)
 subprocess.run([str(_TEST_BIN/'jw-auth-cli'),d],input=b'first-password\n',check=True)
 assert b'first-password' not in (p/'web-auth').read_bytes() and (p/'web-auth').stat().st_mode&0o777==0o600
 sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
 app=subprocess.Popen([str(_TEST_BIN/'jw-web-config'),'127.0.0.1',str(port),d,'--password']);time.sleep(.12)
 def request(method,url,body=None,token=None,origin=None):
  hdr={}
  if token:hdr['Authorization']='Bearer '+token
  if origin:hdr['Origin']=origin
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=4);c.request(method,url,body,hdr);r=c.getresponse();data=r.read();c.close();return r.status,data
 def login(p):
  code,data=request('POST','/api/login',p);assert code==200,(code,data);return json.loads(data)['token']
 try:
  assert json.loads(request('GET','/api/auth-mode')[1])['password']
  assert request('GET','/api/config')[0]==401
  assert request('POST','/api/login','wrong-password')[0]==401
  assert request('POST','/api/login','first-password',origin='http://wrong.example')[0]==400
  first=login('first-password');assert len(first)==64 and request('GET','/api/config',token=first)[0]==200
  assert request('POST','/api/password','wrong-password\nsecond-password',first)[0]==401
  assert request('POST','/api/password','first-password\nsecond-password',first)[0]==200
  assert request('GET','/api/config',token=first)[0]==401
  second=login('second-password');assert first!=second
  assert request('POST','/api/logout','1',second)[0]==200 and request('GET','/api/config',token=second)[0]==401
  for i in range(5):assert request('POST','/api/login','first-password')[0]==401
  assert request('POST','/api/login','second-password')[0]==429
  print('PASS: password hashed on disk, login/session, origin check, password change, logout, rate limiting.')
 finally:app.terminate();app.wait(5)
