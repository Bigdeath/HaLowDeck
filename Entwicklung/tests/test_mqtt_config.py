from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,socket,struct,subprocess,tempfile,threading,json
def recv_n(c,n):
 b=b''
 while len(b)<n:
  x=c.recv(n-len(b))
  if not x: raise EOFError
  b+=x
 return b
def recv(c):
 t=recv_n(c,1)[0];n=0;m=1
 while True:
  x=recv_n(c,1)[0];n+=(x&127)*m
  if not x&128:break
  m*=128
 return t,recv_n(c,n)
def send(c,t,b):
 n=len(b);h=bytes([t])
 while True:
  x=n%128;n//=128;h+=bytes([x|(128 if n else 0)])
  if not n:break
 c.sendall(h+b)
def string(s):
 b=s.encode();return struct.pack('!H',len(b))+b
def publish(c,topic,value,id):send(c,0x33,string(topic)+struct.pack('!H',id)+value.encode())
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);s='JOLLYWELL-CONFIG-1\nendpoint/0=192.168.10.2:8554\n'+''.join(f'endpoint/{i}=\n' for i in range(1,4))
 for i in range(2,5):
  s+=f'slot/{i}/name/set=Camera {i}\nslot/{i}/url/set=\nslot/{i}/split_url/set=\nslot/{i}/resolution/set=640x360\nslot/{i}/audio/set=OFF\nslot/{i}/enabled/set=OFF\n'
 (p/'settings').write_text(s);os.chmod(p/'settings',0o600);(p/'mqtt-auth').write_text('testuser\ntestpassword\n');os.chmod(p/'mqtt-auth',0o600)
 l=socket.socket();l.bind(('127.0.0.1',0));l.listen(1);port=l.getsockname()[1];err=[]
 def broker():
  try:
   with l.accept()[0] as c:
    c.settimeout(4);t,b=recv(c);assert t==0x10 and b'\x00\x04MQTT\x04\xe6' in b and b'testpassword' in b
    send(c,0x20,b'\0\0');t,b=recv(c);assert t==0x82 and b'jollywell/test/slot/+/+/set' in b;send(c,0x90,b'\0\1\1')
    discovery={}
    def decode_packet():
     t,b=recv(c);assert t==0x31;length=struct.unpack("!H",b[:2])[0];return b[2:2+length].decode(),b[2+length:]
    for _ in range(41):
     topic,data=decode_packet()
     if topic.startswith("homeassistant/"):discovery[topic]=json.loads(data)
    assert len(discovery)==20 and all(x["device"]["name"]=="HaLowDeck" for x in discovery.values())
    assert all(x["device"]["identifiers"]==["test"] for x in discovery.values())
    assert len([x for x in discovery.values() if "slot1" in x["unique_id"] and "command_topic" not in x])==2
    tmp=p/'native.new';tmp.write_text('ON\nLAN\n0\nh265\npcma');tmp.chmod(0o600);os.replace(tmp,p/'native-stream')
    states=dict(decode_packet() for _ in range(2))
    assert states['jollywell/test/slot/1/main_rtsp/state']==b'rtsp://127.0.0.1:8554/baby/main'
    assert states['jollywell/test/slot/1/sub_rtsp/state']==b'rtsp://127.0.0.1:8554/baby/sub' 
    assert any("Mehrfachansicht (640 × 360 px)" in x["name"] for x in discovery.values())
    assert any("Vollbild · Auflösung (px)" in x["name"] for x in discovery.values())
    new='HaLowDeck Küche "Test"'
    tmp=p/'name.new';tmp.write_text(new);tmp.chmod(0o600);os.replace(tmp,p/'mqtt-display-name')
    for _ in range(20):
     topic,data=decode_packet();x=json.loads(data);assert topic in discovery
     assert x["unique_id"]==discovery[topic]["unique_id"]
     assert x.get("command_topic")==discovery[topic].get("command_topic")
     assert x["device"]["name"]==new and x["device"]["identifiers"]==["test"]
    for i,topic,value,valid in [(2,'slot/2/url/set','rtsp://192.168.10.2:8554/kueche',True),(3,'slot/2/audio/set','ON',True),(4,'slot/2/url/set','http://192.168.10.3:8554/blocked',False),(5,'slot/1/audio/set','ON',False)]:
     publish(c,'jollywell/test/'+topic,value,i)
     if valid:
      for _ in range(18): assert recv(c)[0]==0x31
     t,b=recv(c);assert t==0x40 and b==struct.pack('!H',i)
    assert recv(c)[0]==0x31;assert recv(c)[0]==0xe0
  except BaseException as e:err.append(e)
  finally:l.close()
 th=threading.Thread(target=broker);th.start()
 r=subprocess.run([str(_TEST_BIN/'jw-mqtt-config'),'127.0.0.1',str(port),'test',d,'--test-count','4'],timeout=10);th.join(5)
 assert not err,err;assert r.returncode==0
 result=(p/'settings').read_text();assert 'slot/2/url/set=rtsp://192.168.10.2:8554/kueche' in result and 'slot/2/audio/set=ON' in result and 'blocked' not in result and 'slot/1/' not in result
 print('PASS: MQTT login, 20 stable discovery topics, default and live configurable UTF-8/quoted display name, icons and pixel labels; state publication and QoS1 ACK; unauthorized fields/hosts rejected.')
