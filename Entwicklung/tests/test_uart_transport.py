"""PTY test of the public, bounded UART backup/stage helpers with synthetic data."""
import os,pathlib,pty,subprocess,tempfile,hashlib,select,time
ROOT=pathlib.Path(__file__).resolve().parents[1]
def run(args):subprocess.run(args,cwd=ROOT,check=True)
class Link:
 def __init__(self,args,env=None):
  self.a,b=pty.openpty();self.p=subprocess.Popen(args,stdin=b,stdout=b,stderr=b,env=env);os.close(b);self.buf=b''
 def more(self):
  if not select.select([self.a],[],[],10)[0]:raise TimeoutError("UART fixture did not respond")
  self.buf+=os.read(self.a,65536)
 def through(self,token):
  while token not in self.buf:self.more()
  i=self.buf.index(token)+len(token);out=self.buf[:i];self.buf=self.buf[i:];return out
 def read(self,n):
  while len(self.buf)<n:self.more()
  out=self.buf[:n];self.buf=self.buf[n:];return out
 def send(self,b):
  while b:n=os.write(self.a,b);b=b[n:]
 def close(self,expected=0):
  assert (self.p.wait(timeout=5)==0)==(expected==0);os.close(self.a)
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);receiver=p/"recv";sender=p/"send";mock=p/"mock.so"
 run(["cc","-Wall","-Wextra","-Werror","-I.",f'-DHD_RECEIVE_DIR="{p}"',"tools/uart/receive_app.c","jw_crypto.c","-o",str(receiver)])
 run(["cc","-Wall","-Wextra","-Werror","-I.","tools/uart/send_backup.c","jw_crypto.c","-o",str(sender)])
 data=(bytes(range(256))*((0x5d0000)//256))
 token=hashlib.sha256(data).hexdigest()
 l=Link([str(receiver),token]);l.through(b"JW_READY_BINARY\n")
 for off in range(0,len(data),4096):
  l.send(data[off:off+4096]);l.through(f"JW_BLOCK_{off//4096+1:06}\n".encode())
 l.through(b"JW_IMAGE_VERIFIED");l.close()
 assert (p/"halowdeck-app.bin").read_bytes()==data
 (p/"halowdeck-app.bin").unlink()
 l=Link([str(receiver),token]);l.through(b"JW_READY_BINARY\n")
 altered=bytearray(data);altered[9]^=1
 for off in range(0,len(data),4096):
  l.send(altered[off:off+4096]);l.through(f"JW_BLOCK_{off//4096+1:06}\n".encode())
 l.through(b"JW_REJECTED");l.close(1)
 assert not (p/"halowdeck-app.bin").exists() and not (p/"halowdeck-app.part").exists()
 # The sender's device nodes are simulated by ordinary synthetic files and
 # a narrowly scoped test-only libc interposer. No real MTD is opened.
 mocksrc=p/"mock.c"
 mocksrc.write_text(r'''
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
static int mapped[1024];
int open(const char *n,int flags,...){
 int(*real)(const char*,int,...)=dlsym(RTLD_NEXT,"open");
 const char *prefix="/tmp/halowdeck-mtd";
 if(!strncmp(n,prefix,strlen(prefix))&&strlen(n)==strlen(prefix)+1&&n[strlen(prefix)]>='0'&&n[strlen(prefix)]<='5'){
  int i=n[strlen(prefix)]-'0';char name[1024];snprintf(name,sizeof(name),"%s/%d",getenv("HD_MOCK_MTD"),i);
  int f=real(name,flags);if(f>=0&&f<1024)mapped[f]=i*2+2;return f;
 }
 return real(n,flags,0600);
}
int fstat(int f,struct stat*s){
 int(*real)(int,struct stat*)=dlsym(RTLD_NEXT,"fstat");int rc=real(f,s);
 if(!rc&&f>=0&&f<1024&&mapped[f]){s->st_mode=(s->st_mode&0777)|S_IFCHR;s->st_rdev=makedev(90,mapped[f]-1);}return rc;
}
''')
 run(["cc","-shared","-fPIC",str(mocksrc),"-ldl","-o",str(mock)])
 sizes=(0x40000,0x1c0000,0xf0000,0x5d0000,0x60000,0x6e0000)
 expected=hashlib.sha256()
 for i,n in enumerate(sizes):
  b=bytes([i])*n;(p/str(i)).write_bytes(b);expected.update(b)
 env=dict(os.environ,LD_PRELOAD=str(mock),HD_MOCK_MTD=str(p));l=Link([str(sender)],env)
 l.through(b"HD_BACKUP_READY\n");l.send(b"\x06");got=hashlib.sha256()
 for i,n in enumerate(sizes):
  for off in range(0,n,4096):
   b=l.read(4096);assert b==bytes([i])*4096;got.update(b);l.send(b"\x06")
 out=l.through(b"HD_BACKUP_END");assert expected.hexdigest().encode() in out;assert expected.digest()==got.digest();l.close()
 print("PASS: synthetic complete 16 MiB backup and 5,952 KiB app receive, exact hash, modified image rejected; no hardware access.")
