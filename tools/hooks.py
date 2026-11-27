"""解析 DLL 的 .syhks00 / .syringe 段,输出 hook 地址列表。

用法: python hooks.py <dll> [<dll>...]
      python hooks.py --all          解析 MOD 目录里所有可疑 DLL
      python hooks.py --check 0xADDR  检查某个地址是否被占用
"""
import struct, sys, os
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
                if addr == 0 or addr == 0xFFFFFFFF or addr == 0xCCCCCCCC:
                    continue
                # nameptr 是 VA(绝对地址);转 RVA 读字符串
                nm = ""
                try:
                    rva = nameptr - image_base
                    if 0 < rva < pe.OPTIONAL_HEADER.SizeOfImage:
                        raw = pe.get_data(rva, 128)
                        nm = raw.split(b"\x00")[0].decode("latin1", "replace")
                except Exception:
                    pass
                result.append((addr, size, nm, name))
    return result, pe

def parse_syringe_old(path):
    """Syringe <=0.6 的 .syringe 段: 每条 {uint32 offset; char name[?]}, 12+? 字节"""
    pe = pefile.PE(path, fast_load=True)
    out = []
    for s in pe.sections:
        if s.Name.rstrip(b"\x00").decode("latin1") == ".syringe":
            data = s.get_data()
            # 旧格式实为 16 字节: offset, size, name[8]? 尝试两种
            for ent in (16, 12, 20, 24, 32):
                if len(data) % ent: continue
                for i in range(0, len(data), ent):
                    addr = struct.unpack_from("<I", data, i)[0]
                    nm = data[i+4:i+ent].split(b"\x00")[0].decode("latin1","replace")
                    if 0x400000 <= addr <= 0x1000000 and nm and all(32 <= ord(c) < 127 for c in nm):
                        out.append((addr, ent-4, nm, ent))
                if out: break
    return out

def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "--check":
        target = int(sys.argv[2], 0)
        for d in DLLS:
            p = os.path.join(MOD, d)
            if not os.path.exists(p): continue
            r, _ = parse_dll(p)
            r2 = parse_syringe_old(p) if not r else []
            for addr, size, nm, sec in r + r2:
                if addr <= target < addr + max(size, 1):
                    print(f"CONFLICT: {d} {sec} {addr:#x}+{size} {nm}")
        return
    if len(sys.argv) >= 2 and sys.argv[1] == "--all":
        targets = [os.path.join(MOD, d) for d in DLLS]
    else:
        targets = sys.argv[1:]
    allh = {}
    for p in targets:
        if not os.path.exists(p):
            print(f"!! missing {p}"); continue
        r, _ = parse_dll(p)
        if not r:
            r2 = parse_syringe_old(p)
            if r2:
                print(f"== {os.path.basename(p)} (old .syringe, {len(r2)} entries)")
                for addr, size, nm, ent in r2:
                    print(f"   {addr:08X} size={size} {nm}")
                continue
        print(f"== {os.path.basename(p)} (.syhks00, {len(r)} entries)")
        for addr, size, nm, sec in r:
            allh[addr] = nm
        for addr, size, nm, sec in sorted(r):
            print(f"   {addr:08X} size={size:<3} {nm}")
    with open(os.path.join(os.path.dirname(__file__), "hook_addrs.txt"), "w") as f:
        for a in sorted(allh):
            f.write(f"{a:08X} {allh[a]}\n")
    print(f"\ntotal unique hook addresses: {len(allh)}")

if __name__ == "__main__":
    main()
