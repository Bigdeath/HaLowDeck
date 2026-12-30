"""Host-side validation of a read-only RTSP/H.264 receiver for the JollyWell relay.

This prototype deliberately has no server listener and no device writes. Numeric
LAN addresses only; no redirects, no control requests other than read/teardown.
The target C transport will use the same validated message and frame format.
"""
from __future__ import annotations
import base64, binascii, ipaddress, re, socket, struct
from urllib.parse import urlsplit, urljoin

MAX_HEADER = 16 * 1024
MAX_SDP = 32 * 1024
MAX_RTP = 65535
MAX_AU = 1024 * 1024

class ProtocolError(Exception): pass

class RtspPull:
    def __init__(self, url: str, *, timeout=10):
        u=urlsplit(url)
        if u.scheme != 'rtsp' or not u.hostname or u.username or u.password or u.fragment:
            raise ProtocolError('Only explicit RTSP LAN sources without URL credentials')
        try: ip=ipaddress.IPv4Address(u.hostname)
        except ValueError as exc: raise ProtocolError('Source must be a numeric IPv4 address') from exc
        if not any(ip in ipaddress.IPv4Network(x) for x in ('10.0.0.0/8','172.16.0.0/12','192.168.0.0/16','127.0.0.0/8')):
            raise ProtocolError('Source outside supported private LAN ranges')
        if any(ord(x)<33 or ord(x)>126 for x in url): raise ProtocolError('Invalid URI characters')
        self.url=url; self.endpoint=(str(ip),u.port or 554); self.timeout=timeout
        self.sock=None; self.buf=bytearray(); self.cseq=0; self.session=None; self.payload=None; self.sps_pps=[]; self.channel=0
    def __enter__(self):
        self.sock=socket.create_connection(self.endpoint,self.timeout); self.sock.settimeout(self.timeout)
        try: self.start(); return self
        except BaseException: self.sock.close(); raise
    def __exit__(self,*_):
        if self.sock:
            try:
                if self.session: self.send('TEARDOWN',self.url)
            except OSError: pass
            self.sock.close()
    def read_exact(self, n):
        while len(self.buf)<n:
            p=self.sock.recv(min(65536,n-len(self.buf)))
            if not p: raise EOFError('RTSP source disconnected')
            self.buf.extend(p)
        data=bytes(self.buf[:n]); del self.buf[:n]; return data
    def response(self):
        while b'\r\n\r\n' not in self.buf:
            if len(self.buf)>=MAX_HEADER: raise ProtocolError('RTSP header too large')
            p=self.sock.recv(min(4096,MAX_HEADER-len(self.buf)))
            if not p: raise EOFError('RTSP source disconnected')
            self.buf.extend(p)
        off=self.buf.index(b'\r\n\r\n'); raw=bytes(self.buf[:off]); del self.buf[:off+4]
        if off>MAX_HEADER: raise ProtocolError('RTSP header too large')
        try: lines=raw.decode('ascii').split('\r\n')
        except UnicodeDecodeError as exc: raise ProtocolError('Non-ASCII RTSP header') from exc
        if not re.fullmatch(r'RTSP/1\.0 200(?: .*)?',lines[0]): raise ProtocolError('Upstream refused the read request')
        h={}
        for line in lines[1:]:
            k,sep,v=line.partition(':'); k=k.lower()
            if not sep or k in h: raise ProtocolError('Malformed or duplicate response header')
            h[k]=v.strip()
        if h.get('cseq') != str(self.cseq): raise ProtocolError('Unexpected response sequence')
        try: n=int(h.get('content-length','0'))
        except ValueError as exc: raise ProtocolError('Invalid Content-Length') from exc
        if n<0 or n>MAX_SDP: raise ProtocolError('Invalid body length')
        return h,self.read_exact(n)
    def same_source(self, uri):
        u=urlsplit(uri)
        if (u.scheme!='rtsp' or u.username or u.password or u.fragment or (u.hostname,u.port or 554)!=self.endpoint or any(ord(x)<33 or ord(x)>126 for x in uri)):
            raise ProtocolError('Cross-source URI or malformed path refused')
        return uri
    def send(self, method, uri, extra=None):
        if method not in ('DESCRIBE','SETUP','PLAY','TEARDOWN'): raise ProtocolError('Method not permitted')
        self.same_source(uri); self.cseq+=1
        fields={'CSeq':str(self.cseq),'User-Agent':'JollyWell-local-prototype/0.1'}
        if self.session: fields['Session']=self.session
        if extra: fields.update(extra)
        lines=[f'{method} {uri} RTSP/1.0']+[f'{k}: {v}' for k,v in fields.items()]
        self.sock.sendall(('\r\n'.join(lines)+'\r\n\r\n').encode('ascii'))
    def start(self):
        self.send('DESCRIBE',self.url,{'Accept':'application/sdp'})
        hdr,data=self.response(); base=self.same_source(hdr.get('content-base',self.url))
        try: sdp=data.decode('ascii')
        except UnicodeDecodeError as exc: raise ProtocolError('Invalid SDP') from exc
        tracks=[]; track=None
        for line in sdp.splitlines():
            if line.startswith('m='):
                track={'media':line[2:].split(),'attrs':[]}; tracks.append(track)
            elif line.startswith('a=') and track is not None: track['attrs'].append(line[2:])
        control=None
        for t in tracks:
            if len(t['media'])<4 or t['media'][0]!='video' or t['media'][2]!='RTP/AVP': continue
            for a in t['attrs']:
                m=re.fullmatch(r'rtpmap:(\d+) H264/90000',a,re.I)
                if m and m[1] in t['media'][3:]:
                    self.payload=int(m[1]); break
            if self.payload is None: continue
            for a in t['attrs']:
                if a.startswith('control:'): control=a[8:]
                if a.startswith(f'fmtp:{self.payload} '):
                    params=dict(v.strip().split('=',1) for v in a.split(' ',1)[1].split(';') if '=' in v)
                    if params.get('packetization-mode','0') not in ('0','1'): raise ProtocolError('Unsupported H264 RTP mode')
                    for p in params.get('sprop-parameter-sets','').split(','):
                        if not p: continue
                        try: nal=base64.b64decode(p,validate=True)
                        except binascii.Error as exc: raise ProtocolError('Invalid SDP parameter sets') from exc
                        if len(nal)>1024 or not nal or nal[0]&31 not in (7,8): raise ProtocolError('Invalid SDP parameter set')
                        self.sps_pps.append(nal)
            if control: break
            self.payload=None; self.sps_pps=[]
        if self.payload is None or not 0<=self.payload<=127 or not control: raise ProtocolError('No supported H264 track')
        if control.startswith('rtsp://'): track_uri=control
        elif control.startswith('/'): track_uri=f'rtsp://{urlsplit(base).netloc}{control}'
        else: track_uri=base.rstrip('/')+'/'+control
        track_uri=self.same_source(track_uri)
        self.send('SETUP',track_uri,{'Transport':'RTP/AVP/TCP;unicast;interleaved=0-1'})
        h,_=self.response(); sess=h.get('session','').split(';',1)[0].strip()
        if not re.fullmatch(r'[A-Za-z0-9._-]{1,128}',sess): raise ProtocolError('Invalid session ID')
        self.session=sess
        if 'RTP/AVP/TCP' not in h.get('transport','').upper() or not re.search(r'(?:^|;)\s*interleaved=0-1(?:;|$)',h.get('transport',''),re.I): raise ProtocolError('Source did not accept interleaved TCP')
        self.send('PLAY',self.url); self.response()
    def packets(self):
        while True:
            h=self.read_exact(4)
            if h[0]!=36: raise ProtocolError('Expected interleaved RTP/RTCP frame')
            count=struct.unpack('!H',h[2:4])[0]
            if not count or count>MAX_RTP: raise ProtocolError('Invalid packet size')
            p=self.read_exact(count)
            if h[1]==1: continue # RTCP is not forwarded as video
            if h[1]!=0 or len(p)<12 or p[0]>>6!=2 or p[1]&127!=self.payload: raise ProtocolError('Unexpected RTP channel or payload')
            yield p
