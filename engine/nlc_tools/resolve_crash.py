# NLC: resolve the native stack traces in an xray log to function, file and line.
#
# Usage:
#   python -I engine\nlc_tools\resolve_crash.py <xray_*.log> [--build <builds\folder>]
#
# The tester's game has no PDB, so the log only shows raw addresses next to the nearest
# exported name ("Fun: [vsnprintf()] + [4726085 byte(s)]"), which is meaningless. The raw
# AddrPC.Offset values are exact. This tool:
#   1. reads "build date: [Dec  4 2026 09:37:26]" from the log and finds the archived
#      build in engine\nlc_tools\builds\<date>_<sha8>\ whose xrEngine.exe contains that
#      date and time (the version banner embeds __DATE__ / __TIME__);
#   2. works out where the exe was loaded: every "export+offset" frame votes for a base
#      address (runtime address - export RVA - offset); only 64 KB aligned bases count and the
#      one most frames agree on wins (the tester's dbghelp mislabels some exports, often vsnprintf);
#   3. looks every xrEngine.exe frame up in that build's xrEngine.pdb with dbghelp.dll.
# Windows only (dbghelp.dll from System32). Lua-only crashes need no tool: their Lua
# traceback is already in the log.
import ctypes
import os
import re
import struct
import sys
from collections import Counter
from ctypes import wintypes as W

HERE = os.path.dirname(os.path.abspath(__file__))
BUILDS = os.path.join(HERE, "builds")
LOAD_BASE = 0x140000000


def find_build(log_text):
    m = re.search(r"build date: \[(\w{3} [ \d]\d \d{4}) (\d\d:\d\d:\d\d)\]", log_text)
    if not m:
        sys.exit("no 'build date:' line in the log; pass --build")
    date, time = m.group(1).encode(), m.group(2).encode()
    hits = []
    for name in sorted(os.listdir(BUILDS)):
        exe = os.path.join(BUILDS, name, "xrEngine.exe")
        if not os.path.isfile(exe):
            continue
        data = open(exe, "rb").read()
        if date in data and time in data:
            hits.append(os.path.join(BUILDS, name))
    if not hits:
        sys.exit(f"no archived build has build date {m.group(1)} {m.group(2)}; pass --build")
    if len(hits) > 1:
        print(f"! several builds match, using the last: {hits}")
    return hits[-1], f"{m.group(1)} {m.group(2)}"


def pe_exports(path):
    pe = open(path, "rb").read()
    e = struct.unpack_from("<I", pe, 0x3C)[0]
    opt = e + 24
    nsec = struct.unpack_from("<H", pe, e + 6)[0]
    optsz = struct.unpack_from("<H", pe, e + 20)[0]
    secs = [struct.unpack_from("<IIII", pe, opt + optsz + i * 40 + 8) for i in range(nsec)]

    def off(rva):
        for vs, va, rs, ro in secs:
            if va <= rva < va + max(vs, rs):
                return rva - va + ro
        raise ValueError(hex(rva))

    o = off(struct.unpack_from("<I", pe, opt + 112)[0])
    n = struct.unpack_from("<I", pe, o + 24)[0]
    f, nm, od = struct.unpack_from("<III", pe, o + 28)
    out = {}
    for i in range(n):
        nr = struct.unpack_from("<I", pe, off(nm) + 4 * i)[0]
        ordi = struct.unpack_from("<H", pe, off(od) + 2 * i)[0]
        s = off(nr)
        out[pe[s:pe.index(bytes(1), s)].decode()] = struct.unpack_from("<I", pe, off(f) + 4 * ordi)[0]
    size = struct.unpack_from("<I", pe, opt + 56)[0]  # SizeOfImage
    return out, size


class SYMBOL_INFO(ctypes.Structure):
    _fields_ = [("SizeOfStruct", W.ULONG), ("TypeIndex", W.ULONG), ("Reserved", ctypes.c_uint64 * 2),
                ("Index", W.ULONG), ("Size", W.ULONG), ("ModBase", ctypes.c_uint64), ("Flags", W.ULONG),
                ("Value", ctypes.c_uint64), ("Address", ctypes.c_uint64), ("Register", W.ULONG),
                ("Scope", W.ULONG), ("Tag", W.ULONG), ("NameLen", W.ULONG), ("MaxNameLen", W.ULONG),
                ("Name", ctypes.c_char * 1024)]


class IMAGEHLP_LINE64(ctypes.Structure):
    _fields_ = [("SizeOfStruct", W.DWORD), ("Key", ctypes.c_void_p), ("LineNumber", W.DWORD),
                ("FileName", ctypes.c_char_p), ("Address", ctypes.c_uint64)]


class Symbols:
    def __init__(self, build_dir):
        exe = os.path.join(build_dir, "xrEngine.exe")
        if not os.path.isfile(os.path.join(build_dir, "xrEngine.pdb")):
            sys.exit(f"no xrEngine.pdb in {build_dir}")
        self.dbg = ctypes.WinDLL("dbghelp")
        self.h = ctypes.c_void_p(0x4E4C43)
        self.dbg.SymSetOptions(0x2 | 0x10)  # UNDNAME | LOAD_LINES (no deferred load)
        self.dbg.SymInitializeW.argtypes = [ctypes.c_void_p, W.LPCWSTR, W.BOOL]
        if not self.dbg.SymInitializeW(self.h, build_dir, False):
            sys.exit("SymInitialize failed")
        self.dbg.SymLoadModuleExW.restype = ctypes.c_uint64
        self.dbg.SymLoadModuleExW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, W.LPCWSTR, W.LPCWSTR,
                                              ctypes.c_uint64, W.DWORD, ctypes.c_void_p, W.DWORD]
        if not self.dbg.SymLoadModuleExW(self.h, None, exe, None, LOAD_BASE, 0, None, 0):
            sys.exit("SymLoadModuleEx failed")

    def lookup(self, rva):
        a = ctypes.c_uint64(LOAD_BASE + rva)
        s = SYMBOL_INFO()
        s.SizeOfStruct = 88  # sizeof(SYMBOL_INFO) with Name[1]
        s.MaxNameLen = 1023
        disp = ctypes.c_uint64()
        name = "?"
        if self.dbg.SymFromAddr(self.h, a, ctypes.byref(disp), ctypes.byref(s)):
            name = f"{s.Name.decode(errors='replace')}+0x{disp.value:x}"
        ln = IMAGEHLP_LINE64()
        ln.SizeOfStruct = ctypes.sizeof(IMAGEHLP_LINE64)
        d2 = W.DWORD()
        where = ""
        if self.dbg.SymGetLineFromAddr64(self.h, a, ctypes.byref(d2), ctypes.byref(ln)):
            f = ln.FileName.decode(errors="replace")
            i = f.lower().find("ogsr_engine\\")
            where = f"  {f[i:] if i >= 0 else f}:{ln.LineNumber}"
        return name + where


FRAME = re.compile(r"Module: \[([^\]]*)\], AddrPC\.Offset: \[([0-9A-Fa-f]+)\](?:, Fun: \[([^\]]*?)\(\)\] \+ \[(\d+) byte)?")


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__ or "usage: resolve_crash.py <log> [--build <dir>]")
    log = args[0]
    text = open(log, "rb").read().decode("cp1251", errors="replace")
    if "--build" in args:
        build = os.path.abspath(args[args.index("--build") + 1])
        stamp = "(given)"
    else:
        build, stamp = find_build(text)
    exe = os.path.join(build, "xrEngine.exe")
    exports, size = pe_exports(exe)
    print(f"log:   {log}\nbuild: {build}  (build date {stamp})")

    # split into stack-trace blocks: consecutive lines with Module: frames
    blocks, cur, head = [], [], ""
    lines = text.splitlines()
    for i, line in enumerate(lines):
        m = FRAME.search(line)
        if m:
            if not cur:
                head = next((lines[j].strip() for j in range(i - 1, max(i - 4, -1), -1) if "stack trace" in lines[j] or "ExceptionCode" in lines[j]), "")
            cur.append(m)
        elif cur:
            blocks.append((head, cur))
            cur = []
    if cur:
        blocks.append((head, cur))
    if not blocks:
        sys.exit("no native stack frames in the log")

    votes = Counter()
    for _, fr in blocks:
        for m in fr:
            if m.group(1).lower().endswith("xrengine.exe") and m.group(3) in exports:
                b = int(m.group(2), 16) - exports[m.group(3)] - int(m.group(4))
                # a module loads at a 64 KB boundary; mislabeled exports (often vsnprintf) give unaligned bases
                # and can outnumber the true anchors, so they get no vote
                if b % 0x10000 == 0:
                    votes[b] += 1
    if not votes:
        sys.exit("no export-anchored frame to locate the exe; cannot resolve")
    base, n = votes.most_common(1)[0]
    print(f"runtime base 0x{base:X} ({n} of {sum(votes.values())} anchored frames agree)")
    if n < 2:
        print("! weak anchor: only one frame supports this base, check the output for sense")

    sym = Symbols(build)
    seen = set()
    for head, fr in blocks:
        key = tuple(m.group(2) for m in fr)
        if key in seen:
            continue
        seen.add(key)
        print(f"\n== {head or 'stack trace'}")
        for m in fr:
            addr = int(m.group(2), 16)
            mod = os.path.basename(m.group(1))
            if mod.lower() == "xrengine.exe" and 0 <= addr - base < size:
                print(f"  {addr:016X}  {sym.lookup(addr - base)}")
            else:
                print(f"  {addr:016X}  [{mod}] {m.group(3) or ''}")


if __name__ == "__main__":
    main()
