# -*- coding: utf-8 -*-
import sys, struct, pefile
pe = pefile.PE(r"D:\Game\RA2\YRMOD\gamemd.exe", fast_load=True)
img = pe.get_memory_mapped_image()
base = pe.OPTIONAL_HEADER.ImageBase
for arg in sys.argv[1:]:
    va = int(arg, 0)
    pat = struct.pack("<I", va)
    hits = []
    start = 0
    while True:
        i = img.find(pat, start)
        if i < 0: break
        hits.append(base + i)
        start = i + 1
    print("VA %08X  hits=%d" % (va, len(hits)))
    for h in hits[:20]:
        print("   %08X" % h)
