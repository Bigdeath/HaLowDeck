import pathlib, re, socket, struct, subprocess, tempfile, threading, unittest
from rtsp_pull import RtspPull, ProtocolError
ROOT=pathlib.Path(__file__).resolve().parent

class MockSource:
    def __init__(self, packets, *, redirect=False, wrong_channel=False, wrong_seq=False, eof_after_play=False, sprop=None):
        self.packets=packets; self.eof_after_play=eof_after_play; self.sprop=sprop; self.redirect=redirect; self.wrong_channel=wrong_channel; self.wrong_seq=wrong_seq; self.methods=[]; self.errors=[]
        self.listener=socket.socket(); self.listener.bind(('127.0.0.1',0)); self.listener.listen(1); self.url=f'rtsp://127.0.0.1:{self.listener.getsockname()[1]}/cam'
        self.thread=threading.Thread(target=self.serve,daemon=True); self.thread.start()
    def serve(self):
        try:
            with self.listener.accept()[0] as c:
                c.settimeout(4); f=c.makefile('rb');
                for expected in ('DESCRIBE','SETUP','PLAY','TEARDOWN'):
                    line=f.readline(4096)
                    if not line: return
                    method,uri,_=line.decode().split(); self.methods.append(method)
                    assert method==expected,(method,expected)
                    h={}
                    while True:
                        line=f.readline(4096)
                        if not line or line==b'\r\n': break
                        k,v=line.decode().split(':',1); h[k.lower()]=v.strip()
                    fields={'CSeq':h['cseq']}; body=b''
                    if method=='DESCRIBE':
                        assert uri==self.url
                        fields['Content-Base']='rtsp://192.168.1.1/cam/' if self.redirect else self.url+'/'
                        if self.wrong_seq: fields['CSeq']='999'
                        body=b'v=0\r\nm=video 0 RTP/AVP 96\r\na=rtpmap:96 H264/90000\r\na=fmtp:96 packetization-mode=1'+(b';sprop-parameter-sets='+self.sprop if self.sprop else b'')+b'\r\na=control:trackID=0\r\n'
                        fields['Content-Type']='application/sdp'
                    if method=='SETUP':
                        assert uri==self.url+'/trackID=0'; assert h['transport']=='RTP/AVP/TCP;unicast;interleaved=0-1'
                        fields['Session']='test-session;timeout=60'; fields['Transport']='RTP/AVP/TCP;unicast;interleaved=0-1'
                    if method=='PLAY': assert h['session']=='test-session'
                    fields['Content-Length']=str(len(body))
                    # Intentionally fragment header transmission.
                    result=('RTSP/1.0 200 OK\r\n'+'\r\n'.join(f'{k}: {v}' for k,v in fields.items())+'\r\n\r\n').encode()+body
                    for i in range(0,len(result),17): c.sendall(result[i:i+17])
                    if method=='PLAY':
                        for n,p in enumerate(self.packets):
                            # Mix control and media interleaved frames; only channel 0 is video.
                            if n%10==0:c.sendall(b'$\x01\x00\x04\x80\xc8\x00\x00')
                            c.sendall(bytes((36,2 if self.wrong_channel else 0))+struct.pack('!H',len(p))+p)
                        if self.eof_after_play: return
        except (BrokenPipeError,ConnectionResetError): pass
        except BaseException as ex:self.errors.append(ex)
        finally:self.listener.close()
    def join(self): self.thread.join(6); assert not self.thread.is_alive(); assert not self.errors,self.errors

def run(*a,**kw): return subprocess.run(a,check=True,**kw)
def hashes(f):
    out=subprocess.check_output(['ffmpeg','-hide_banner','-loglevel','error','-i',str(f),'-f','framemd5','-'])
    return [l.rsplit(b',',1)[-1].strip() for l in out.splitlines() if not l.startswith(b'#')]

def fixture(src):
    run('ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','testsrc2=size=640x360:rate=10','-t','2','-c:v','libx264','-preset','ultrafast','-tune','zerolatency','-x264-params','aud=1:repeat-headers=1:keyint=10','-f','h264',str(src))
    nals=[n for n in re.split(b'\x00\x00(?:\x00)?\x01',src.read_bytes()) if n]; aus=[]
    for n in nals:
        if n[0]&31==9: aus.append([])
        if not aus: aus.append([])
        aus[-1].append(n)
    seq=65520;packets=[]
    for i,au in enumerate(aus):
        parts=[]
        for n in au:
            if len(n)<=1100:parts.append(n);continue
            pieces=[n[1+j:1+j+1098] for j in range(0,len(n)-1,1098)]
            for j,c in enumerate(pieces):
                parts.append(bytes(((n[0]&0xe0)|28,(n[0]&31)|(128 if j==0 else 0)|(64 if j==len(pieces)-1 else 0)))+c)
        for j,p in enumerate(parts):
            packets.append(struct.pack('!BBHII',128,96|(128 if j==len(parts)-1 else 0),seq,i*9000,0x12345678)+p);seq=(seq+1)&65535
    return packets

class Tests(unittest.TestCase):
    def test_live_video(self):
        with tempfile.TemporaryDirectory() as td:
            d=pathlib.Path(td); src=d/'input.h264'; rtp=d/'packets.dat'; dst=d/'out.h264'
            packets=fixture(src); srv=MockSource(packets)
            with RtspPull(srv.url) as client,rtp.open('wb') as out:
                stream=client.packets()
                for p in packets:
                    got=next(stream); self.assertEqual(p,got); out.write(struct.pack('!H',len(got))+got)
            srv.join();self.assertEqual(srv.methods,['DESCRIBE','SETUP','PLAY','TEARDOWN'])
            run(str(ROOT/'replay'),str(rtp),str(dst)); self.assertEqual(hashes(src),hashes(dst));self.assertEqual(len(hashes(dst)),20)
            print(f'PASS: {len(packets)} RTP packets over fragmented RTSP/TCP; 20 decoded frames match')
    def test_reject_cross_source(self):
        srv=MockSource([],redirect=True)
        with self.assertRaises(ProtocolError):
            with RtspPull(srv.url):pass
        srv.join(); self.assertEqual(srv.methods,['DESCRIBE'])
    def test_reject_wrong_cseq(self):
        srv=MockSource([],wrong_seq=True)
        with self.assertRaises(ProtocolError):
            with RtspPull(srv.url):pass
        srv.join()
    def test_reject_wrong_rtp_channel(self):
        srv=MockSource([b'\x80\x60'+b'\0'*10],wrong_channel=True)
        with RtspPull(srv.url) as client:
            with self.assertRaises(ProtocolError): next(client.packets())
        srv.join()
    def test_no_remote_or_injected_uris(self):
        for url in ('rtsp://8.8.8.8/cam','rtsp://example.com/cam','http://127.0.0.1/cam','rtsp://user:pass@127.0.0.1/cam','rtsp://127.0.0.1/cam\r\nX: y'):
            with self.subTest(url=url),self.assertRaises(ProtocolError): RtspPull(url)
if __name__=='__main__':unittest.main(verbosity=2)
