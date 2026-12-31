#!/usr/bin/env python3
"""Exercise two camera encoders through a single listener with 3 concurrent consumers."""
from test_stream import *
def main():
 with tempfile.TemporaryDirectory() as td:
  td=pathlib.Path(td)
  fs=[]
  for codec,res in (('h265','1920x1080'),('h264','640x360')):
   v=td/codec
   params=['-x265-params','aud=1:repeat-headers=1:keyint=20:bframes=0:pools=1:frame-threads=1'] if codec=='h265' else ['-x264-params','aud=1:repeat-headers=1:keyint=20:bframes=0']
   S.run(['ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','testsrc2=size='+res+':rate=20','-t','2','-c:v','libx265' if codec=='h265' else 'libx264','-preset','ultrafast','-threads','1','-b:v','1200k' if codec=='h265' else '350k',*params,'-f','hevc' if codec=='h265' else 'h264',str(v)],check=True,stdout=S.DEVNULL,stderr=S.DEVNULL)
   fs.append(aus(v.read_bytes(),codec=='h265'))
  a=td/'audio';S.run(['ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','sine=frequency=440:sample_rate=8000','-t','2','-f','s16le',str(a)],check=True);audio=a.read_bytes()
  r=Ring();stop=threading.Event()
  def feed():
   t=0;idx=0
   while not stop.is_set():
    if t%5==0:
     for ch in range(2):
      f=fs[ch][idx%len(fs[ch])];assert len(f)<196608
      r.append(struct.pack('<IIQI',1 if idx%20==0 else 0,0,1000+t*10,ch)+f)
     idx+=1
    if t%4==0:
     off=(t*160)%len(audio);r.append(struct.pack('<IIQ',2,0,1000+t*10+[0,3,-4,8,-9,12,-5,2][(t//4)%8])+audio[off:off+640])
    t+=1;stop.wait(.010)
  sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
  p=S.Popen([str(BIN),'--bind','127.0.0.1','--allow','LAN','--port',str(port),'--channel','1','--codec','h264','--audio','pcma','--test-shmid',str(r.id)],stdout=S.DEVNULL,stderr=S.PIPE)
  th=threading.Thread(target=feed,daemon=True);th.start()
  try:
   time.sleep(.15);clients=[]
   for i,(profile,width,height,codec) in enumerate([('main',1920,1080,'hevc'),('sub',640,360,'h264'),('main',1920,1080,'hevc')]):
    out=td/f'out{i}.mkv';clients.append((S.Popen(['ffmpeg','-hide_banner','-loglevel','error','-rtsp_transport','tcp','-i',f'rtsp://127.0.0.1:{port}/baby/{profile}','-t','3','-map','0:v:0','-map','0:a:0','-c','copy','-y',str(out)],stdout=S.DEVNULL,stderr=S.PIPE),out,width,height,codec))
   for proc,out,w,h,codec in clients:
    _,err=proc.communicate(timeout=20);assert proc.returncode==0,err.decode()
    info=json.loads(S.check_output(['ffprobe','-v','error','-show_streams','-count_packets','-of','json',str(out)]));v,a=info['streams'];assert (v['width'],v['height'],v['codec_name'])==(w,h,codec);assert int(v['nb_read_packets'])>=45 and int(a['nb_read_packets'])>=40,info
    S.run(['ffmpeg','-hide_banner','-v','error','-xerror','-i',str(out),'-f','null','-'],check=True)
    raw=S.check_output(['ffmpeg','-hide_banner','-v','error','-i',str(out),'-map','0:a:0','-f','s16le','-'])
    samples=struct.unpack('<'+'h'*(len(raw)//2),raw);assert 22000<=len(samples)<=26000,len(samples)
    crossings=sum(x<0<=y for x,y in zip(samples,samples[1:]));freq=crossings/(len(samples)/8000)
    assert 430<=freq<=450,(freq,len(samples));
    pts=[float(x) for x in S.check_output(['ffprobe','-v','error','-select_streams','a:0','-show_packets','-show_entries','packet=pts_time','-of','csv=p=0',str(out)]).decode().splitlines() if x!='N/A']
    deltas=[round((b-a)*1000) for a,b in zip(pts,pts[1:])];assert deltas and set(deltas)=={40},set(deltas)
    assert 3500<=max(map(abs,samples))<=4500,max(map(abs,samples))
    print(codec,w,h,v['nb_read_packets'],a['nb_read_packets'],'AUDIO_HZ',round(freq,1),'PASS')
  finally:
   stop.set();th.join();p.terminate();p.wait(timeout=3);r.close()
if __name__=='__main__':main()
