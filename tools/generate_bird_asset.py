#!/usr/bin/env python3
"""Build the five-bird AURA wardrobe as RGB565 + packed 4-bit alpha."""
import base64, io, re
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]; W,H=236,157
items=[("ORIGIN","aura_original_bird.png"),("PEARL","aura_pearl_finch.png"),("PARROT","aura_parrot.png"),("LOVEBIRD","aura_lovebird.png"),("CUCKOO","aura_cuckoo.png")]
html=(ROOT/"AURA_Original_Bird_Interactive_V3.html").read_text(); m=re.search(r"originalBirdImage\.src='data:image/png;base64,([^']+)'",html)
(ROOT/"assets").mkdir(exist_ok=True); Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert("RGBA").save(ROOT/"assets/aura_original_bird.png")
def fit(path):
 im=Image.open(path).convert("RGBA"); box=im.getchannel("A").getbbox(); im=im.crop(box) if box else im; im.thumbnail((W,H),Image.Resampling.LANCZOS); out=Image.new("RGBA",(W,H)); out.alpha_composite(im,((W-im.width)//2,(H-im.height)//2)); return out
def encode(im):
 pix=list(im.getdata()); rgb=[((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3) for r,g,b,_ in pix]; a=[(v+8)//17 for *_,v in pix]; return rgb,[(a[i]<<4)|(a[i+1] if i+1<len(a) else 0) for i in range(0,len(a),2)]
def rows(values,fmt,count): return "\n".join("    "+",".join(fmt(v) for v in values[i:i+count])+"," for i in range(0,len(values),count))
encoded=[encode(fit(ROOT/"assets"/fn)) for _,fn in items]
(ROOT/"src/bird_asset.h").write_text(f'''#ifndef AURA_BIRD_ASSET_H
#define AURA_BIRD_ASSET_H
#include <stdint.h>
#define AURA_BIRD_W {W}
#define AURA_BIRD_H {H}
#define AURA_BIRD_COUNT {len(items)}
extern const char *const aura_bird_names[AURA_BIRD_COUNT];
extern const uint16_t aura_bird_rgb565[AURA_BIRD_COUNT][AURA_BIRD_W*AURA_BIRD_H];
extern const uint8_t aura_bird_alpha4[AURA_BIRD_COUNT][(AURA_BIRD_W*AURA_BIRD_H+1)/2];
#endif
''')
rgb_blocks=",\n".join("{\n"+rows(rgb,lambda v:f"0x{v:04X}",16)+"\n}" for rgb,_ in encoded); a_blocks=",\n".join("{\n"+rows(a,lambda v:f"0x{v:02X}",24)+"\n}" for _,a in encoded); names=",".join(f'"{n}"' for n,_ in items)
(ROOT/"src/bird_asset.cpp").write_text(f'''#include "bird_asset.h"
#include <Arduino.h>
const char *const aura_bird_names[AURA_BIRD_COUNT]={{{names}}};
const uint16_t aura_bird_rgb565[AURA_BIRD_COUNT][AURA_BIRD_W*AURA_BIRD_H] PROGMEM={{
{rgb_blocks}
}};
const uint8_t aura_bird_alpha4[AURA_BIRD_COUNT][(AURA_BIRD_W*AURA_BIRD_H+1)/2] PROGMEM={{
{a_blocks}
}};
''')
print(f"generated {len(items)} birds, {len(items)*(W*H*2+(W*H+1)//2)} bytes")
