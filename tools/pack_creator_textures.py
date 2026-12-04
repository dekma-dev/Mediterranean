"""Pack supplied authoring maps into two bounded runtime atlases; never edit sources."""
from pathlib import Path
import hashlib,json
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'assets/authored/character-creator-v1/textures';OUT=ROOT/'assets/characters/creator'
color=Image.new('RGBA',(2048,1024),(0,0,0,0));normal=Image.new('RGBA',(2048,1024),(128,128,255,128))
def read(name):return Image.open(SRC/(name+'.png')).convert('RGBA')
def place(image,atlas,rect):
    x,y,w,h=rect
    # Two duplicated edge pixels keep neighboring atlas regions out of bilinear footprints.
    inner=image.resize((w-4,h-4),Image.Resampling.LANCZOS)
    atlas.paste(inner,(x+2,y+2));atlas.paste(inner.crop((0,0,1,h-4)).resize((2,h-4)),(x,y+2))
    atlas.paste(inner.crop((w-5,0,w-4,h-4)).resize((2,h-4)),(x+w-2,y+2))
    atlas.paste(atlas.crop((x,y+2,x+w,y+3)).resize((w,2)),(x,y))
    atlas.paste(atlas.crop((x,y+h-3,x+w,y+h-2)).resize((w,2)),(x,y+h-2))
regions=[]
def maps(name,rect,rough=None,mask=None,gray=False):
    c=read(name+('_gray' if gray else '_color'));n=read(name+'_normal_gl')
    if mask:c.putalpha(read(name+'_'+mask).getchannel('R'))
    n.putalpha(read(name+'_roughness').getchannel('R') if rough else Image.new('L',n.size,128))
    place(c,color,rect);place(n,normal,rect);regions.append(dict(name=name,rect=rect))
maps('age_old',(0,0,1024,1024),True)
for i,name in enumerate(['healed_cut','stitched','branched','burn_patch']):maps('scar_'+name,(1024+i*256,0,256,512),True,'mask')
for i,name in enumerate(['radial','crypts','rings']):maps('iris_'+name,(1024+i*256,512,256,256),mask='mask',gray=True)
h=read('hair_strands_rgba');n=read('hair_normal_gl');n.putalpha(read('hair_roughness').getchannel('R'))
place(h,color,(1024,768,1024,256));place(n,normal,(1024,768,1024,256))
# Young inverse wrinkle relief is a separate layer, derived from the authored height.
young=read('age_young_height');a=np.asarray(young.getchannel('R'),dtype=np.float32)/255
dy,dx=np.gradient(a);v=np.stack((-dx*32,dy*32,np.ones_like(a)),axis=2);v/=np.linalg.norm(v,axis=2,keepdims=True)
n=Image.fromarray(np.uint8(np.clip(v*.5+.5,0,1)*255),'RGB').convert('RGBA')
place(young,color,(1792,512,256,256));place(n,normal,(1792,512,256,256))
OUT.mkdir(parents=True,exist_ok=True);color.save(OUT/'color.png');normal.save(OUT/'normal.png')
(OUT/'textures.json').write_text(json.dumps(dict(size=[2048,1024],gpu_bytes_with_mips=22369624,regions=regions,
  note='Height maps remain authoring displacement references; their supplied normal maps are used in runtime shading. Young height is converted to a normal layer.',
  sources={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(SRC.glob('*.png'))}),indent=2)+'\n')
