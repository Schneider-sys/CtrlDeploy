"""gamemd.exe 反汇编/PE 辅助工具 (capstone + pefile)

用法:
    python gd.py dis 0x741A00 0x741B00      反汇编 VA 区间
    python gd.py disv 0x741A00 40           从 VA 反汇编 N 条
    python gd.py hex 0x741A00 64            十六进制 dump
    python gd.py qword 0x7F5C70 40          读 DWORD 数组(如 vtable)
    python gd.py xrefs 0x739AC0             搜索 call/jmp 到目标
    python gd.py str <addr>                 读 C 字符串
"""
import sys, os, struct
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32, CS_OPT_SYNTAX_INTEL

EXE = os.path.join(os.environ.get("MOD_DIR", "."), "gamemd.exe")
IMAGE_BASE = 0x400000

_pe = None
_sections = None

def pe():
    global _pe, _sections
    if _pe is None:
        _pe = pefile.PE(EXE, fast_load=True)
        _sections = []
        for s in _pe.sections:
            va = s.VirtualAddress + IMAGE_BASE
            raw = s.PointerToRawData
            vsize = max(s.Misc_VirtualSize, s.SizeOfRawData)
            _sections.append((va, va + vsize, raw, s))
    return _pe

def va2off(va):
    pe()
    for va_start, va_end, raw, s in _sections:
        if va_start <= va < va_end:
            return raw + (va - va_start)
    raise ValueError(f"VA {va:#x} not mapped")

def read(va, size):
    off = va2off(va)
    with open(EXE, "rb") as f:
        f.seek(off)
        return f.read(size)

def dis(va, endva, show_bytes=True):
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.syntax = CS_OPT_SYNTAX_INTEL
    code = read(va, endva - va)
    for ins in md.disasm(code, va):
        if ins.address >= endva:
            break
        if show_bytes:
            b = " ".join(f"{x:02x}" for x in ins.bytes)
            print(f"{ins.address:08X}  {b:<32} {ins.mnemonic:<8} {ins.op_str}")
        else:
            print(f"{ins.address:08X}  {ins.mnemonic:<8} {ins.op_str}")

def hexdump(va, size):
    data = read(va, size)
    for i in range(0, len(data), 16):
        chunk = data[i:i+16]
        hx = " ".join(f"{b:02x}" for b in chunk)
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        print(f"{va+i:08X}  {hx:<48} {asc}")

def qwords(va, count):
    data = read(va, count*4)
    vals = struct.unpack(f"<{count}I", data)
    for i, v in enumerate(vals):
        print(f"[{i:3d}] {va+i*4:08X} -> {v:08X}")

def xrefs(target):
    """在整个 .text 中搜索 E8 rel32 (call) / E9 rel32 (jmp) 指向 target。"""
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True
    pe()
    results = []
    for va_start, va_end, raw, s in _sections:
        if not (s.Characteristics & 0x20000000):  # IMAGE_SCN_CNT_CODE
            continue
        data = read(va_start, va_end - va_start)
        for ins in md.disasm(data, va_start):
            if ins.mnemonic in ("call", "jmp") and ins.operands:
                op = ins.operands[0]
                # capstone 直接给绝对地址 (x86 32 位 rel32 会解析为 imm)
                if op.type == 2 and op.imm == target:  # X86_OP_IMM
                    results.append((ins.address, ins.mnemonic))
    return results

def cstr(va):
    data = read(va, 200)
    return data.split(b"\x00")[0].decode("latin1", "replace")

if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "dis":
        a = int(sys.argv[2], 0); b = int(sys.argv[3], 0)
        dis(a, b)
    elif cmd == "disv":
        a = int(sys.argv[2], 0); n = int(sys.argv[3])
        md = Cs(CS_ARCH_X86, CS_MODE_32); md.syntax = CS_OPT_SYNTAX_INTEL
        for i, ins in enumerate(md.disasm(read(a, n*15), a)):
            if i >= n: break
            b = " ".join(f"{x:02x}" for x in ins.bytes)
            print(f"{ins.address:08X}  {b:<32} {ins.mnemonic:<8} {ins.op_str}")
    elif cmd == "hex":
        if len(sys.argv) > 3:
            hexdump(int(sys.argv[2], 0), int(sys.argv[3], 0))
        else:
            hexdump(int(sys.argv[2], 0), 64)
    elif cmd == "dword":
        qwords(int(sys.argv[2], 0), int(sys.argv[3], 0) if len(sys.argv) > 3 else 8)
    elif cmd == "xrefs":
        for addr, m in xrefs(int(sys.argv[2], 0)):
            print(f"{addr:08X} {m} -> {int(sys.argv[2],0):08X}")
    elif cmd == "str":
        print(cstr(int(sys.argv[2], 0)))
