from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,socket,subprocess,tempfile,time,http.client,json
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);s='JOLLYWELL-CONFIG-1\nendpoint/0=192.168.10.2:8554\n'+''.join(f'endpoint/{i}=\n' for i in range(1,4))
 for i in range(2,5):s+=f'slot/{i}/name/set=Camera {i}\nslot/{i}/url/set=\nslot/{i}/split_url/set=\nslot/{i}/resolution/set=640x360\nslot/{i}/audio/set=OFF\nslot/{i}/enabled/set=OFF\n'
 (p/'settings').write_text(s);os.chmod(p/'settings',0o600);token='a'*64;(p/'web-token').write_text(token+'\n');os.chmod(p/'web-token',0o600)
 l=socket.socket();l.bind(('127.0.0.1',0));port=l.getsockname()[1];l.close()
 app=subprocess.Popen([str(_TEST_BIN/'jw-web-config'),'127.0.0.1',str(port),d]);time.sleep(.12)
 def request(method,url,body=None,headers=None):
  c=http.client.HTTPConnection('127.0.0.1',port,timeout=3);c.request(method,url,body,headers or {});r=c.getresponse();data=r.read();c.close();return r.status,data
 auth={'Authorization':'Bearer '+token}
 try:
  assert request('GET','/')[0]==200
  assert request('GET','/api/config')[0]==401
  assert request('GET','/api/config',headers={**auth,'Host':'evil.example'})[0]==400
  assert request('GET','/api/config',headers={**auth,'Origin':'http://evil.example'})[0]==400
  assert request('POST','/api/slot','2\nNew\nrtsp://192.168.10.3:8554/bad\n\n640x360\nON\nON',auth)[0]==400
  assert (p/'settings').read_text()==s
  data='2\nKüche\nrtsp://192.168.10.2:8554/cam\nrtsp://192.168.10.2:8554/cam_sub\n896x512\nON\nON'
  code,b=request('POST','/api/slot',data.encode(),auth);assert code==200
  v=json.loads(b);assert v['slots'][0]['audio'] and v['slots'][0]['name']=='Küche' and v['slots'][0]['enabled']
  assert request('POST','/api/endpoint','0\n8.8.8.8:8554',auth)[0]==400
  assert request('POST','/api/slot',data.replace('2\n','1\n',1).encode(),auth)[0]==400
  print('PASS: authenticated web config, strict host/origin, atomic source updates, bad endpoint and slot1 mutations rejected.')
 finally:
  app.terminate();app.wait(5)
