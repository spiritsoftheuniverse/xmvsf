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
    # Europe 961004: 016E76 is an INTERNAL side-selection arm, not
    # a callable entry. The local listing proves 016F0C restores six
    # longwords (D0-D2/A0-A2) before RTS. Calling 016E76 skips the
    # matching save and consumes 24 bytes of the caller's stack.
    clear=unique(hits(mem,bytes.fromhex("41edc400422e0135"),
                      0x16d70,0x16f80),"combo finalizer internal arm")+4
    restore=unique(hits(mem,bytes.fromhex("4cdf07074e75"),
                        clear,clear+0x120),"combo finalizer restore/RTS")
    # MOVEM predecrement mask is reversed relative to postincrement.
    # Verify the entry saves exactly the restored registers and that
    # both native side-selection paths reach the common CLR.B.
    saves=hits(mem,bytes.fromhex("48e7e0e0"),clear-0x60,clear)
    def reaches_clear(entry,side):
        pc=entry+4
        chosen=None
        z=None
        for _ in range(16):
            if pc==clear:
                return chosen == (0xc400 if side==0 else 0xc000)
            if not entry+4<=pc<clear:
                return False
            ins=m68k.decode(mem,pc)
            raw=mem[pc:pc+ins.length]
            if raw in (bytes.fromhex("41edc000"),bytes.fromhex("41edc400")):
                chosen=int.from_bytes(raw[2:4],"big")
            elif raw==bytes.fromhex("4a2e0002"):
                z=side==0
            elif ins.flow=="cond" and raw[0] in (0x66,0x67) and z is not None:
                pc=ins.target if z==(raw[0]==0x67) else pc+ins.length
                continue
            elif ins.flow=="branch" and ins.target is not None:
                pc=ins.target
                continue
            else:
                return False
            pc+=ins.length
        return False
    candidates=[v for v in saves if reaches_clear(v,0) and reaches_clear(v,1)]
    for v in saves:
        print("XMVSF DIZZY FINALIZER SAVE",hex(v),
              "P1",reaches_clear(v,0),"P2",reaches_clear(v,1),flush=True)
    if not candidates:
        p=clear-0x30
        while p<clear:
            i=m68k.decode(mem,p)
            print(f"XMVSF FINALIZER ENTRY {p:06X} {mem[p:p+i.length].hex()} {i.text}",flush=True)
            p+=i.length
    finalizer=unique(candidates,"balanced combo finalizer entry")
    print("XMVSF DIZZY FINALIZER VERIFIED",hex(finalizer),
          "clear",hex(clear),"restore",hex(restore),"stack=24/24",flush=True)
    sites=dict(init=init,air=air,hand=hand,ground=ground+28,
               selector=selector,finalizer=finalizer)
    # Guard the original instruction windows, the actual call chain and
    # both destinations again against the running executable's ROM.
    windows=[(init,12),(air,22),(hand,10),(flag,4),(ground,36),
             (select_ref,6),(selector,16),(finalizer,restore+6-finalizer)]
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
