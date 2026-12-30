from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import os,pathlib,subprocess,tempfile,socket,threading,struct,time,select
from test_rtsp_pull import fixture
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d); packets=fixture(p/'source.h264')
 listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen(1);url=f'rtsp://127.0.0.1:{listener.getsockname()[1]}/cam';seen=[];err=[]
 def serve():
  try:
   with listener.accept()[0] as c:
    c.settimeout(4);f=c.makefile('rb')
    def get():
     method,uri,_=f.readline().decode().split();fields={}
     while (line:=f.readline())!=b'\r\n':
      k,v=line.decode().split(':',1);fields[k.lower()]=v.strip()
     seen.append(method);return method,fields
    def reply(h,body=b'',extra=''):
     c.sendall(f"RTSP/1.0 200 OK\r\nCSeq: {h['cseq']}\r\nContent-Length: {len(body)}\r\n{extra}\r\n".encode()+body)
    m,h=get();assert m=='DESCRIBE'
    reply(h,b'v=0\r\nm=video 0 RTP/AVP 96\r\na=rtpmap:96 H264/90000\r\na=fmtp:96 packetization-mode=1\r\na=control:trackID=0\r\n',f'Content-Base: {url}/\r\n')
    m,h=get();assert m=='SETUP';reply(h,extra='Session: test-session\r\nTransport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n')
    m,h=get();assert m=='PLAY';reply(h)
    for packet in packets:
     c.sendall(b'$\x00'+struct.pack('!H',len(packet))+packet)
     time.sleep(.025)
     if select.select([c],[],[],0)[0]:
      m,h=get()
      if m=='TEARDOWN':return
      assert m=='OPTIONS' and h['session']=='test-session'
      reply(h); # response interleaved between complete RTP frames
    while True:
     m,h=get()
     if m=='TEARDOWN':return
     assert m=='OPTIONS' and h['session']=='test-session';reply(h)
  except (BrokenPipeError,ConnectionResetError):
   pass
  except BaseException as e:err.append(e)
  finally:listener.close()
 t=threading.Thread(target=serve,daemon=True);t.start()
 r=subprocess.run([str(_TEST_BIN/'jw-rtsp-keepalive'),url,str(p/'actual.h264'),'20'],capture_output=True,timeout=10)
 t.join(6);assert not t.is_alive() and not err,err
 assert r.returncode==0,r.stderr
 assert 'OPTIONS' in seen and b'RTSP_KEEPALIVE_OK' in r.stderr and b'Complete frames: 20' in r.stderr,(seen,r.stderr)
 print('PASS: OPTIONS answered between live RTP packets; 20 frames retained.')
