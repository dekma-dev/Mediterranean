"""Blender background export for the authored Portraits II archive.
Run against an existing native archive, or via export_character_creator.py.
Only reads the user's Blender scenes. No Blender file is saved or evaluated.
"""
import hashlib
import json
from pathlib import Path
import struct

import bpy
from mathutils.bvhtree import BVHTree
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT/'assets/authored/character-creator-v2'
OUT = ROOT/'assets/characters/creator'
MANIFEST = json.loads((SOURCE/'manifest.json').read_text('utf-8'))
SCALE = np.array([.265,.42,.26])
ORIGIN = np.array([0,1.71,.012])
KEYS = MANIFEST['characters'][0]['morphs']
assert len(KEYS)==41 and KEYS[16]=='portrait_planes' and KEYS[36]=='heritage_1'

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def unit(x):
    return x/np.maximum(1e-15,np.linalg.norm(x,axis=-1,keepdims=True))

def read(data,field='co',size=3,dtype=np.float32):
    a=np.empty((len(data),size),dtype)
    data.foreach_get(field,a.ravel())
    return a

def normals(points,tri):
    n=np.zeros_like(points)
    f=np.cross(points[tri[:,1]]-points[tri[:,0]],points[tri[:,2]]-points[tri[:,0]])
    for i in range(3):np.add.at(n,tri[:,i],f)
    return unit(n)

def project(native,base,tri):
    bvh=BVHTree.FromPolygons(base.tolist(),tri.tolist(),all_triangles=True)
    hits=[bvh.find_nearest(q) for q in native]
    ix=tri[[h[2] for h in hits]]
    a,b,c=base[ix].transpose(1,0,2).astype(float)
    ab,ac,ap=b-a,c-a,np.array([h[0] for h in hits])-a
    dot=lambda a,b:np.sum(a*b,axis=1)
    aa,bb,cc=dot(ab,ab),dot(ab,ac),dot(ac,ac)
    den=np.maximum(1e-20,aa*cc-bb*bb)
    u=(cc*dot(ap,ab)-bb*dot(ap,ac))/den
    v=(aa*dot(ap,ac)-bb*dot(ap,ab))/den
    w=np.clip(np.stack([1-u-v,u,v],1),0,1)
    print('Projection mm',max(h[3] for h in hits)*1000,flush=True)
    return ix,(w/w.sum(axis=1,keepdims=True))[:,:,None]

def surface(v,ix,two=False):
    v=v.astype('<f4')
    p,n=v[:,:3],v[:,3:6]
    ix=ix.reshape(-1,3).astype('<u4')
    a,b,c=p[ix].transpose(1,0,2)
    cross=np.cross(b-a,c-a)
    sign=(cross*n[ix].sum(axis=1)).sum(axis=1)
    ix[sign<0]=ix[sign<0,::-1]
    ix=ix[((cross*cross).sum(axis=1)>2e-16) & (abs(sign)>1e-11)]
    assert np.isfinite(v).all() and np.linalg.norm(n,axis=1).min()>.99 and len(ix)>0
    if two:
        back=v.copy()
        back[:,3:6]*=-1
        ix=np.concatenate([ix,ix[:,::-1]+len(v)])
        v=np.concatenate([v,back])
    return v,ix

def ribbons(left,right,n,seed,roots):
    count,m=left.shape[:2]
    p=np.stack([left,right],axis=2)
    u=(np.arange(count)%8)[:,None,None]
    # Stay within one complete strip of the existing strand atlas.
    tex=np.empty((count,m,2,4))
    tex[:,:,:,0]=(u+[.016,.984])/8
    tex[:,:,:,1]=np.linspace(.999,.002,m)[None,:,None]
    tex[:,:,:,2]=seed
    tex[:,:,:,3]=roots[:,None,None]
    v=np.concatenate([(p-ORIGIN)/SCALE,unit(n*SCALE)[:,:,None,:].repeat(2,axis=2),tex],axis=3)
    ix=np.arange(count*m*2).reshape(count,m,2)[:,:-1,0].reshape(-1,1)
    return surface(v.reshape(-1,10),ix+np.array([0,1,2,2,1,3]),True)

def locks(prefix,k,female):
    parts={o.name.split('_')[-1]:o.data for o in bpy.data.objects if o.name.startswith(prefix+'Hair_'+str(k)+'_')}
    mesh=parts['Base']
    mesh.calc_loop_triangles()
    p=read(mesh.vertices)+[0,1.79,0]
    n=read(mesh.vertices,'normal')
    uv=np.stack([np.arctan2(p[:,0],p[:,2])/(2*np.pi)+.5,p[:,1]*5-8.5],axis=1)
    cap=np.column_stack([(p-ORIGIN)/SCALE,unit(n*SCALE),uv,np.ones((len(p),2))])
    sheets=read(parts['Sheets'].vertices).reshape(2320 if female else 2150,-1,3,3)+[0,1.79,0]
    for lod in range(2):
        if lod:
            # The cap consists of 224 meridians with 45 samples each.
            assert len(p)==224*45+1
            meridian=np.arange(224*45).reshape(224,45)[::4,::2]
            a,b=meridian[:,:-1],np.roll(meridian,-1,axis=0)[:,:-1]
            tri=np.stack([a,b,a+2,b,b+2,a+2],axis=2).reshape(-1,3)
            end=meridian[:,-1]
            tri=np.vstack([tri,np.column_stack([end,np.roll(end,-1),np.full(len(end),len(p)-1)])])
            take,inv=np.unique(tri.ravel(),return_inverse=True)
            body,ix=surface(cap[take],inv)
        else:
            body,ix=surface(cap,read(mesh.loop_triangles,'vertices',3,np.int32))
        locks=sheets[::4 if lod else 1,np.linspace(0,sheets.shape[1]-1,5 if lod else 9).round().astype(int)]
        mid=locks[:,:,1]
        width=(locks[:,:,2]-locks[:,:,0])*(.99 if lod else .65)
        norm=unit(np.cross(width,np.gradient(mid,axis=1)))
        strand,tri=ribbons(mid-width,mid+width,norm,0,np.ones(len(mid)))
        yield np.vstack([body,strand]),np.vstack([ix,tri+len(body)])

def facial(prefix,part,style,number,count):
    groom=next(o.data for o in bpy.data.objects if o.name.startswith(prefix+part+'_'+str(style)+'_'))
    def attr(key,dtype=np.float32):
        return read(groom.attributes[key].data,'value',1,dtype).ravel()
    indices=np.linspace(0,len(groom.curves)-1,count,dtype=np.int32)
    ids=np.stack([attr('tri'+str(i),np.int32)[indices] for i in range(3)],axis=1)
    bary=np.stack([attr('weight'+str(i))[indices] for i in range(3)],axis=1)
    assert np.max(abs(bary.sum(1)-1))<.0001
    guides=read(groom.attributes['position'].data,'vector').reshape(len(groom.curves),-1,3)[indices]
    width={'Brow':.00083,'Moustache':.00145,'Beard':.00192}[part]
    if part=='Beard' and style==1:width=.00096
    out=[]
    for lod in range(2):
        step=3 if lod else 1
        g=guides[::step,np.linspace(0,guides.shape[1]-1,3 if lod else 5).round().astype(int)].astype(float)
        radial=unit(g-[0,1.74,-.035])
        tangent=unit(np.gradient(g,axis=1))
        side=unit(np.cross(tangent,radial))
        edge=side*width*(1.45 if lod else 1)*np.linspace(1,.25,g.shape[1])[None,:,None]
        mid=g+radial*.00055
        out.append(ribbons(mid-edge,mid+edge,radial,.35,number+np.arange(count)[::step]+1))
    return ids,bary[:,:,None],out

def convert(old=None,report=None):
    if old is None:
        old=(OUT/'creator.meshes').read_bytes()
        report=json.loads((OUT/'export.json').read_text('utf-8'))
        assert hashlib.sha256(old).hexdigest()==report['sha256']
    expression=next(m for m in MANIFEST['maps'] if m['path']=='textures/II_expression.png')
    assert sha(SOURCE/expression['path'])==expression['sha256']
    magic,version,_,heads=struct.unpack_from('<4I',old)
    assert magic==0x31524343 and version in (1,2)
    offset=16 if version==1 else 20
    native=[]
    for i in range(26):
        nv,ni=struct.unpack_from('<II',old,offset);offset+=8
        v=np.frombuffer(old,'<f4',count=10*nv,offset=offset).reshape(nv,10)
        offset+=40*nv
        ix=np.frombuffer(old,'<u4',count=ni,offset=offset).reshape(-1,3);offset+=4*ni
        native.append((v,ix))
    extra=[None]*30
    rows=heads
    blocks=[]
    anchors=[]
    assert heads==sum(len(native[index][0]) for index in (0,1,2,13,14,15))
    for i,c in enumerate(MANIFEST['characters']):
        sex=c['character']
        path=SOURCE/c['file']
        assert c['morphs']==KEYS and c['source_sha256']==report['sources'][i]['sha256'] and sha(path)==c['sha256']
        print('Reading',sex,flush=True)
        bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
        prefix='CC_'+sex+'_'
        mesh=bpy.data.objects[prefix+'Head'].data
        keys=mesh.shape_keys.key_blocks
        base=read(keys['Basis'].data)
        mesh.calc_loop_triangles()
        tri=read(mesh.loop_triangles,'vertices',3,np.int32)
        target=np.concatenate([v for v,_ in native[i*13:i*13+3]])
        ids,bary=project(target[:,:3]*SCALE+ORIGIN,base,tri)
        base_n=normals(base/SCALE,tri)
        for k in range(2):
            pos=i*4+k*2
            extra[pos:pos+2]=list(locks(prefix,k+4,i==1))
        categories=[('Brow',j,8+i*6+j*2,410) for j in range(3)]
        if not i:
            categories.extend([('Beard',j,18+j*2,1800) for j in range(1,4)])
            categories.extend([('Moustache',j,24+j*2,660) for j in range(1,3)])
        bindings=[]
        for part,style,pos,count in categories:
            ix,w,models=facial(prefix,part,style,rows,count)
            extra[pos:pos+2]=models
            rows+=count
            bindings.append((ix,w))
        root_ix=np.concatenate([x for x,_ in bindings])
        root_w=np.concatenate([w for _,w in bindings])
        data=np.zeros((len(ids),41,6),np.float32)
        roots=np.zeros((len(root_ix),41,6),np.float32)
        for k,name in enumerate(KEYS):
            q=read(keys[name].data)
            delta=(q-base)/SCALE
            data[:,k,:3]=np.sum(delta[ids]*bary,axis=1)
            data[:,k,3:]=np.sum((normals(q/SCALE,tri)-base_n)[ids]*bary,axis=1)
            roots[:,k,:3]=np.sum(delta[root_ix]*root_w,axis=1)
        blocks.append(data)
        anchors.append(roots)
        assert sha(path)==c['sha256']
        print('Projected',sex,len(ids),len(roots),flush=True)
    data=np.concatenate(blocks+anchors)
    assert rows==len(data) and np.isfinite(data).all() and abs(data[:,:,:3]).max()<.12
    # One uint3 header per vertex/follicle, followed by only active half6 deltas.
    # Drop sub-micron and sub-normal noise outside the authored region.
    active=(abs(data[:,:,:3]).max(2)>1e-6)|(abs(data[:,:,3:]).max(2)>.00012)
    mask=np.zeros((rows,3),'<u4')
    mask[:,0]=rows+np.cumsum(active.sum(1))-active.sum(1)
    for k in range(41):mask[:,1+k//32]|=active[:,k].astype('<u4')<<(k%32)
    deltas=mask.tobytes()+data[active].astype('<f2').tobytes()
    print('Sparse size',len(deltas),'bytes',flush=True)
    result=bytearray(struct.pack('<5I',magic,2,56,heads,rows))
    report['meshes']=report['meshes'][:26]
    for i,(v,ix) in enumerate(native+extra):
        assert len(v)<250000 and ix.size<600000 and ix.max()<len(v)
        result+=struct.pack('<2I',len(v),ix.size)+v.astype('<f4').tobytes()+ix.astype('<u4').tobytes()
        if i>=26:
            report['meshes'].append(dict(name='portrait-'+str(i),vertices=len(v),triangles=len(ix),
                min_y_m=float(v[:,1].min()*.42)))
    result+=deltas
    assert len(result)<112*1024*1024
    report.update(version=2,bytes=len(result),morph_bytes=len(deltas),sha256=hashlib.sha256(result).hexdigest(),
                  keys=KEYS,rows=rows,portraits=[{'file':c['file'],'sha256':c['sha256']} for c in MANIFEST['characters']])
    # A full rebuild and a portrait-only refresh share the same generated table.
    import runpy
    runpy.run_path(str(ROOT/'tools/export_looks.py'))['generate']()
    tmp=OUT/'creator.meshes.tmp'
    tmp.write_bytes(result)
    tmp.replace(OUT/'creator.meshes')
    (OUT/'export.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print('Portrait archive',len(result),flush=True)

if __name__=='__main__':
    convert()
