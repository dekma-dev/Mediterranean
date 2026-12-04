"""Read-only Blender export: preserve original sources, runtime LODs and facial anchors.
Run: blender --background --python tools/export_character_creator.py
"""
import bpy, bmesh, json, struct, hashlib
import numpy as np
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'assets/authored/character-creator-v1'
OUT=ROOT/'assets/characters/creator'
OUT.mkdir(parents=True,exist_ok=True)
KEYS=['nose_width','nose_projection','nose_bridge','nose_tip','chin_width','chin_projection','jaw_width','cheekbone_width','cheek_fullness','lip_fullness','mouth_width','upper_lip','age_young','age_old','scar_cheek','scar_brow']
SCALE=np.array([.265,.42,.26]); ORIGIN=np.array([0,1.71,.012])
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def coords(data):
    a=np.empty(len(data)*3,dtype=np.float32);data.foreach_get('co',a);return a.reshape(-1,3)
def normalize(n):return n/np.maximum(1e-12,np.linalg.norm(n,axis=-1,keepdims=True))
def normals(p,tris):
    n=np.zeros_like(p);f=np.cross(p[tris[:,1]]-p[tris[:,0]],p[tris[:,2]]-p[tris[:,0]])
    for i in range(3):np.add.at(n,tris[:,i],f)
    return normalize(n)
def obj(path):
    positions=[];colors=[];ns=[];vertices=[];indices=[];lookup={}
    for line in path.read_text().splitlines():
        a=line.split()
        if not a:continue
        if a[0]=='v':positions.append(list(map(float,a[1:4])));colors.append(list(map(float,a[4:7])))
        elif a[0]=='vn':ns.append(list(map(float,a[1:4])))
        elif a[0]=='f':
            assert len(a)==4
            for token in a[1:]:
                parts=token.split('/');key=(int(parts[0])-1,int(parts[-1])-1)
                if key not in lookup:
                    lookup[key]=len(vertices);v,n=key;vertices.append(positions[v]+ns[n]+colors[v]+[1])
                indices.append(lookup[key])
    return np.array(vertices,np.float32),np.array(indices,np.uint32)
meshes=[];delta_blocks=[];vertex_offset=0;report={'version':1,'sources':[],'meshes':[]}
for sex in ['male','female']:
    path=SOURCE/(sex+'-creator.blend');digest=sha(path)
    bpy.ops.wm.open_mainfile(filepath=str(path))
    head=bpy.data.objects['CC_'+sex+'_Head'];p=coords(head.data.shape_keys.key_blocks['Basis'].data)
    head.data.calc_loop_triangles();tris=np.array([t.vertices[:] for t in head.data.loop_triangles],np.int32)
    bvh=BVHTree.FromPolygons(p.tolist(),tris.tolist(),all_triangles=True)
    shapes=[coords(head.data.shape_keys.key_blocks[k].data)-p for k in KEYS]
    base_normals=normals(p/SCALE,tris)
    nd=[normals((p+d)/SCALE,tris)-base_normals for d in shapes]
    for suffix in ['', '-medium','-far']:
        name=('player' if sex=='male' else 'female')+'-head'+suffix
        v,ix=obj(ROOT/'assets/characters'/(name+'.obj'));native=v[:,:3]*SCALE+ORIGIN
        mapping=[];bary=[];max_distance=0
        for q in native:
            hit,_,ti,distance=bvh.find_nearest(Vector(q));ids=tris[ti];a,b,c=p[ids];ab=b-a;ac=c-a;ap=np.array(hit)-a
            aa=np.dot(ab,ab);bb=np.dot(ab,ac);cc=np.dot(ac,ac);den=max(1e-20,aa*cc-bb*bb)
            y=(cc*np.dot(ap,ab)-bb*np.dot(ap,ac))/den;z=(aa*np.dot(ap,ac)-bb*np.dot(ap,ab))/den
            weights=np.clip([1-y-z,y,z],0,1);weights/=sum(weights)
            mapping.append(ids);bary.append(weights);max_distance=max(max_distance,distance)
        mapping=np.array(mapping);bary=np.array(bary)[:,:,None]
        data=np.empty((len(v),16,6),np.float32)
        for k in range(16):
            data[:,k,:3]=np.sum(shapes[k][mapping]*bary,axis=1)/SCALE
            data[:,k,3:]=np.sum(nd[k][mapping]*bary,axis=1)
        assert np.isfinite(data).all() and np.max(np.abs(data[:,:,:3]))<.1
        v[:,9]=np.arange(vertex_offset,vertex_offset+len(v))+1;vertex_offset+=len(v)
        meshes.append((name,v,ix));delta_blocks.append(data.astype('<f2').tobytes())
        report['meshes'].append(dict(name=name,vertices=len(v),triangles=len(ix)//3,max_projection_distance=float(max_distance)))
        print('Exported',name,len(v),flush=True)
    for style in range(5):
        hair=next((o for o in bpy.data.objects if o.name.startswith('CC_'+sex+'_Hair_'+str(style)+'_')),None)
        brow=bpy.data.objects['CC_'+sex+'_Eyebrows']
        for lod in range(2):
            verts=[];indices=[]
            for original in ([hair] if style<4 else [brow]):
                mesh=original.data.copy()
                # HairSocket coordinates are native Y-up, brows are already head-native.
                if original==hair:
                    for v in mesh.vertices:v.co.y+=1.79
                o=bpy.data.objects.new('RuntimeOnly',mesh);bpy.context.scene.collection.objects.link(o)
                if lod:
                    mesh.calc_loop_triangles();mod=o.modifiers.new('Runtime LOD','DECIMATE');mod.ratio=min(1,5000/max(1,len(mesh.loop_triangles)));mod.use_collapse_triangulate=True
                    bpy.context.view_layer.update();mesh=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
                mesh.calc_loop_triangles();uv=mesh.uv_layers.get('HairUV');lookup={};back_lookup={}
                for tri in mesh.loop_triangles:
                    flag=1.0 if original==hair and tri.material_index==0 else .9 if original==hair and tri.material_index==2 else 0.0
                    ids=[]
                    for vi,li in zip(tri.vertices,tri.loops):
                        t=tuple(uv.data[li].uv) if uv else (0.,0.)
                        key=(vi,t,flag)
                        if key not in lookup:
                            lookup[key]=len(verts);q=mesh.vertices[vi]
                            pos=(np.array(q.co)-ORIGIN)/SCALE;n=normalize(np.array(q.normal)*SCALE)
                            verts.append([*pos,*n,t[0],t[1],flag,1])
                        ids.append(lookup[key])
                    a,b,c=[np.array(verts[i][:3]) for i in ids];fn=np.cross(b-a,c-a)
                    if np.dot(fn,fn)<1e-16:continue
                    if np.dot(fn,sum((np.array(verts[i][3:6]) for i in ids),np.zeros(3)))<0:ids.reverse()
                    indices.extend(ids)
                    # Cards need backs, with the same root-to-tip UV, in both render passes.
                    if flag==0:
                        backs=[]
                        for i in reversed(ids):
                            if i not in back_lookup:
                                q=verts[i].copy();q[3:6]=[-x for x in q[3:6]];back_lookup[i]=len(verts);verts.append(q)
                            backs.append(back_lookup[i])
                        indices.extend(backs)
                bpy.data.objects.remove(o,do_unlink=True)
            name=f'{sex}-hair-{style}-{lod}'
            v=np.array(verts,np.float32);ix=np.array(indices,np.uint32);meshes.append((name,v,ix))
            report['meshes'].append(dict(name=name,vertices=len(v),triangles=len(ix)//3))
            print('Exported',name,len(v),flush=True)
    assert sha(path)==digest
    report['sources'].append(dict(file=path.name,sha256=digest))
# Fixed order: male heads/hair, then female heads/hair. 26 meshes, 16 packed half6 deltas per head vertex.
data=bytearray(struct.pack('<4I',0x31524343,1,len(meshes),vertex_offset))
for name,v,ix in meshes:
    data+=struct.pack('<2I',len(v),len(ix));data+=v.astype('<f4').tobytes();data+=ix.astype('<u4').tobytes()
data+=b''.join(delta_blocks)
(OUT/'creator.meshes').write_bytes(data)
report['bytes']=len(data);report['morph_bytes']=vertex_offset*16*12;report['sha256']=sha(OUT/'creator.meshes')
(OUT/'export.json').write_text(json.dumps(report,indent=2)+'\n')
print('DONE',len(data),'bytes; authoring files unchanged',flush=True)
