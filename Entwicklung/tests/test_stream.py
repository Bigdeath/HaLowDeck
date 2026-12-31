#!/usr/bin/env python3
import ctypes as C, subprocess as S, os, signal, struct, tempfile, time, threading, socket, json, pathlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
BIN=ROOT/'build/halowdeck-rtsp-host'
lib=C.CDLL(None,use_errno=True);lib.shmget.restype=C.c_int;lib.shmat.restype=C.c_void_p;lib.shmctl.restype=C.c_int;lib.shmdt.argtypes=[C.c_void_p]
CAP=393216; BASE=0x5c; SIZE=BASE+CAP
class Ring:
 def __init__(self):
  self.id=lib.shmget(0,SIZE,0o600|0o1000);assert self.id>=0,C.get_errno()
  self.ptr=lib.shmat(self.id,None,0);assert self.ptr not in (None,C.c_void_p(-1).value)
  self.mem=(C.c_ubyte*SIZE).from_address(self.ptr);self.buf=memoryview(self.mem).cast('B');self.buf[:]=bytes(SIZE);self.next=CAP-9;self.seq=0;self.old=CAP-10;self.records=[];self.write32(0x28,CAP);self.write32(0x2c,4);self.write32(0x30,self.next);self.write32(0x54,self.old)
 def write32(self,off,n): self.buf[off:off+4]=struct.pack('<I',n)
 def ringwrite(self,off,b):
  off%=CAP;k=min(len(b),CAP-off);self.buf[BASE+off:BASE+off+k]=b[:k];self.buf[BASE:BASE+len(b)-k]=b[k:];return(off+len(b))%CAP
 def append(self,payload):
  n=len(payload);r=(self.next-1)%CAP;size=n+9
  while self.records and sum(x[1] for x in self.records)+size>=CAP:
   old,sz=self.records.pop(0);self.ringwrite(old,b'\0');self.old=(old+sz)%CAP
  self.seq+=1;self.write32(0x38,self.seq&0xffffffff);self.write32(0x3c,self.seq>>32);self.write32(0x54,self.old)
  self.ringwrite(r,b'\0');e=self.ringwrite(r+1,struct.pack('<I',n)+payload+struct.pack('<I',n));self.next=(e+1)%CAP;self.ringwrite(e,b'\0');self.write32(0x30,self.next);self.ringwrite(r,b'\1');self.records.append((r,size))
 def close(self):lib.shmdt(self.ptr);lib.shmctl(self.id,0,None)
def aus(data,hevc=False):
 import re
 p=[m.start() for m in re.finditer(rb'\x00\x00\x00\x01',data) if (data[m.end()]>>1&63==35 if hevc else data[m.end()]&31==9)]
 assert p and p[0]==0
 return [data[a:b] for a,b in zip(p,p[1:]+[len(data)])]
def run(codec='h264'):
 with tempfile.TemporaryDirectory() as td:
  # Synthetic video and diagnostic audio ONLY, no user media.
  v=pathlib.Path(td)/'video';a=pathlib.Path(td)/'audio';enc='libx265' if codec=='h265' else 'libx264'
  params=['-x265-params','aud=1:repeat-headers=1:keyint=10:bframes=0:pools=1:frame-threads=1'] if codec=='h265' else ['-x264-params','aud=1:repeat-headers=1:keyint=10']
  S.run(['ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','testsrc2=size=160x96:rate=10','-t','2','-c:v',enc,'-preset','ultrafast','-threads','1',*params,'-f','hevc' if codec=='h265' else 'h264',str(v)],check=True,stdout=S.DEVNULL,stderr=S.DEVNULL)
  S.run(['ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','sine=frequency=440:sample_rate=8000','-t','2','-f','s16le',str(a)],check=True)
  frames=aus(v.read_bytes(),codec=='h265');audio=a.read_bytes();r=Ring();stop=threading.Event()
  def feed():
   t=0
   while not stop.is_set():
    if t%5==0:
     f=frames[(t//5)%len(frames)];r.append(struct.pack('<IIQI',1 if (t//5)%10==0 else 0,0,t*20,1)+f)
    off=(t*320)%len(audio);r.append(struct.pack('<IIQ',2,0,t*20)+audio[off:off+320]);t+=1;stop.wait(.020)
  sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
  p=S.Popen([str(BIN),'--bind','127.0.0.1','--allow','127.0.0.1,127.0.0.2','--port',str(port),'--channel','1','--codec',codec,'--audio','pcma','--test-shmid',str(r.id)],stdout=S.DEVNULL,stderr=S.PIPE)
  th=threading.Thread(target=feed,daemon=True);th.start()
  try:
   time.sleep(.2)
   denied=socket.socket();denied.settimeout(1);denied.bind(("127.0.0.3",0));denied.connect(("127.0.0.1",port));denied.sendall(b"OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n")
   try: assert denied.recv(64)==b""
   except ConnectionResetError: pass
   finally: denied.close()
   clients=[]
   for i in range(3):
    out=pathlib.Path(td)/f'out{i}.mkv';clients.append((S.Popen(['ffmpeg','-hide_banner','-loglevel','error','-rtsp_transport','tcp','-i',f'rtsp://127.0.0.1:{port}/baby','-t','2','-map','0:v:0','-map','0:a:0','-c:v','ffv1','-c:a','pcm_s16le','-y',str(out)],stdout=S.DEVNULL,stderr=S.PIPE),out))
   for proc,out in clients:
    _,err=proc.communicate(timeout=18);assert proc.returncode==0,err.decode()
    info=json.loads(S.check_output(['ffprobe','-v','error','-show_streams','-count_packets','-of','json',str(out)]));assert len(info['streams'])==2 and all(int(x.get('nb_read_packets',0))>0 for x in info['streams'])
    print(codec,out.name,[(x['codec_name'],x['codec_type'],x.get('nb_read_packets')) for x in info['streams']])
  finally:
   stop.set();th.join();p.terminate();p.wait(timeout=3);r.close()
if __name__=='__main__':
 run('h264');run('h265')
