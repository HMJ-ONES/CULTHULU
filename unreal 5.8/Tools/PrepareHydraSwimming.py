"""Light local-only Fishman skin/strokes. Standard-license art stays excluded.
Preserve materials/UVs and discard only unreferenced vertices; no remeshing.
Anatomical region weights are provisional and deliberately low amplitude.
"""
from pathlib import Path
import sys,json,struct,copy,hashlib,math
P=Path(__file__).resolve().parents[1];W=P/'Saved/HydraSwimming20261203'
sys.path.insert(0,str(P/'Saved/LeviathanCombat20261203/AuthoringDeps'))
import numpy as np


def main():
    source=P/'Saved/LeviathanCombat20261203/Prepared/MotherHydraFishman.glb';raw=source.read_bytes();n=struct.unpack_from('<I',raw,12)[0]
    original=json.loads(raw[20:20+n]);binary=raw[28+n:];g=copy.deepcopy(original);blob=bytearray(binary[:g['buffers'][0]['byteLength']])
    def read(i):
        a=original['accessors'][i];v=original['bufferViews'][a['bufferView']];dt=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2'}[a['componentType']]);width={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']]
        return np.ndarray((a['count'],width),dtype=dt,buffer=binary,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',dt.itemsize*width),dt.itemsize)).copy()
    def acc(a,kind,component=5126):
        while len(blob)%4:blob.append(0)
        v=len(g['bufferViews']);g['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=a.nbytes));blob.extend(np.ascontiguousarray(a).tobytes())
        i=len(g['accessors']);entry=dict(bufferView=v,componentType=component,count=len(a),type=kind)
        if kind!='MAT4':entry.update(min=a.min(0).tolist(),max=a.max(0).tolist())
        g['accessors'].append(entry);return i
    bones=[]
    def bone(name,pivot,parent,group):
        index=len(bones);bones.append(dict(name=name,pivot=np.array(pivot,dtype=float),parent=parent,group=group));return index
    root=bone('hydra_root',[0,0,0],None,'root');pelvis=bone('hydra_pelvis',[4,70,0],root,'body');spine=bone('hydra_spine',[0,106,0],pelvis,'body');chest=bone('hydra_chest',[-6,140,0],spine,'body');head=bone('hydra_head',[-13,170,0],chest,'head')
    parent=pelvis
    for i in range(5):parent=bone(f'hydra_tail_{i}',[24+i*24,65-i*3,0],parent,'tail')
    for side in [-1,1]:
        arm=bone(f'hydra_arm_{side}',[-8,133,side*23],chest,'arm');elbow=bone(f'hydra_forearm_{side}',[-23,112,side*34],arm,'arm');bone(f'hydra_hand_{side}',[-40,96,side*36],elbow,'arm')
        thigh=bone(f'hydra_thigh_{side}',[4,69,side*13],pelvis,'leg');knee=bone(f'hydra_shin_{side}',[-5,35,side*18],thigh,'leg');bone(f'hydra_foot_{side}',[-14,0,side*19],knee,'leg')
        feeler=bone(f'hydra_feeler_{side}',[-23,153,side*14],head,'feeler');bone(f'hydra_feeler_tip_{side}',[-35,140,side*20],feeler,'feeler')
    vertices_before=0;vertices_after=0;triangles=0;primitives=[];max_error=0
    for pr in original['meshes'][0]['primitives']:
        faces=read(pr['indices']).reshape(-1,3);used,indices=np.unique(faces,return_inverse=True);attrs={key:read(i)[used]for key,i in pr['attributes'].items()};points=attrs['POSITION'];vertices_before+=original['accessors'][pr['attributes']['POSITION']]['count'];vertices_after+=len(points);triangles+=len(faces)
        distances=[]
        for i,b in enumerate(bones):
            if i==0:distances.append(np.full(len(points),1e12));continue
            a=b['pivot'];parent=bones[b['parent']]['pivot'];d=a-parent;t=np.clip(((points-parent)@d)/max(float(d@d),1e-8),0,1);near=parent+t[:,None]*d
            distance=np.linalg.norm(points-near,axis=1)+3
            if b['group']=='tail':distance+=np.maximum(0,25-points[:,0])*8+np.maximum(0,points[:,1]-95)*5
            elif b['group']=='arm':distance+=np.maximum(0,18-np.abs(points[:,2]))*4+np.maximum(0,95-points[:,1])*5
            elif b['group']=='leg':distance+=np.maximum(0,points[:,1]-86)*5+np.maximum(0,points[:,0]-28)*5
            elif b['group']=='feeler':distance+=np.maximum(0,points[:,0]+17)*5+np.maximum(0,120-points[:,1])*5
            distances.append(distance)
        distance=np.column_stack(distances);dense=distance**-4;dense/=dense.sum(1)[:,None]
        # Smooth on welded surface adjacency, so a nearest-bone boundary cannot
        # produce a sharp skin crease. Original positions/normals/UVs stay exact.
        _,weld=np.unique(np.round(points,5),axis=0,return_inverse=True);count=int(weld.max())+1
        pooled=np.zeros((count,len(bones)));np.add.at(pooled,weld,dense);pooled/=np.bincount(weld)[:,None]
        wf=weld[indices.reshape(-1,3)];edges=np.concatenate([wf[:,[0,1]],wf[:,[1,2]],wf[:,[2,0]]]);edges=np.unique(np.sort(edges,axis=1),axis=0);edges=np.concatenate([edges,edges[:,::-1]])
        degree=np.maximum(np.bincount(edges[:,0],minlength=count),1)
        for _ in range(6):
            neighbors=np.zeros_like(pooled);np.add.at(neighbors,edges[:,0],pooled[edges[:,1]]);pooled=.65*pooled+.35*neighbors/degree[:,None]
        dense=pooled[weld];joints=np.argsort(dense,axis=1)[:,-4:];weights=np.take_along_axis(dense,joints,axis=1);weights/=weights.sum(1)[:,None];max_error=max(max_error,float(np.abs(weights.astype('<f4').sum(1)-1).max()))
        unchanged=len(used)==original['accessors'][pr['attributes']['POSITION']]['count']
        attributes=dict(pr['attributes']) if unchanged else {key:acc(value.astype('<f4'),{'POSITION':'VEC3','NORMAL':'VEC3','TEXCOORD_0':'VEC2'}[key])for key,value in attrs.items()}
        attributes.update(JOINTS_0=acc(joints.astype('<u2'),'VEC4',5123),WEIGHTS_0=acc(weights.astype('<f4'),'VEC4'))
        primitives.append(dict(attributes=attributes,indices=pr['indices'] if unchanged else acc(indices.astype('<u4').reshape(-1,1),'SCALAR',5125),material=pr['material']))
    nodes=[dict(name='HydraSwimming',children=[1,2]),dict(name='HydraBody',mesh=0,skin=0)]
    for b in bones:
        pivot=b['pivot'] if b['parent']is None else b['pivot']-bones[b['parent']]['pivot'];nodes.append(dict(name=b['name'],translation=pivot.tolist()))
    for i,b in enumerate(bones):
        if b['parent']is not None:nodes[b['parent']+2].setdefault('children',[]).append(i+2)
    inverse=np.tile(np.eye(4),(len(bones),1,1))
    for i,b in enumerate(bones):inverse[i,:3,3]=-b['pivot']
    g['nodes']=nodes;g['meshes']=[dict(name='HydraSwimming',primitives=primitives)];g['skins']=[dict(name='HydraSwimmingRig',skeleton=2,joints=list(range(2,len(bones)+2)),inverseBindMatrices=acc(inverse.astype('<f4').transpose(0,2,1).reshape(-1,16),'MAT4'))];g['scenes']=[dict(nodes=[0])];g['scene']=0;g['animations']=[]
    for role,duration,cycles,strength in [('idle',4.,1,.35),('walk',2.4,2,.75),('run',1.8,3,1.),('jump',1.2,1,.8)]:
        times=np.linspace(0,duration,int(duration*30)+1,dtype='<f4');ti=acc(times[:,None],'SCALAR');anim=dict(name='Hydra_'+role,samplers=[],channels=[])
        for i,b in enumerate(bones):
            if i==0:continue
            group=b['group'];name=b['name'];side=-1 if '_-1'in name else 1;axis=1 if group in ['tail','feeler']else 0
            amplitude={'body':1.4,'head':1.,'tail':3.5,'arm':4.5,'leg':5.,'feeler':3.}[group]*strength
            if role=='jump' and group=='leg':amplitude=7.
            phase=i*.45 if group in ['tail','feeler']else side*math.pi/2
            quats=[]
            for t in times:
                angle=math.radians(amplitude)*math.sin(float(t/duration)*math.tau*cycles+phase);q=[0,0,0,math.cos(angle/2)];q[axis]=math.sin(angle/2);quats.append(q)
            sampler=len(anim['samplers']);anim['samplers'].append(dict(input=ti,output=acc(np.array(quats,dtype='<f4'),'VEC4'),interpolation='LINEAR'));anim['channels'].append(dict(sampler=sampler,target=dict(node=i+2,path='rotation')))
        g['animations'].append(anim)
    g['buffers']=[dict(byteLength=len(blob))];g['asset']['extras']['modifications']='Local-only derivative: compact referenced vertices; provisional 26-bone region-weighted rig and low-amplitude idle/walk/run/jump swimming strokes. Original textures/UVs retained.'
    js=json.dumps(g,separators=(',',':')).encode();js+=b' '*((-len(js))%4);blob+=b'\0'*((-len(blob))%4)
    out=W/'HydraSwimming.glb';out.write_bytes(struct.pack('<III',0x46546c67,2,28+len(js)+len(blob))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(blob),0x004e4942)+blob)
    report=dict(source=str(source),source_sha256=hashlib.sha256(raw).hexdigest(),prepared=str(out),prepared_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),vertices_before=vertices_before,vertices_after=vertices_after,triangles=triangles,bones=len(bones),clips=[a['name']for a in g['animations']],weight_sum_error=max_error,limits='Region-based provisional anatomy; no game or rendered-motion validation. Standard-license local art, not standalone GitHub distribution.')
    (W/'preparation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
