"""Public boot template's generated identities: only mocked helper commands."""
import pathlib,tempfile,subprocess,os,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
from provision import make_config
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);conf=p/'conf';macs=make_config(conf,"fixture-password-123","123456")
 settings=conf/'settings';settings.write_text(settings.read_text().replace('slot/2/enabled/set=OFF','slot/2/enabled/set=ON'))
 r=p/'runtime';r.mkdir();b=p/'bin';b.mkdir();t=p/'tools';t.mkdir();log=p/'calls'
 mounts=p/'mounts';mounts.write_text(f'tmpfs {p} tmpfs rw,relatime 0 0\n')
 def script(dst,body):dst.write_text('#!/bin/sh\n'+body+'\n');dst.chmod(0o700)
 script(b/'settings-cli','exit 0')
 script(b/'supervisor',f'echo "supervisor $*" >> "{log}"; exit 0')
 script(t/'ifconfig','echo "hg0 inet addr:192.168.133.103"')
 script(t/'ip',f'echo "ip $*" >> "{log}"; if [ "$2" = show ]; then exit 1; fi; exit 0')
 script(t/'udhcpc',f'iface="$2"; n=${{iface#jwslot}}; echo "192.168.133.20$n" > "{r}/ip.$iface"; exit 0')
 script(t/'sleep','/bin/sleep .02')
 template=(ROOT/'firmware-build/base/run-slots.sh').read_text()
 for old,new in (('/app/jollywell/bin',str(b)),('/conf/jollywell',str(conf)),('/tmp/jollywell/runtime',str(r)),('/proc/mounts',str(mounts)),(' /tmp tmpfs ',f' {p} tmpfs ')):template=template.replace(old,new)
 s=p/'run.sh';script(s,template.removeprefix('#!/bin/sh\n'))
 env=dict(os.environ,PATH=str(t)+':'+os.environ['PATH'])
 run=lambda:subprocess.run(['/bin/sh',str(s),str(b)],env=env,timeout=10)
 original=(conf/'slot-identities').read_text()
 (conf/'slot-identities').write_text('123456 02:00:00:00:00:01 02:00:00:00:00:01 02:00:00:00:00:03\n')
 assert run().returncode!=0 and not log.exists()
 (conf/'slot-identities').write_text(original)
 assert run().returncode==0
 result=log.read_text()
 for n,m in enumerate(macs,2):assert f'ip link set jwslot{n} address {m}' in result
 assert 'supervisor' in result and '192.168.133.1 123456' in result
 assert not any('ip link delete hg0' in line for line in result.splitlines())
 print('PASS: public slot launcher rejects invalid identities before any network commands, uses local generated identities, cleans only virtual links.')
