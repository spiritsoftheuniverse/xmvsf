"""Native-pixel stage reference assembly. No new artwork or resampling.

This is an orthographic world-atlas reference, not a hardware viewport
emulation. Row scrolling, live palettes and unresolved OBJ actors are
not simulated. Keep the source atlases and actor manifests intact.
"""
import argparse
import json
from pathlib import Path
from scene_export import png_pixels,save,stamp,W,H

def compose(folder):
    folder=Path(folder)
    scene=json.loads((folder/"scene.json").read_text(encoding="utf-8"))
    sid=scene["stage_id"]
    if sid not in (1,2,4,5,6,7,8,9,10,11): raise ValueError("Reference composition not implemented for this stage")
    # Resting Dhalsim uses Scroll 2 temple and Scroll 3 foreground
    # elephants. Scroll 1 is alternate elephant art, not another pair.
    layers=[3,2,1] if sid in (1,5,6) else [1,2,3] if sid in (2,4) else [2,3,1] if sid==8 else [2,3]
    if sid in (9,10,11):
        # Native display register lists front-to-back planes: OBJ=0.
        # Use the ROM's order, not Bison's hand-selected order.
        order=list(reversed(scene["camera"]["layer_order_top_to_bottom"]))
        if sorted(order)!=[0,1,2,3]:
            raise ValueError("Unexpected native display order")
        layers=[l for l in order if l]
    else:
        order=[3,2,0,1] if sid==6 else [*layers,0]
    canvas=bytearray(W*H*4)
    for layer in order:
        path=folder/(f"scroll{layer}.png" if layer else "static_objects.png")
        if layer==0 and not path.exists(): continue
        w,h,pix=png_pixels(path)
        if (w,h)!=(W,H): raise ValueError("Unexpected source atlas dimensions")
        stamp(canvas,W,H,pix,w,h,0,0,True)
    # Native 768-wide world envelope, bottom aligned to ROM atlas.
    # Include upper source art beyond the normal 224-line viewport.
    width=scene["camera"]["visible_world_width"]
    left=scene["camera"]["min_x"]
    top=224
    if left+width>W: raise ValueError("World crop exceeds native atlas")
    height=H-top
    pixels=b"".join(canvas[(y*W+left)*4:(y*W+left+width)*4] for y in range(top,H))
    save(folder/"assembled_preview.png",pixels,width,height)
    meta=dict(stage=scene["name"],source="ROM-derived original scroll atlases and static OBJ overlay",
        width=width,height=height,atlas_crop=[left,top,width,height],
        layers_back_to_front=layers,composition_order=[l if l else "OBJ" for l in order],ground_y=scene["ground"]["atlas_boundary_y"]-top,
        omitted_state_layers=[1] if sid==7 else [],
        limitations=["orthographic reference, not live row-scroll composition",
                     "unresolved OBJ art and live palette effects are not included",
                     "Chun-Li preview displays the foreground Scroll 1 artwork above the street; not native viewport priority emulation" if sid==5 else "fixed atlas registration"],
        ceiling_strip="user-authored only; not generated")
    (folder/"assembled_preview.json").write_text(json.dumps(meta,indent=2),encoding="utf-8")
    print(f"{scene['name']}: {width}x{height} ROM-pixel reference")

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--stage",choices=("Vega","Balrog","Sagat","M_Bison","Zangief","Chun_Li","Ken","Blanka","E_Honda","Dhalsim","all"),default="Vega")
    ap.add_argument("--root",type=Path,default=Path(__file__).resolve().parent/"exports"/"sf2hf"/"stages")
    args=ap.parse_args()
    names={"Vega":"11_Vega","Balrog":"10_Balrog","Sagat":"09_Sagat","M_Bison":"08_M_Bison","Zangief":"06_Zangief","Chun_Li":"05_Chun_Li","Ken":"04_Ken","Blanka":"02_Blanka","E_Honda":"01_E_Honda","Dhalsim":"07_Dhalsim"}
    for stage in names.values() if args.stage=="all" else (names[args.stage],):
        compose(args.root/stage)
if __name__=="__main__":
    main()
