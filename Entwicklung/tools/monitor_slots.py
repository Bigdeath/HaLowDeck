#!/usr/bin/env python3
"""Prepare a local copy of a monitor configuration; never writes to the monitor."""
import argparse,pathlib,re,sys
def patch(content,identities):
    values=identities.read_text(encoding="ascii").strip().split()
    if len(values)!=4 or not re.fullmatch(r"[0-9]{6}",values[0]):raise ValueError("Invalid virtual identity file.")
    macs=values[1:]
    if len(set(macs))!=3 or not all(re.fullmatch(r"02(?::[0-9a-f]{2}){5}",m) for m in macs):
        raise ValueError("Expected three distinct, locally administered MAC addresses.")
    def field(n):
        matches=list(re.finditer(rb"(?im)^([ \t]*device"+str(n).encode()+rb"[ \t]*=[ \t]*)([^\r\n]*)(\r?)(?=\n|\Z)",content))
        if len(matches)!=1:raise ValueError(f"Expected exactly one device{n} field.")
        return matches[0]
    original=field(0)
    if not re.fullmatch(rb"[0-9a-fA-F]{2}(?::[0-9a-fA-F]{2}){5}",original.group(2).strip()):raise ValueError("Original slot 1 is not paired; stop.")
    if original.group(2).strip().lower() in [x.encode() for x in macs]:raise ValueError("Virtual MAC collides with original camera.")
    replacements=[]
    for n,mac in enumerate(macs,1):
        m=field(n)
        if m.group(2).strip():raise ValueError(f"Slot {n+1} is already occupied; stop.")
        replacements.append((m.start(2),m.end(2),mac.upper().encode("ascii")))
    out=content
    for start,end,value in reversed(sorted(replacements)):out=out[:start]+value+out[end:]
    return out
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--original",required=True,type=pathlib.Path);p.add_argument("--identities",required=True,type=pathlib.Path);p.add_argument("--output",required=True,type=pathlib.Path);a=p.parse_args()
    try:
        if a.original.is_symlink() or a.identities.is_symlink():raise ValueError("Expected regular input files.")
        b=a.original.read_bytes()
        if not 1<=len(b)<=65536:raise ValueError("Unexpected configuration size.")
        with a.output.open("xb") as f:f.write(patch(b,a.identities))
        print("Prepared local copy: original slot 1 unchanged; previously empty slots 2–4 filled. No monitor access.")
    except (ValueError,OSError) as e:sys.exit(str(e))
if __name__=="__main__":main()
