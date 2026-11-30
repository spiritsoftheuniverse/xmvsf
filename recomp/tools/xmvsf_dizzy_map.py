"""Resolve the four legacy dizzy hooks against the local Europe opcode view.
No US addresses are installed directly. No ROM bytes are written to the repo.
A missing or ambiguous structural signature disables the entire group.
"""
from pathlib import Path
import struct
import m68k

INIT=bytes.fromhex("1d7c000000833d7c000200f6")
AIR=bytes.fromhex("3d7c000200f6422e0083302e0008323b00064efb1002")
HAND=bytes.fromhex("50ee01351d7c00800083")
FLAG=bytes.fromhex("50ee0135")
CLEAR=bytes.fromhex("422e0135")
CAP=bytes.fromhex("0032003c003c003c003c003c0032003c003c003c003c003c003c003c003c0032003c003c003c")
def hits(mem,pattern,lo,hi):
    return [p for p in range(max(0,lo)&~1,min(len(mem)-len(pattern)+1,hi),2)
            if mem[p:p+len(pattern)]==pattern]
def unique(values,name):
    if len(values)!=1:
        raise ValueError(f"{name}: expected one match, found {[hex(x) for x in values]}")
    return values[0]
def target(mem,p):
    if mem[p:p+2] not in (b"\x4e\xb9",b"\x4e\xf9"):
        return None
    return int.from_bytes(mem[p+2:p+6],"big")
def resolve(mem,data):
    if data[0x08bc6c:0x08bc6c+len(CAP)]!=CAP:
        raise ValueError("Europe 961004 native capacity signature not present")
    init=unique(hits(mem,INIT,0x15000,0x15200),"dizzy init")
    air=unique(hits(mem,AIR,0xe680,0xe880),"air handler")
    hand=unique(hits(mem,HAND,0x12a80,0x12c80),"standing handoff")
    flag=unique(hits(mem,FLAG,init-0x90,init),"pop flag")
    # The original 87.99 landing sequence is four absolute JSRs then
    # ADDQ.W #2,8(A6). Match the entire shape AND four callee neighborhoods.
    landing=[]
    for p in range(air+0x50,air+0xb0,2):
        expected=(0x1038e,0x78d10,0x621ec,0x100f0)
        calls=[target(mem,p+n*6) for n in range(4)]
        if (all(mem[p+n*6:p+n*6+2]==b"\x4e\xb9" for n in range(4))
            and all(v is not None and abs(v-e)<=0x100 for v,e in zip(calls,expected))
            and mem[p+24:p+28]==bytes.fromhex("546e0008")):
            landing.append(p)
    ground=unique(landing,"native landing helper chain")
    # The stock 1C36 timeout references the same ground selector as 87.96.
    # Require an actual decoded direct transfer near the old relative site.
    selects=[]
    for p in range(air+0x160,air+0x1a0,2):
        i=m68k.decode(mem,p)
        if i.target is not None and i.flow in ("call","jump","branch","bra") and abs(i.target-0x11fc0)<=0x100:
            selects.append((p,i.target))
    # Some decoder flow names differ: explicit absolute JSR/JMP is an
    # equally strong native reference, never a synthetic guessed target.
    for p in range(air+0x160,air+0x1a0,2):
        v=target(mem,p)
        if v is not None and abs(v-0x11fc0)<=0x100:
            selects.append((p,v))
    selectors=sorted(set(v for _,v in selects))
    selector=unique(selectors,"native recovery selector")
    select_ref=next(p for p,v in selects if v==selector)
    # 87.99 calls US 016E76, four bytes before CLR.B 135(A6).
    # Europe has the clear at 016E7A. The stock callers need not encode
    # an absolute-long JSR: BSR, PC-relative JSR and tail branches count.
    # Keep the original instruction-boundary requirement, and record the
    # actual native reference in the runtime opcode guard.
    finals=[]
    final_refs={}
    for p in hits(mem,CLEAR,0x16d70,0x16f80):
        v=p-4
        first=m68k.decode(mem,v)
        refs=[]
        for q in range(0x400,min(len(mem)-6,0x100000),2):
            op=int.from_bytes(mem[q:q+2],"big")
            if not ((op & 0xff00) in (0x6000,0x6100) or op in
                    (0x4eb8,0x4eb9,0x4eba,0x4ef8,0x4ef9,0x4efa)):
                continue
            i=m68k.decode(mem,q)
            if i.target==v and i.flow in ("call","branch"):
                refs.append((q,i.length,i.text))
        print("XMVSF DIZZY FINALIZER CANDIDATE",hex(v),first.text,
              "length",first.length,"refs",refs[:16],flush=True)
        if first.length==4 and not first.interp and first.flow=="next" and refs:
            finals.append(v)
            final_refs[v]=refs
    finalizer=unique(finals,"combo finalizer")
    final_ref,final_ref_len,_=final_refs[finalizer][0]
    sites=dict(init=init,air=air,hand=hand,ground=ground+28,
               selector=selector,finalizer=finalizer)
    # Guard the original instruction windows, the actual call chain and
    # both destinations again against the running executable's ROM.
    windows=[(init,12),(air,22),(hand,10),(flag,4),(ground,36),
             (select_ref,6),(selector,16),(finalizer,16),(final_ref,final_ref_len)]
    for p,n in windows:
        if p<0 or p+n>len(mem):
            raise ValueError("guard outside ROM")
    return sites,windows

def generate(mem,data,out):
    path=Path(out)/"xmvsf_dizzy_sites.h"
    path.parent.mkdir(parents=True,exist_ok=True)
    try:
        sites,windows=resolve(mem,data)
        print("XMVSF DIZZY MAP READY", " ".join(f"{k}={v:06X}" for k,v in sites.items()),flush=True)
        text="#pragma once\n#include <cstddef>\n#include <cstdint>\n#include <cstring>\nnamespace cps2recomp::xmvsf_dizzy::local {\n"
        text+="inline constexpr bool ready=true;\n"
        for k,v in sites.items():
            text+=f"inline constexpr uint32_t {k}=0x{v:X};\n"
        text+="inline bool Verify(const uint8_t* p,std::size_t n){\n"
        for p,n in windows:
            b=mem[p:p+n]
            text+=f" static constexpr uint8_t sig{p:X}[]={{"+",".join(f"0x{x:02X}" for x in b)+"};\n"
            text+=f" if(!p || n<0x{p+n:X} || std::memcmp(p+0x{p:X},sig{p:X},{n}))return false;\n"
        text+=" return true;\n}\n}\n"
        hooks={sites[k] for k in ("init","air","hand","ground","selector","finalizer")}
        hooks.update((sites["init"]+12,sites["air"]+10)) # resume block starts
    except (ValueError,IndexError,struct.error) as e:
        print("XMVSF DIZZY MAP REFUSED:",e,flush=True)
        text="#pragma once\n#include <cstdint>\n#include <cstddef>\nnamespace cps2recomp::xmvsf_dizzy::local {\ninline constexpr bool ready=false;\ninline constexpr uint32_t init=0,air=0,hand=0,ground=0,selector=0,finalizer=0;\ninline bool Verify(const uint8_t*,std::size_t){return false;}\n}\n"
        hooks=set()
    if not path.exists() or path.read_text()!=text:
        path.write_text(text)
    return hooks
