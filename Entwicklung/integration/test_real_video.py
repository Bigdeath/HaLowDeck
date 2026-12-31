"""Generate private synthetic frames, simulate RFC6184 non-interleaved RTP,
and require decoded frames to exactly match the original H.264 file."""
import pathlib, re, struct, subprocess, tempfile
p=pathlib.Path(__file__).resolve().parent
def run(*a,**kw): return subprocess.run(a,check=True,**kw)
with tempfile.TemporaryDirectory() as td:
 d=pathlib.Path(td)
 src=d/'input.h264'; rtp=d/'packets.dat'; dst=d/'output.h264'
 run('ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','testsrc2=size=640x360:rate=10','-t','2','-c:v','libx264','-preset','ultrafast','-tune','zerolatency','-x264-params','aud=1:repeat-headers=1:keyint=10','-f','h264',str(src))
 nals=[v for v in re.split(b'\x00\x00(?:\x00)?\x01',src.read_bytes()) if v]
 aus=[]
 for n in nals:
  if n[0]&31==9: aus.append([])
  if not aus: aus.append([])
  aus[-1].append(n)
 seq=65520; packets=0
 with rtp.open('wb') as out:
  for i,au in enumerate(aus):
   parts=[]
   for n in au:
    if len(n)<=1100:parts.append(n)
    else:
     chunks=[n[1+j:1+j+1098] for j in range(0,len(n)-1,1098)]
     for j,c in enumerate(chunks):
      h=(n[0]&31)|(0x80 if j==0 else 0)|(0x40 if j==len(chunks)-1 else 0)
      parts.append(bytes([(n[0]&0xe0)|28,h])+c)
   for j,b in enumerate(parts):
    header=struct.pack('!BBHII',0x80,96|(0x80 if j==len(parts)-1 else 0),seq,(i*9000)&0xffffffff,0x12345678)
    v=header+b;out.write(struct.pack('!H',len(v))+v);seq=(seq+1)&65535;packets+=1
 run(str(p/'replay'),str(rtp),str(dst))
 def md5(f):
  out=subprocess.check_output(['ffmpeg','-hide_banner','-loglevel','error','-i',str(f),'-f','framemd5','-'])
  return [line.rsplit(b',',1)[-1].strip() for line in out.splitlines() if not line.startswith(b'#')]
 a,b=md5(src),md5(dst)
 assert a==b and len(a)==20,(len(a),len(b))
 print(f'PASS: {len(a)} decoded frames exactly identical over {packets} RTP packets; 640x360 H.264.')
