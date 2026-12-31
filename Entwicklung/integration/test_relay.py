import pathlib, socket, struct, subprocess, tempfile, time, threading, hmac, hashlib, os
from test_rtsp_pull import fixture,MockSource,hashes,ROOT

def keyfile(p,b):p.write_bytes(b);p.chmod(0o600);return p

def unused_port():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]

def receive(port,key,slot,out,n):return subprocess.run([str(ROOT/'jw_relay'),'receive','127.0.0.1',str(port),str(key),str(slot),str(out),str(n)])

with tempfile.TemporaryDirectory() as td:
    d=pathlib.Path(td); src=d/'input.h264'; dst=d/'out.h264'; key=keyfile(d/'key',os.urandom(32)); bad=keyfile(d/'bad',os.urandom(32)); packets=fixture(src)
    source=MockSource(packets,eof_after_play=True); port=unused_port()
    relay=subprocess.Popen([str(ROOT/'jw_relay'),'serve','127.0.0.1',str(port),'127.0.0.1',str(key),source.url],stderr=subprocess.PIPE,text=True)
    try:
        assert relay.stderr.readline().strip()=='Private H264 relay ready'
        with socket.socket() as foreign:
            foreign.bind(('127.0.0.2',0));foreign.settimeout(3);foreign.connect(('127.0.0.1',port));assert foreign.recv(4)==b''
        assert receive(port,bad,1,d/'bad.h264',20).returncode!=0
        assert not (d/'bad.h264').exists(); assert not source.methods
        assert receive(port,key,2,d/'slot.h264',20).returncode!=0
        assert not (d/'slot.h264').exists(); assert not source.methods
        assert receive(port,key,1,dst,20).returncode==0
        assert hashes(src)==hashes(dst) and len(hashes(dst))==20
        source.join(); print('PASS: authenticated slot relay, 20/20 decoded frames exact; wrong key/unknown slot never opened source')
    finally:relay.terminate();relay.wait(timeout=5)

    # Fake peer provides a plausible frame with an intentionally bad tag.
    l=socket.socket();l.bind(('127.0.0.1',0));l.listen(1);port=l.getsockname()[1];nonce=os.urandom(32)
    def fake():
        with l.accept()[0] as c:
            c.sendall(b'JWA1'+nonce);q=b''
            while len(q)<37:q+=c.recv(37-len(q))
            assert q[:5]==b'JWR1\x01';assert hmac.compare_digest(q[5:],hmac.new(key.read_bytes(),b'JollyWell/relay/v1'+nonce+b'\x01',hashlib.sha256).digest())
            payload=b'\x00\x00\x00\x01\x65\xaa';head=b'JWF1'+struct.pack('!IIII',0,0,len(payload),1)
            c.sendall(head+payload+b'\0'*32)
        l.close()
    t=threading.Thread(target=fake,daemon=True);t.start();assert receive(port,key,1,d/'tampered.h264',1).returncode!=0;t.join(4);assert not (d/'tampered.h264').exists();print('PASS: tampered frame rejected before output')
