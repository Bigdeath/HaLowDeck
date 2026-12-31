#!/usr/bin/env python3
"""One official HaLowDeck release, one compiled payload, one Ed25519 project key.
Local signer only. No private keys, credentials, OEM data or network requests in output.
Publishing remains a separate explicit release step."""
from pathlib import Path
from argparse import ArgumentParser
import hashlib, json, os, re, struct, subprocess, sys, tempfile
sys.path.insert(0,str(Path(__file__).parent/'integration/firmware-build'))
from pack_update import build,NAMES

def run(*a,**kwargs): return subprocess.check_output(list(map(str,a)),**kwargs)
def main():
 p=ArgumentParser(description=__doc__)
 p.add_argument('--product-version',required=True)
 p.add_argument('--build',type=int,required=True)
 p.add_argument('--key',type=Path,required=True)
 p.add_argument('--binaries',type=Path,default=Path(__file__).parent/'build/ota-bin')
 p.add_argument('--output',type=Path,required=True)
 a=p.parse_args()
 v=a.product_version.removeprefix('v')
 if not re.fullmatch(r'(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})',v):raise SystemExit('Nur freigegebene Produktversion für Veröffentlichung (x.y.z).')
 if not 1<=a.build<=2**32-1:raise SystemExit('Ungültiger OTA-Build.')
 if a.output.exists():raise SystemExit('Ziel existiert. Kein Überschreiben.')
 web=(a.binaries/'web-config').read_bytes()
 if b'\0'+v.encode()+b'\0' not in web:raise SystemExit('Web-Binary enthält nicht die angegebene Produktversion. Zuerst neu bauen.')
 os.umask(0o077)
 with tempfile.TemporaryDirectory(dir=a.output.parent) as tmp:
  stage=Path(tmp)/'release';stage.mkdir()
  frozen=Path(tmp)/'binaries';frozen.mkdir()
  for name in NAMES:
   f=a.binaries/name
   if f.is_symlink() or not f.is_file():raise SystemExit('Ungültiges Binary: '+name)
   (frozen/name).write_bytes(f.read_bytes())
  if (frozen/'web-config').read_bytes()!=web:raise SystemExit('Build wurde gleichzeitig verändert.')
  pub=run('openssl','pkey','-in',a.key,'-pubout','-outform','DER')
  if len(pub)!=44 or pub[:12]!=bytes.fromhex('302a300506032b6570032100'):raise SystemExit('Nur Ed25519-Schlüssel erlaubt.')
  output=stage/f'HaLowDeck-v{v}.jwu'
  build(frozen,a.build,a.key,output,compressed=True)
  raw=output.read_bytes();ver,n=struct.unpack_from('<II',raw,12)
  if ver!=a.build or len(raw)!=116+n or hashlib.sha256(raw[116:]).digest()!=raw[20:52]:raise RuntimeError('Paketprüfung fehlgeschlagen.')
  h,s,k=(Path(tmp)/x for x in ('head','sig','public.der'))
  h.write_bytes(raw[:52]);s.write_bytes(raw[52:116]);k.write_bytes(pub)
  run('openssl','pkeyutl','-verify','-pubin','-inkey',k,'-keyform','DER','-rawin','-in',h,'-sigfile',s)
  (stage/'public.der').write_bytes(pub)
  hashes={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in (output,stage/'public.der')}
  manifest={'version':v,'ota_build':a.build,'payload_sha256':raw[20:52].hex(),'public_key_sha256':hashlib.sha256(pub[-32:]).hexdigest(),'asset':output.name,'sha256':hashes[output.name],'bytes':len(raw)}
  (stage/'release.json').write_text(json.dumps(manifest,indent=2)+'\n')
  (stage/'SHA256SUMS.txt').write_text(''.join(f"{h}  {n}\n" for n,h in hashes.items()))
  os.rename(stage,a.output)
 print('Eine Version, ein Build, eine verifizierte Signatur:',a.output)
if __name__=='__main__':main()
