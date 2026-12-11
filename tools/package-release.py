#!/usr/bin/env python3
"""Package tracked source + a merged image. Run AFTER committing the build sources."""
import argparse, pathlib, subprocess, zipfile, hashlib
p=argparse.ArgumentParser();p.add_argument('merged',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args();root=pathlib.Path(__file__).resolve().parents[1]
merged=a.merged.read_bytes(); app=(root/'fan-direct/.pio/build/c3/firmware.bin').read_bytes();assert merged[65536:65536+len(app)]==app and merged[0]==0xe9
files=subprocess.check_output(['git','-C',str(root),'ls-tree','-r','--name-only','HEAD']).decode().splitlines();a.output.parent.mkdir(exist_ok=True,parents=True)
with zipfile.ZipFile(a.output,'w',zipfile.ZIP_DEFLATED) as z:
 for f in files:z.writestr(f,subprocess.check_output(['git','-C',str(root),'show','HEAD:'+f]))
 z.writestr('firmware/fan-direct-4mb.bin',merged)
with zipfile.ZipFile(a.output) as z:
 assert z.testzip() is None
 for f in ['fan-direct/Follow.h','fan-direct/PrinterNet.cpp','docs/printer-lan.md','docs/direct/A1-P14-direct.pdf','docs/cover/enclosure.png','firmware/fan-direct-4mb.bin']:assert f in z.namelist(),f
print(a.output,hashlib.sha256(a.output.read_bytes()).hexdigest())
