"""合并所有 DLL 的 hook 占用,查询地址冲突。

用法:
    python hcheck.py 0x741970 0x741970-0x741975
"""
import os, sys, struct
import pefile

MOD = os.environ.get("MOD_DIR", ".")
DLLS = ["Phobos.dll", "Ares.dll", "Kratos.dll", "IHCore.dll", "SyringeEx.dll"]

def parse_dll(path):
    pe = pefile.PE(path, fast_load=True)
    image_base = pe.OPTIONAL_HEADER.ImageBase
    result = []
    for s in pe.sections:
        name = s.Name.rstrip(b"\x00").decode("latin1")
        if name in (".syhks00", ".syhks01", ".syhks02"):
            data = s.get_data()
            for i in range(0, len(data) - 15, 16):
                addr, size, nameptr = struct.unpack_from("<III", data, i)
                if addr in (0, 0xFFFFFFFF, 0xCCCCCCCC):
                    continue
                nm = ""
                try:
                    rva = nameptr - image_base
                    if 0 < rva < pe.OPTIONAL_HEADER.SizeOfImage:
                        nm = pe.get_data(rva, 96).split(b"\x00")[0].decode("latin1", "replace")
                except Exception:
                    pass
                result.append((addr, size, nm))
    return result

_cache = None
def allhooks():
    global _cache
    if _cache is None:
        _cache = []
        for d in DLLS:
            p = os.path.join(MOD, d)
            if not os.path.exists(p):
                continue
            for addr, size, nm in parse_dll(p):
                _cache.append((addr, size, nm, d))
    return _cache

def check(rng):
    lo, hi = rng
    hits = []
    for addr, size, nm, d in allhooks():
        # hook 覆盖 [addr, addr+size); 与 [lo,hi) 有交集?
        if addr < hi and (addr + max(size, 1)) > lo:
            hits.append((addr, size, nm, d))
    return hits

if __name__ == "__main__":
    for a in sys.argv[1:]:
        if "-" in a:
            lo, hi = a.split("-")
            lo = int(lo, 0); hi = int(hi, 0)
        else:
            lo = int(a, 0); hi = lo + 1
        hits = check((lo, hi))
        print(f"== {lo:#010x}..{hi:#010x}: {len(hits)} conflicts")
        for addr, size, nm, d in sorted(hits):
            print(f"   {d:<12} {addr:#010x} size={size} {nm}")
    print(f"\ntotal hooks loaded: {len(allhooks())}")
