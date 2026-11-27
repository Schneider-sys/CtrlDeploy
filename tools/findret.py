# -*- coding: utf-8 -*-
import sys, os, pefile
MOD_DIR = os.environ.get("MOD_DIR", ".")
pe = pefile.PE(os.path.join(MOD_DIR, "gamemd.exe"), fast_load=True)
img = pe.get_memory_mapped_image()
base = pe.OPTIONAL_HEADER.ImageBase
start = int(sys.argv[1], 0); end = int(sys.argv[2], 0)
for pat in [b"\xc2\x0c\x00", b"\xc2\x08\x00", b"\xc3"]:
    hits = []
    s = start - base; e = end - base
    while True:
        i = img.find(pat, s, e)
        if i < 0: break
        hits.append(base + i)
        s = i + 1
    print(pat.hex(), "=>", ["%08X" % h for h in hits[:12]], "n=%d" % len(hits))
