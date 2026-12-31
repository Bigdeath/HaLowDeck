import os,pathlib,socket,subprocess,tempfile,time,http.client,json
ROOT=pathlib.Path(__file__).resolve().parents[1]
BIN=ROOT/'build/host'
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);s='JOLLYWELL-CONFIG-1\n'+''.join(f'endpoint/{i}=\n' for i in range(4))
 for i in range(2,5):s+=f'slot/{i}/name/set=Camera {i}\nslot/{i}/url/set=\nslot/{i}/split_url/set=\nslot/{i}/resolution/set=640x360\nslot/{i}/audio/set=OFF\nslot/{i}/enabled/set=OFF\n'
 (p/'settings').write_text(s);os.chmod(p/'settings',0o600)
 subprocess.run([str(BIN/'jw-auth-cli'),d],input=b'first-password\n',check=True)
 l=socket.socket();l.bind(('127.0.0.1',0));port=l.getsockname()[1];l.close()
 def start():
  q=subprocess.Popen([str(BIN/'jw-web-config'),'127.0.0.1',str(port),d,'--password']);time.sleep(.12);return q
 app=start()
 def request(method,u,body=None,t=None):
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=4);c.request(method,u,body,{'Authorization':'Bearer '+t} if t else {});r=c.getresponse();b=r.read();c.close();return r.status,b
 def login():
  code,b=request('POST','/api/login','first-password');assert code==200;return json.loads(b)['token']
 try:
  assert request('GET','/api/native-stream')[0]==401
  assert request('POST','/api/native-stream','ON\n127.0.0.1\n1\nh264\npcma')[0]==401
  t=login();code,b=request('GET','/api/native-stream',t=t);assert code==200;v=json.loads(b);assert not v['enabled'] and not v['running']
  assert request('POST','/api/mqtt-name','Unauthorized')[0]==401
  assert json.loads(request('GET','/api/mqtt',t=t)[1])['display_name']=='HaLowDeck'
  old=b'JWM1\n192.168.10.2\n1883\nexisting_id\nlocal-user\nlocal-private-password'
  (p/'mqtt-settings').write_bytes(old);(p/'mqtt-settings').chmod(0o600)
  for invalid in [b'\x00',b'Bad\nName',b' ',b'Bad\xc0\x80Name',b'x'*65]:
   assert request('POST','/api/mqtt-name',invalid,t)[0]==400
  assert not (p/'mqtt-display-name').exists()
  name='HaLowDeck Küche "West"'
  code,b=request('POST','/api/mqtt-name',name.encode(),t);assert code==200
  data=json.loads(b);assert data['display_name']==name and data['id']=='existing_id'
  assert b'local-private-password' not in b and (p/'mqtt-settings').read_bytes()==old
  assert (p/'mqtt-display-name').read_text()==name and (p/'mqtt-display-name').stat().st_mode&0o777==0o600

  for bad in ['ON\n8.8.8.8\n1\nh264\npcma','ON\n127.0.0.1\n2\nh264\npcma','ON\n127.0.0.1\n1\nnotcodec\npcma','ON\n127.0.0.1\n1\nh264\npcma\nextra','ON\n127.0.0.1,8.8.8.8\n1\nh264\npcma','ON\n\n1\nh264\npcma']:
   assert request('POST','/api/native-stream',bad,t)[0]==400,bad
  assert not (p/'native-stream').exists()
  for peers in ('LAN','127.0.0.1,127.0.0.2'):
   code,b=request('POST','/api/native-stream','ON\n'+peers+'\n1\nh264\npcma',t);assert code==200 and json.loads(b)['peer']==peers
  ok='ON\n127.0.0.1\n1\nh264\npcma';code,b=request('POST','/api/native-stream',ok,t);assert code==200,(code,b);v=json.loads(b);assert v['enabled'] and v['peer']=='127.0.0.1' and not v['running']
  assert (p/'native-stream').read_text()==ok and (p/'native-stream').stat().st_mode&0o777==0o600
  app.terminate();app.wait(4);app=start();t=login();assert json.loads(request('GET','/api/native-stream',t=t)[1])['enabled']
  assert request('POST','/api/native-stream','OFF\n127.0.0.1\n1\nh264\npcma',t)[0]==200
  assert not json.loads(request('GET','/api/native-stream',t=t)[1])['enabled']
  assert b'Baby-Kamera RTSP' in request('GET','/')[1]
  print('PASS: MQTT name API secure and backward-compatible; native RTSP configuration authenticated, private peer only, strict validation, safe default, persistence, no stream without OEM queue.')
 finally:app.terminate();app.wait(4)
