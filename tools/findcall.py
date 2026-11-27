# -*- coding: utf-8 -*-
import sys, os, struct, pefile
MOD_DIR = os.environ.get("MOD_DIR", ".")
pe = pefile.PE(os.path.join(MOD_DIR, "gamemd.exe"), fast_load=True)
img = pe.get_memory_mapped_image()
base = pe.OPTIONAL_HEADER.ImageBase
targets = [int(a, 0) for a in sys.argv[1:]]
for tgt in targets:
    hits = []
    for i in range(len(img) - 5):
        if img[i] == 0xE8:
            rel = struct.unpack_from("<i", img, i + 1)[0]
            if base + i + 5 + rel == tgt:
                hits.append(base + i)
    print("call %08X: %d hits %s" % (tgt, len(hits), ["%08X" % h for h in hits[:10]]))
