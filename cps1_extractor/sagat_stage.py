"""Sagat first-pass native actor audit (SF2HF World 921209).

Read actual HF spawn records and dispatch entries. World Warrior's
selector 0x14 is a lead only; do not import its action addresses.
Potential PC-relative/absolute LEA targets are NOT verified scripts.
No guessed images or actor ownership changes.
"""
import json
import struct
from stage_actors import actors, DISPATCH

def audit_sagat(p, folder):
    records=actors(p,9)
    # Bound the inspection window by the next known pool-8 entry point,
    # if one exists. This is raw evidence, not control-flow disassembly.
    handlers=sorted({int(a["handler"],16) for sid in range(12)
                     for a in actors(p,sid) if a["handler"]})
    result=[]
    for a in records:
        info=dict(record=a)
        if a["handler"]:
            start=int(a["handler"],16)
            if not 0<=start<len(p)-2 or start&1:
                raise ValueError("Invalid Sagat actor handler")
            end=min([len(p),start+256]+[h for h in handlers if h>start])
            raw=p[start:end]
            leads=[]
            for offset in range(0,len(raw)-3,2):
                pc=start+offset
                op=struct.unpack_from(">H",p,pc)[0]
                mode=op&0xf1ff
                if mode==0x41fa:
                    target=pc+2+struct.unpack_from(">h",p,pc+2)[0]
                elif mode==0x41f9 and pc+6<=end:
                    target=struct.unpack_from(">I",p,pc+2)[0]
                else:
                    continue
                if 0<=target<len(p)-8 and not target&1:
                    leads.append(dict(pc=hex(pc),opcode=hex(op),
                        target=hex(target),target_bytes=p[target:target+32].hex(),
                        status="unverified aligned LEA candidate"))
            info.update(handler_start=hex(start),inspection_end=hex(end),
                        handler_bytes=raw.hex(),lea_candidates=leads)
        result.append(info)
    audit=dict(stage_id=9,stage="Sagat",native_spawn_count=len(records),
        dispatch_table=hex(DISPATCH),actors=result,
        status="first-pass audit; exact HF animation scripts and OBJ placement unresolved",
        reference="World Warrior selector 0x14 has scroll and OBJ paths; HF identity must be verified locally",
        policy="Do not merge unresolved actors or use candidate addresses as verified scripts.")
    (folder/"sagat_actor_audit.json").write_text(json.dumps(audit,indent=2),encoding="utf-8")
    print("Sagat: native spawn/handler evidence exported; actor animation audit pending.")
    return audit
