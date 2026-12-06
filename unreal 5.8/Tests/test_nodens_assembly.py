"""Cheap GLB/provenance/skin checks; optional offline geometry review image.

No engine, downloads or file writes unless --preview is explicitly passed.
"""
from pathlib import Path
import hashlib,io,json,struct,sys,math
P=Path(__file__).resolve().parents[1];W=P/'Saved/NodensAssembly20261203'
sys.path.insert(0,str(P/'Saved/LeviathanCombat20261203/AuthoringDeps'))
sys.path.insert(0,str(P/'Tools'))
import numpy as np
from PrepareNodensAssembly import matrix


class Glb:
    def __init__(self,path):
        self.raw=Path(path).read_bytes();n=struct.unpack_from('<I',self.raw,12)[0]
        self.g=json.loads(self.raw[20:20+n]);self.blob=self.raw[28+n:]
    def read(self,i):
        a=self.g['accessors'][i];v=self.g['bufferViews'][a['bufferView']]
        dt=np.dtype({5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}[a['componentType']]);k={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        return np.ndarray((a['count'],k),dtype=dt,buffer=self.blob,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',dt.itemsize*k),dt.itemsize)).copy()
    def pose(self,time=None):
        nodes=[dict(n) for n in self.g['nodes']]
        if time is not None:
            anim=self.g['animations'][0]
            for c in anim['channels']:
                s=anim['samplers'][c['sampler']];assert s.get('interpolation','LINEAR')=='LINEAR'
                t=self.read(s['input']).ravel();v=self.read(s['output']);i=max(0,min(len(t)-2,int(np.searchsorted(t,time)-1)))
                f=np.clip((time-t[i])/max(float(t[i+1]-t[i]),1e-8),0,1)
                if c['target']['path']=='rotation' and np.dot(v[i],v[i+1])<0:v=v.copy();v[i+1]*=-1
                value=v[i]*(1-f)+v[i+1]*f
                if c['target']['path']=='rotation':value/=max(np.linalg.norm(value),1e-8)
                node=nodes[c['target']['node']];node.pop('matrix',None);node[c['target']['path']]=value
        world={}
        def walk(i,m):
            world[i]=m@matrix(nodes[i])
            for c in nodes[i].get('children',[]):walk(c,world[i])
        for i in self.g['scenes'][self.g.get('scene',0)]['nodes']:walk(i,np.eye(4))
        skin=self.g['skins'][0];inverse=self.read(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
        matrices=np.array([world[n]@inv for n,inv in zip(skin['joints'],inverse)])
        result=[]
        for pr in self.g['meshes'][0]['primitives']:
            a=pr['attributes'];p=self.read(a['POSITION']);j=self.read(a['JOINTS_0']);w=self.read(a['WEIGHTS_0']);h=np.column_stack((p,np.ones(len(p))))
            posed=np.zeros((len(p),4))
            for k in range(4):posed+=np.einsum('nij,nj->ni',matrices[j[:,k]],h)*w[:,k,None]
            assert np.isfinite(posed).all();result.append(posed[:,:3])
        return result,world


def main():
    global W
    airborne='--airborne'in sys.argv
    if airborne:W=P/'Saved/NodensAirborne20261203'
    report_path=W/'preparation.json'
    if not report_path.exists():report_path=P/'Config/ApprovedNodensAssembly20261203.json'
    report=json.loads(report_path.read_text());prepared=Path(report['prepared'])
    if not prepared.is_file():prepared=P/'Content/CharacterModels/Authoring/NodensProcession20261203.glb'
    glb=Glb(prepared);g=glb.g
    assert hashlib.sha256(glb.raw).hexdigest()==report['prepared_sha256']
    sections=6 if airborne else 5
    assert report['triangles']<90000 and report['material_sections']==sections and report['pegasi_base_faces_removed']>80000
    for source in report['sources']:
        assert source['license'].startswith('CC-BY-4.0') and 'NC' not in source['license']
        original=Path(source['file'])
        if original.is_file():assert hashlib.sha256(original.read_bytes()).hexdigest()==source['sha256']
    joints_count=45 if airborne else 27
    assert len(g['skins'][0]['joints'])==joints_count and len(g['animations'])==1
    grip=next(i for i,n in enumerate(g['nodes'])if n.get('name')=='OriginalTridentGrip')
    hand=4+report['trident_right_hand_node'];assert grip in g['nodes'][hand]['children']
    error=0
    for pr in g['meshes'][0]['primitives']:
        a=pr['attributes'];p=glb.read(a['POSITION']);f=glb.read(pr['indices']);j=glb.read(a['JOINTS_0']);w=glb.read(a['WEIGHTS_0'])
        assert f.max()<len(p) and j.max()<joints_count and w.min()>=0
        error=max(error,float(np.abs(w.sum(1)-1).max()));assert error<1e-5
    # Five sampled source clip poses must be finite; trident follows right hand
    # exactly via a child joint, rather than relying on a guessed socket position.
    samples=[]
    for time in [0,1,2,3,4]:
        points,world=glb.pose(time);allpoints=np.concatenate(points)
        assert np.allclose(world[grip],world[hand])
        samples.append(dict(seconds=time,bounds=[allpoints.min(0).tolist(),allpoints.max(0).tolist()]))
    peg=[v for v in report['parts']if v['name'].startswith('Pegasi')]
    assert min(v['bounds'][0][1]for v in peg)>=.218 # <=2mm QEM boundary drift
    if airborne:
        channels=g['animations'][0]['channels'];animated={c['target']['node']for c in channels}
        for i,n in enumerate(g['nodes']):
            if n.get('name','').startswith('Pegasus_'):assert i in animated,n['name']
        assert len([n for n in g['nodes']if n.get('name','').startswith('Pegasus_')])==18
        first,_=glb.pose(0);quarter,_=glb.pose(.25)
        weights_by_joint=np.zeros(joints_count)
        for pr in g['meshes'][0]['primitives']:
            js=glb.read(pr['attributes']['JOINTS_0']);ws=glb.read(pr['attributes']['WEIGHTS_0'])
            for j in range(joints_count):weights_by_joint[j]+=float(ws[js==j].sum())
        for j,node in enumerate(g['skins'][0]['joints']):
            if g['nodes'][node].get('name','').startswith('Pegasus_'):assert weights_by_joint[j]>1,g['nodes'][node]['name']
        assert max(float(np.linalg.norm(a-b,axis=1).max())for a,b in zip(first,quarter))>.1
    result=dict(passed=True,triangles=report['triangles'],sections=sections,weight_sum_error=error,source_downloads_preserved=True,
                base_faces_removed=report['pegasi_base_faces_removed'],sampled_rider_poses=samples,
                limits='CPU GLB geometry/skin checks only, not Unreal animation, collision or gameplay certification')
    receipt=W/'import_result.json'
    if receipt.exists():
        imported=json.loads(receipt.read_text());before=json.loads((W/'registry_before_nodens.json').read_text(encoding='utf-8-sig'))
        registry=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))
        for key,value in before['characters'].items():
            if key=='nodens':continue
            # Later user-approved scale/model work may change bindings. Retain
            # old art rather than freezing every other character indefinitely.
            for asset in value.get('meshes',[]):
                assert (P/'Content'/(asset.split('.')[0].removeprefix('/Game/')+'.uasset')).is_file(),asset
        entry=registry['characters']['nodens']
        if airborne or entry['import_profile']=='nodens_user_procession_20261203':
            assert entry['source_sha256']==report['prepared_sha256']
            assert entry['skeletal'] and entry['meshes']==[imported['asset']+'.SK_NodensProcession']
        for asset in entry['meshes']+imported['clips']+imported['old_assets_preserved']:
            assert (P/'Content'/ (asset.split('.')[0].removeprefix('/Game/')+'.uasset')).is_file(),asset
        result['actual_binding_and_previous_assets_checked']=True
    if '--preview'in sys.argv:
        from PIL import Image,ImageDraw
        points,_=glb.pose(0);im=Image.new('RGB',(1600,800),(25,29,34));draw=ImageDraw.Draw(im)
        for column,yaw in enumerate([math.pi/2,0,.7]):
            rotation=np.array([[math.cos(yaw),0,math.sin(yaw)],[0,1,0],[-math.sin(yaw),0,math.cos(yaw)]])
            allpoints=np.concatenate(points)@rotation.T;lo=allpoints.min(0);hi=allpoints.max(0);scale=470/max((hi-lo)[:2]);center=(lo+hi)/2
            faces=[]
            for p,pr in zip(points,g['meshes'][0]['primitives']):
                p=p@rotation.T;f=glb.read(pr['indices']).reshape(-1,3);mat=g['materials'][pr['material']];pbr=mat['pbrMetallicRoughness'];uv=glb.read(pr['attributes']['TEXCOORD_0'])
                tint=np.array(pbr.get('baseColorFactor',[1,1,1,1])[:3]);tex=None
                if 'baseColorTexture'in pbr:
                    t=g['textures'][pbr['baseColorTexture']['index']];image=g['images'][t['source']];v=g['bufferViews'][image['bufferView']];tex=np.asarray(Image.open(io.BytesIO(glb.blob[v.get('byteOffset',0):v.get('byteOffset',0)+v['byteLength']])).convert('RGB'))/255
                for face in f:
                    tri=p[face];normal=np.cross(tri[1]-tri[0],tri[2]-tri[0]);normal/=max(np.linalg.norm(normal),1e-8);shade=.45+.55*abs(float(normal@np.array([.3,.8,.5])))
                    color=tint.copy()
                    if tex is not None:
                        coord=uv[face].mean(0)%1;color*=tex[int(coord[1]*(len(tex)-1)),int(coord[0]*(tex.shape[1]-1))]
                    q=(tri[:,:2]-center[:2])*scale;q[:,0]+=column*533+266;q[:,1]=430-q[:,1]
                    faces.append((float(tri[:,2].mean()),[tuple(v)for v in q],tuple(np.clip(color*shade*255,0,255).astype(int))))
            for _,q,color in sorted(faces,key=lambda v:v[0]):draw.polygon(q,fill=color)
            draw.text((column*533+20,20),['SIDE','FRONT','THREE QUARTER'][column],fill='white')
        im.save(W/'assembly_geometry_review.png')
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    import math
    main()
