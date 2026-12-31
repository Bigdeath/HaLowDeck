import tempfile,pathlib,subprocess,hashlib,json,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d);bins=p/'bin';bins.mkdir()
 names=("settings-cli","web-config","mqtt-config","slot-runtime","live-source","supervisor")
 for i,name in enumerate(names):(bins/name).write_bytes(b'\x7fELF\x00'+(b'0.4.0\x00' if name=='web-config' else b'')+bytes([i])*100)
 key=p/'test-private.pem';subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',str(key)],check=True)
 out=p/'release'
 subprocess.run([sys.executable,str(ROOT/'prepare_release.py'),'--product-version','0.4.0','--build','6','--binaries',str(bins),'--output',str(out),'--key',str(key)],check=True)
 manifest=json.loads((out/'release.json').read_text());assert manifest['version']=='0.4.0' and manifest['ota_build']==6
 a=(out/manifest['asset']).read_bytes()
 assert {x.name for x in out.iterdir()}=={'HaLowDeck-v0.4.0.jwu','release.json','SHA256SUMS.txt','public.der'}
 assert hashlib.sha256(a[116:]).hexdigest()==manifest['payload_sha256']
 assert (out/'public.der').read_bytes()==subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout','-outform','DER'])
 assert key.read_bytes() not in b''.join(x.read_bytes() for x in out.iterdir())
 print('PASS: one build, one project signature, one OTA, public verification key only.')
