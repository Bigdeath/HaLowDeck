#!/usr/bin/env python3
"""Reject dangerous content in a HaLowDeck source export or exact git index."""
import argparse,pathlib,re,struct,subprocess,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
BLOCK_DIRS={".halowdeck-private","private","owner","build","work",".git",".zig-cache","zig-cache","zig-out","__pycache__","node_modules","halowdeck-preview"}
SUFFIXES={".c",".h",".S",".zig",".py",".ps1",".sh",".js",".html",".css",".svg",".md",".png",".jpg",".jpeg",".yml",".yaml"}
TOP={"Makefile",".gitignore"}
PRIVATE_MARKER=re.compile(rb"-----BEGIN (?:[A-Z0-9 ]{0,30})PRIVATE KEY-----")
CREDENTIALS=[
 ("GitHub token",re.compile(rb"gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}")),
 ("AWS access key",re.compile(rb"(?:AKIA|ASIA)[A-Z0-9]{16}")),
 ("JWT",re.compile(rb"eyJ[A-Za-z0-9_-]{20,}\.[A-Za-z0-9_-]{20,}\.[A-Za-z0-9_-]{20,}")),
 ("URL with credentials",re.compile(rb"(?:https?|rtsp|mqtt)://[^\s/@:]+:[^\s/@]+@")),
]
def png_chunks(data):
 if not data.startswith(b"\x89PNG\r\n\x1a\n"):raise ValueError("Invalid PNG.")
 pos=8;chunks=[]
 while pos+12<=len(data):
  n=struct.unpack_from(">I",data,pos)[0];kind=data[pos+4:pos+8];end=pos+12+n
  if end>len(data):raise ValueError("Truncated PNG.")
  if kind in (b"tEXt",b"zTXt",b"iTXt",b"eXIf"):raise ValueError("PNG has embedded text/EXIF metadata; sanitize and visually inspect.")
  chunks.append(kind);pos=end
  if kind==b"IEND":break
 if not chunks or chunks[-1]!=b"IEND" or pos!=len(data):raise ValueError("Unexpected trailing PNG data.")
def check(name,data):
 p=pathlib.PurePosixPath(name)
 if p.is_absolute() or any(x in BLOCK_DIRS or x==".." for x in p.parts):raise ValueError("Forbidden private/generated directory.")
 if p.name not in TOP and p.suffix not in SUFFIXES:raise ValueError("Unexpected file type.")
 if p.suffix==".png":
  if not p.is_relative_to(pathlib.PurePosixPath("docs/images")):raise ValueError("Images only belong in docs/images.")
  png_chunks(data);return
 if p.suffix in (".jpg",".jpeg"):
  raise ValueError("Convert inspected photos to metadata-free PNG before adding.")
 if b"\0" in data or data.startswith((b"\x7fELF",b"PK\x03\x04",b"JWU1")):raise ValueError("Binary/firmware contents forbidden.")
 if PRIVATE_MARKER.search(data):raise ValueError("Private key material present.")
 for label,test in CREDENTIALS:
  # Source's explicit negative test vectors are intentionally synthetic.
  hits=test.findall(data)
  if label=="URL with credentials":
   allowed={"test_slot_config.c":b"rtsp"+b"://"+b"u:p@","test_native_rtsp.py":b"rtsp"+b"://"+b"user:pass@","test_rtsp_pull.py":b"rtsp"+b"://"+b"user:pass@"}
   if p.name in allowed:hits=[h for h in hits if h!=allowed[p.name]]
  if hits:raise ValueError(label+" found; review.")
def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument("--staged",action="store_true");ap.add_argument("--root",type=pathlib.Path,default=ROOT);a=ap.parse_args();root=a.root.resolve()
 if a.staged:
  raw=subprocess.check_output(["git","ls-files","-z","--stage"],cwd=root)
  names=[]
  for record in raw.split(b"\0"):
   if not record:continue
   meta,name=record.split(b"\t",1);mode,oid,stage=meta.split()
   if mode not in (b"100644",b"100755") or stage!=b"0":sys.exit("REJECT: nonregular or unmerged staged entry "+name.decode())
   names.append(name.decode())
  entries=[(n,subprocess.check_output(["git","show",":"+n],cwd=root)) for n in names]
 else:
  paths=sorted(root.rglob("*"));entries=[]
  for p in paths:
   if not p.is_file():continue
   n=p.relative_to(root).as_posix()
   if p.is_symlink():sys.exit("REJECT: symlink "+n)
   entries.append((n,p.read_bytes()))
 errors=[]
 for n,b in entries:
  try:check(n,b)
  except ValueError as e:errors.append(f"{n}: {e}")
 if not entries:sys.exit("REJECT: empty repository/index.")
 if errors:sys.exit("REJECT:\n"+"\n".join(errors))
 print(f"PASS: {len(entries)} allowlisted text/source/image files; no binary firmware, private dirs, package or detected key/token content.")
 print("Manual review is still required: fixed LAN literals, test vectors, image pixels, ownership and licensing.")
if __name__=="__main__":main()
