import pathlib,subprocess,tempfile,base64,struct
from test_rtsp_pull import fixture,MockSource,hashes,ROOT
with tempfile.TemporaryDirectory() as td:
 p=pathlib.Path(td); src=p/'in.h264'; out=p/'out.h264'; packets=fixture(src); srv=MockSource(packets)
 subprocess.run([str(ROOT/'rtsp_pull'),srv.url,str(out),'20'],check=True);srv.join(); assert hashes(src)==hashes(out) and len(hashes(out))==20
 print('PASS native C client: full RTSP DESCRIBE/SETUP/PLAY, frame exact 20/20')
 for opt in ('redirect','wrong_seq','wrong_channel'):
  srv=MockSource(packets if opt=='wrong_channel' else [],**{opt:True}); r=subprocess.run([str(ROOT/'rtsp_pull'),srv.url,str(p/f'{opt}.h264'),'20']);srv.join();assert r.returncode!=0; print('PASS fail closed',opt)
 for url in ('rtsp://8.8.8.8/a','rtsp://example.com/a','rtsp://user:pass@127.0.0.1/a','rtsp://127.0.0.1/a\r\nX: y'):
  assert subprocess.run([str(ROOT/'rtsp_pull'),url,str(p/'bad.h264'),'1']).returncode!=0
 print('PASS invalid sources')
 srcsets={};new=[];seq=65520
 for q in packets:
  t=q[12]&31
  if t in (7,8):srcsets.setdefault(t,q[12:]);continue
  q=bytearray(q);q[2:4]=struct.pack('!H',seq);seq=(seq+1)&65535;new.append(bytes(q))
 sprop=b','.join(base64.b64encode(srcsets[t]) for t in (7,8));srv=MockSource(new,sprop=sprop);out=p/'sdp.h264'
 subprocess.run([str(ROOT/'rtsp_pull'),srv.url,str(out),'20'],check=True);srv.join();assert hashes(src)==hashes(out) and len(hashes(out))==20
 print('PASS native C client: out-of-band SDP SPS/PPS, 20/20 exact')
