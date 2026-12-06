"""Preserve user downloads; create a reduced, weighted GLB and edit-ready clips.
No Blender/Unreal launch. Dependencies live only in this checkpoint's Saved.
Jaw-region weights are provisional until a human checks the supplied anatomy.
"""
from pathlib import Path
import sys,json,struct,copy,hashlib,math
PROJECT=Path(__file__).resolve().parents[1]
WORK=PROJECT/'Saved/LeviathanCombat20261203'
sys.path.insert(0,str(WORK/'AuthoringDeps'))
import numpy as np
import fast_simplification as fs


def main():
    source=Path.home()/'Downloads/abyssal-leviathan-stl-eldritch-deep-sea/source/2356.glb'
    shell=Path.home()/'Downloads/shell_fossil.glb'
    raw=source.read_bytes();n=struct.unpack_from('<I',raw,12)[0]
    original=json.loads(raw[20:20+n]);binary=raw[28+n:]
    primitive=original['meshes'][0]['primitives'][0]
    def array(index):
        a=original['accessors'][index];v=original['bufferViews'][a['bufferView']]
        dtype={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]
        width={'VEC2':2,'VEC3':3,'VEC4':4,'SCALAR':1}[a['type']]
        return np.ndarray((a['count'],width),dtype=dtype,buffer=binary,
                          offset=v.get('byteOffset',0)+a.get('byteOffset',0),
                          strides=(v.get('byteStride',np.dtype(dtype).itemsize*width),np.dtype(dtype).itemsize)).copy()
    points=array(primitive['attributes']['POSITION']);normals=array(primitive['attributes']['NORMAL']);uv=array(primitive['attributes']['TEXCOORD_0'])
    faces=array(primitive['indices']).reshape(-1,3)
    reduced,triangles,collapses=fs.simplify(points,faces,target_count=30000,agg=7,return_collapses=True,preserve_border=False)
    reduced,triangles,mapping=fs.replay_simplification(points,faces,collapses)
    assert len(triangles)<=65000,'Do not silently ship a heavy animated weapon'
    # Copy UV/normal attributes from the closest original vertex in each collapse
    # cluster. Original downloads remain untouched; transferred UV seams need
    # later visual inspection on this very dense disconnected sculpt.
    error=np.square(points-reduced[mapping]).sum(axis=1)
    order=np.lexsort((error,mapping));unique,first=np.unique(mapping[order],return_index=True)
    nearest=np.zeros(len(reduced),dtype=int);nearest[unique]=order[first]
    normal=normals[nearest];tex=uv[nearest]
    lo,hi=points.min(axis=0),points.max(axis=0);length=hi[1]-lo[1];middle=(lo+hi)/2
    rest=np.column_stack(((reduced[:,1]-lo[1])/length,-(reduced[:,0]-middle[0])/length*.35,(reduced[:,2]-middle[2])/length*.35)).astype('<f4')
    normal=normal[:,[1,0,2]].astype('<f4');normal[:,1]*=-1;normal[:,1:]/=.35;normal/=np.maximum(np.linalg.norm(normal,axis=1)[:,None],1e-8)
    t=np.clip(rest[:,0]*15,0,15);lower=np.floor(t).astype(int);upper=np.minimum(lower+1,15)
    weights=np.zeros((len(rest),4),dtype='<f4');joints=np.zeros((len(rest),4),dtype='<u2')
    weights[:,0]=1-(t-lower);weights[:,1]=t-lower;joints[:,0]=lower;joints[:,1]=upper
    jaw=np.clip((rest[:,0]-.77)/.15,0,.85)*np.clip((-rest[:,2]-.005)/.04,0,1)
    weights[:,:2]*=(1-jaw[:,None]);weights[:,2]=jaw;joints[:,2]=16
    g=copy.deepcopy(original);g['bufferViews']=[];g['accessors']=[];blob=bytearray()
    def view(data):
        while len(blob)%4:blob.append(0)
        i=len(g['bufferViews']);g['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(data)));blob.extend(data);return i
    def accessor(a,kind,component=5126):
        a=np.ascontiguousarray(a);i=len(g['accessors']);entry=dict(bufferView=view(a.tobytes()),componentType=component,count=len(a),type=kind)
        if kind!='MAT4':entry.update(min=np.asarray(a).reshape(len(a),-1).min(axis=0).tolist(),max=np.asarray(a).reshape(len(a),-1).max(axis=0).tolist())
        g['accessors'].append(entry);return i
    for image in g.get('images',[]):
        old=original['bufferViews'][image['bufferView']];start=old.get('byteOffset',0)
        image['bufferView']=view(binary[start:start+old['byteLength']])
    attrs=dict(POSITION=accessor(rest,'VEC3'),NORMAL=accessor(normal,'VEC3'),TEXCOORD_0=accessor(tex.astype('<f4'),'VEC2'),
               JOINTS_0=accessor(joints,'VEC4',5123),WEIGHTS_0=accessor(weights,'VEC4'))
    g['meshes']=[dict(name='SK_LeviathanWhip',primitives=[dict(attributes=attrs,indices=accessor(triangles.astype('<u4').reshape(-1,1),'SCALAR',5125),material=primitive.get('material',0))])]
    nodes=[dict(name='LeviathanRig',children=[1,2]),dict(name='WhipBody',mesh=0,skin=0)]
    for i in range(16):
        node=dict(name=f'leviathan_{i:02d}',translation=[0 if i==0 else 1/15,0,0])
        if i<15:node['children']=[i+3]
        else:node['children']=[18]
        nodes.append(node)
    nodes.append(dict(name='leviathan_jaw',translation=[-.1,0,0]))
    g['nodes']=nodes;g['scenes']=[dict(nodes=[0])];g['scene']=0
    inverse=np.tile(np.eye(4,dtype='<f4'),(17,1,1))
    for i in range(17):inverse[i,3,0]=-(i/15 if i<16 else .9)
    g['skins']=[dict(name='LeviathanSpineJaw',joints=list(range(2,19)),skeleton=2,inverseBindMatrices=accessor(inverse.reshape(-1,16),'MAT4'))]
    g['animations']=[]
    for name,duration,amplitude in [('idle',2.8,2),('whip_crack',.62,18),('swing_left',1.18,10),('swing_right',1.18,-10)]:
        times=np.linspace(0,duration,13,dtype='<f4');time_index=accessor(times.reshape(-1,1),'SCALAR');animation=dict(name=name,samplers=[],channels=[])
        for bone in range(17):
            quats=[]
            for time in times:
                phase=float(time/duration);angle=math.radians(amplitude)*math.sin(phase*2*math.pi-bone*.17)*(bone/16)**.7
                if bone==16:angle=math.radians(-24)*math.sin(math.pi*phase)**2
                quats.append([0,math.sin(angle/2) if bone==16 else 0,0 if bone==16 else math.sin(angle/2),math.cos(angle/2)])
            sampler=len(animation['samplers']);animation['samplers'].append(dict(input=time_index,output=accessor(np.array(quats,dtype='<f4'),'VEC4'),interpolation='LINEAR'))
            animation['channels'].append(dict(sampler=sampler,target=dict(node=bone+2,path='rotation')))
        g['animations'].append(animation)
    g['asset']['extras']=dict(author='3D Goat',title='Abyssal Leviathan STL | Eldritch Deep-Sea',source='https://skfb.ly/pKtvW',license='CC-BY-4.0; supplied by Henrique',modifications='reduction, attribute transfer, provisional17-bone spine/jaw rig and four original motion studies')
    g['buffers']=[dict(byteLength=len(blob))]
    js=json.dumps(g,separators=(',',':')).encode();js+=b' '*((-len(js))%4);blob+=b'\0'*((-len(blob))%4)
    out=WORK/'Prepared/LeviathanWhip.glb';out.parent.mkdir(exist_ok=True)
    out.write_bytes(struct.pack('<III',0x46546c67,2,28+len(js)+len(blob))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(blob),0x004e4942)+blob)
    report=dict(source=str(source),source_sha256=hashlib.sha256(raw).hexdigest(),original_triangles=len(faces),prepared_triangles=len(triangles),prepared_vertices=len(rest),bones=17,
                clips=[a['name'] for a in g['animations']],prepared_bytes=out.stat().st_size,shell_source=str(shell),shell_sha256=hashlib.sha256(shell.read_bytes()).hexdigest(),
                limits='Seam-preserving reduction could not meet budget; UV/normal attributes transferred by collapse clusters. No render or anatomical jaw validation; clips not claimed visually finished.')
    (WORK/'preparation.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))


if __name__=='__main__':main()
