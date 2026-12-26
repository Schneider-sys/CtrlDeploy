#!/usr/bin/env python3
"""回读 CtrlDeploy.dll 的 .syhks 段并对照 gamemd.exe 校验 hook 表。

用法（在工程根目录）：
    python tools/verify_hooks.py --exe <gamemd.exe> [--mod-dir <mod 目录>] [--dll build/CtrlDeploy.dll]

检查内容：
  1. .syhks00 中注册的 (addr, size, handler) 与 EXPECTED 表逐条一致；
  2. 每个 addr 在 gamemd.exe 中确实是一条指令的起点，且 size 恰好覆盖
     整数条完整指令（不多不少、不落到别人指令中间）；
  3. 可选：只读扫描 mod 目录下所有 DLL 的 .syhks 段，列出同址占用者及
     其 size；同址各扩展声明的 size 必须等于同一条原指令的长度。
"""
import argparse
import os
import struct
import sys

import capstone
import pefile

IMAGE_BASE = 0x400000  # gamemd.exe 默认基址

# 本 DLL 声明的 hook 表：地址 -> (大小, handler 导出名, 说明)
EXPECTED = {
    0x52473F: (5, "CtrlDeploy_InfantryType_LoadFromINI", "InfantryTypeClass::LoadFromINI (Phobos 同址)"),
    0x747E90: (5, "CtrlDeploy_UnitType_LoadFromINI", "UnitTypeClass::LoadFromINI (Phobos 同址)"),
    0x41CD82: (7, "CtrlDeploy_AircraftType_LoadFromINI", "AircraftTypeClass::LoadFromINI (Phobos 同址)"),
    0x464A49: (10, "CtrlDeploy_BuildingType_LoadFromINI", "BuildingTypeClass::LoadFromINI (Ares+Phobos 同址)"),
    0x4F451B: (5, "CtrlDeploy_DrawPreview", "渲染循环 0x4F451B (独占)"),
    0x55D365: (6, "CtrlDeploy_MainLoop_Poll", "MainLoop 0x55D365 (独占)"),
}


def read_our_hooks(path):
    pe = pefile.PE(path)
    hooks = []
    for sec in pe.sections:
        name = sec.Name.rstrip(b"\0").decode("latin1")
        if not name.startswith(".syhks"):
            continue
        data = sec.get_data()
        for off in range(0, len(data) // 16 * 16, 16):
            addr, size, _h2, _h3 = struct.unpack("<IIII", data[off:off + 16])
            if addr == 0 and size == 0:
                continue
            hooks.append((addr, size, name))
    return pe, hooks


def disasm_at(md, image, va):
    """从 va 开始线性反汇编，返回指令列表。"""
    off = va - IMAGE_BASE
    code = image[off:off + 64]
    return list(md.disasm(code, va))


def instruction_starts_before(md, image, va, lookback=24):
    """在 va 之前若干字节的每个偏移开始线性反汇编，收集所有落点。"""
    starts = set()
    base = va - lookback
    for delta in range(lookback):
        start = base + delta
        off = start - IMAGE_BASE
        if off < 0:
            continue
        for ins in md.disasm(image[off:off + lookback + 32], start):
            if ins.address >= va:
                break
            starts.add(ins.address + ins.size)
    return starts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dll", default=os.path.join("build", "CtrlDeploy.dll"))
    ap.add_argument("--exe", required=True)
    ap.add_argument("--mod-dir", default=None)
    args = ap.parse_args()

    # 控制台可能是 GBK：统一按 UTF-8 输出并容错，避免 ✓ 之类字符触发 UnicodeEncodeError
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass

    ok = True
    pe, hooks = read_our_hooks(args.dll)
    print("DLL:", args.dll, "| size", os.path.getsize(args.dll), "| hooks found:", len(hooks))
    for addr, size, sec in hooks:
        print("  .syhks: addr=0x%X size=%d (%s)" % (addr, size, sec))

    got = {addr: size for addr, size, _ in hooks}
    want = {addr: v[0] for addr, v in EXPECTED.items()}
    if got != want:
        ok = False
        print("MISMATCH: declared hooks != EXPECTED")
        for addr in sorted(set(got) | set(want)):
            if got.get(addr) != want.get(addr):
                print("   0x%X: dll=%s expected=%s" % (addr, got.get(addr), want.get(addr)))
    else:
        print("OK: 6 个 hook 的 addr/size 与声明表完全一致")

    image = open(args.exe, "rb").read()
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = False

    print("\n指令边界校验 (gamemd.exe: %s):" % args.exe)
    print("  %-8s %-4s %-14s %-6s %-6s %s" % ("addr", "size", "cover", "start", "end", "original instruction(s)"))
    for addr, (size, handler, note) in sorted(EXPECTED.items()):
        insns = disasm_at(md, image, addr)
        covered = 0
        text = []
        for ins in insns:
            if covered >= size:
                break
            text.append("%s %s" % (ins.mnemonic, ins.op_str))
            covered += ins.size
        starts = instruction_starts_before(md, image, addr)
        start_ok = addr in starts
        end_ok = covered == size
        if not (start_ok and end_ok):
            ok = False
        print("  0x%06X %-4d %-14s %-6s %-6s %s" % (
            addr, size, ("%d/%d" % (covered, size)) + ("[OK]" if end_ok else "[BAD]"),
            "OK" if start_ok else "BAD", "OK" if end_ok else "BAD", " ; ".join(text)))
        print("           handler=%s | %s" % (handler, note))

    # handler 返回 0 校验：handler 必须最终以“把 eax 清零后 ret”结束（链式共存要求 return 0）
    print(""); print("handler 返回 0 校验:")
    exp = {}
    if hasattr(pe, "DIRECTORY_ENTRY_EXPORT") and pe.DIRECTORY_ENTRY_EXPORT:
        for sym in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            if sym.name:
                exp[sym.name.decode("latin1", "replace")] = sym.address
    handlers_ok = True
    dll_image = pe.get_memory_mapped_image()
    dll_base = pe.OPTIONAL_HEADER.ImageBase
    for addr, (size, handler, note) in sorted(EXPECTED.items()):
        rva = exp.get(handler)
        if rva is None:
            print("  %-42s MISSING export" % handler)
            ok = False
            handlers_ok = False
            continue
        insns = list(md.disasm(dll_image[rva:rva + 96], dll_base + rva))
        ret_idx = next((i for i, ins in enumerate(insns) if ins.mnemonic == "ret"), None)
        zeroed = False
        if ret_idx is not None:
            window = insns[max(0, ret_idx - 4):ret_idx]
            for w in window:
                o = w.op_str.replace(" ", "")
                if w.mnemonic in ("xor", "sub") and o == "eax,eax":
                    zeroed = True
                if w.mnemonic == "mov" and o == "eax,0":
                    zeroed = True
        if zeroed:
            print("  %-42s OK  xor eax,eax before ret at 0x%X" % (handler, insns[ret_idx].address))
        else:
            ok = False
            handlers_ok = False
            tail = " ; ".join("%s %s" % (i.mnemonic, i.op_str) for i in insns[:12])
            print("  %-42s BAD (no zero-eax return found) head: %s" % (handler, tail))
    if handlers_ok:
        print("OK: 6 个 handler 均以 return 0 结束")

    if args.mod_dir:
        print("\n同址占用扫描 (只读): %s" % args.mod_dir)
        hooks_at = {}
        dlls = 0
        for fn in sorted(os.listdir(args.mod_dir)):
            if not fn.lower().endswith(".dll"):
                continue
            fp = os.path.join(args.mod_dir, fn)
            try:
                other = pefile.PE(fp, fast_load=True)
            except Exception:
                continue
            dlls += 1
            for sec in other.sections:
                if not sec.Name.startswith(b".syhks"):
                    continue
                data = sec.get_data()
                for off in range(0, len(data) // 16 * 16, 16):
                    a, sz = struct.unpack("<II", data[off:off + 8])
                    if a:
                        hooks_at.setdefault(a, []).append((fn, sz))
        print("  scanned %d DLLs" % dlls)
        ours_name = os.path.basename(args.dll).lower()
        for addr in sorted(EXPECTED):
            want_size = EXPECTED[addr][0]
            occupants = hooks_at.get(addr, [])
            parts = []
            for fn, sz in occupants:
                mark = "" if sz == want_size else " [!size mismatch]"
                if sz != want_size:
                    ok = False
                parts.append("%s(size=%d%s)" % (fn, sz, mark))
            print("  0x%06X ours(size=%d): %s" % (addr, want_size, ", ".join(parts) if parts else "FREE"))
            print("           -> %s" % ("; ".join(fn for fn, _ in occupants if fn.lower() != ours_name) or "(无其他扩展)"))

    print("\nRESULT:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
