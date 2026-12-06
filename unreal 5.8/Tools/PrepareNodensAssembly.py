"""Assemble user-approved CC-BY sources; never ingest the NC trident.

One skinned GLB retains the rider skeleton/clip. Static pieces are rigidly bound
to the procession root; the original trident is bound to the actual right hand.
No gameplay parameters or source downloads are changed.
"""
from pathlib import Path
import copy, hashlib, json, math, struct, sys, io
P=Path(__file__).resolve().parents[1]
W=P/'Saved/NodensAssembly20261203'
sys.path.insert(0,str(P/'Saved/LeviathanCombat20261203/AuthoringDeps'))
import numpy as np
import fast_simplification as fs
from PIL import Image,ImageDraw


def matrix(n):
    if 'matrix' in n:return np.array(n['matrix']).reshape(4,4).T
    x,y,z,w=n.get('rotation',[0,0,0,1]);m=np.eye(4)
    m[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                         [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                         [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])@np.diag(n.get('scale',[1,1,1]))
    m[:3,3]=n.get('translation',[0,0,0]);return m


class Source:
    def __init__(self,name):
        self.path=Path.home()/'Downloads'/(name+'.glb');self.raw=self.path.read_bytes()
        n=struct.unpack_from('<I',self.raw,12)[0];self.g=json.loads(self.raw[20:20+n]);self.blob=self.raw[28+n:]
        assert self.g['asset']['extras']['license'].startswith('CC-BY-4.0')
        self.world={}
        def walk(i,m):
            self.world[i]=m@matrix(self.g['nodes'][i])
            for c in self.g['nodes'][i].get('children',[]):walk(c,self.world[i])
        for root in self.g['scenes'][self.g.get('scene',0)]['nodes']:walk(root,np.eye(4))
    def read(self,i):
        a=self.g['accessors'][i];v=self.g['bufferViews'][a['bufferView']]
        dt=np.dtype({5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}[a['componentType']])
        k={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        assert 'sparse' not in a
        return np.ndarray((a['count'],k),dtype=dt,buffer=self.blob,offset=v.get('byteOffset',0)+a.get('byteOffset',0),
                          strides=(v.get('byteStride',dt.itemsize*k),dt.itemsize)).copy()
    def primitives(self):
        for i,n in enumerate(self.g['nodes']):
            if 'mesh' in n:
                for pr in self.g['meshes'][n['mesh']]['primitives']:yield i,pr


def main(airborne=False):
    global W
    if airborne:W=P/'Saved/NodensAirborne20261203'
    W.mkdir(exist_ok=True);out=W/'Prepared';out.mkdir(exist_ok=True)
    peg=Source('pegasi_for_flying_chariot');cart=Source('roman_race_chariot');rider=Source('ancient_undead_egyptian_warrior_rigged_animated')
    g=dict(asset=dict(version='2.0',generator='CultUlhu original assembly tool'),bufferViews=[],accessors=[],images=[],textures=[],samplers=[],materials=[],meshes=[],skins=[],animations=[])
    blob=bytearray();parts=[];part_report=[]
    def view(data):
        while len(blob)%4:blob.append(0)
        i=len(g['bufferViews']);g['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(data)));blob.extend(data);return i
    def acc(a,kind,component=5126):
        a=np.ascontiguousarray(a);e=dict(bufferView=view(a.tobytes()),componentType=component,count=len(a),type=kind)
        if kind!='MAT4':e.update(min=a.min(0).tolist(),max=a.max(0).tolist())
        i=len(g['accessors']);g['accessors'].append(e);return i
    def materials(s,tint):
        imoff=len(g['images']);texoff=len(g['textures']);sampoff=len(g['samplers']);moff=len(g['materials'])
        for im in s.g.get('images',[]):
            v=s.g['bufferViews'][im['bufferView']];b=s.blob[v.get('byteOffset',0):v.get('byteOffset',0)+v['byteLength']]
            image=Image.open(io.BytesIO(b));image.thumbnail((1024,1024));stream=io.BytesIO();image.save(stream,format='PNG')
            g['images'].append(dict(bufferView=view(stream.getvalue()),mimeType='image/png'))
        g['samplers'].extend(copy.deepcopy(s.g.get('samplers',[])))
        for tex in s.g.get('textures',[]):
            t=copy.deepcopy(tex);t['source']+=imoff
            if 'sampler'in t:t['sampler']+=sampoff
            g['textures'].append(t)
        for mat in s.g.get('materials',[]):
            m=copy.deepcopy(mat);m.pop('emissiveTexture',None);m['emissiveFactor']=[0,0,0]
            def remap(d):
                for key,v in d.items():
                    if isinstance(v,dict):
                        if key.endswith('Texture') and 'index'in v:v['index']+=texoff
                        else:remap(v)
            remap(m);pbr=m.setdefault('pbrMetallicRoughness',{});pbr['baseColorFactor']=tint+[1]
            pbr['roughnessFactor']=.84 if s is peg else .74
            if s is cart:pbr['metallicFactor']=.25
            g['materials'].append(m)
        return moff
    pm=materials(peg,[.60,.69,.65]);cm=materials(cart,[.61,.68,.65]);rm=materials(rider,[.73,.78,.66])
    bronze=len(g['materials']);g['materials'].append(dict(name='OriginalAbyssalBronze',pbrMetallicRoughness=dict(baseColorFactor=[.19,.29,.25,1],metallicFactor=.7,roughnessFactor=.49)))
    leather=len(g['materials']);g['materials'].append(dict(name='OriginalSaltWornReins',pbrMetallicRoughness=dict(baseColorFactor=[.06,.085,.075,1],metallicFactor=.05,roughnessFactor=.9)))
    approved_trident=Source('free_trident_gameready') if airborne else None
    tm=materials(approved_trident,[.72,.83,.77]) if airborne else None
    # glTF Y-up, procession faces +Z. Pegasi source faces +X; pole faces -Z.
    base_cut=.36
    Tpeg=np.eye(4);Tpeg[:3,:3]=np.array([[0,0,-.95],[0,.95,0],[.95,0,0]]);Tpeg[:3,3]=[0,-base_cut*.95+.22,2.05]
    Tcart=np.diag([-.0046,.0046,-.0046,1]);Tcart[:3,3]=[-426*.0046,92.133*.0046+.22,-1.05-80*.0046]
    Trider=np.diag([.0108,.0108,.0108,1]);Trider[:3,3]=[-.025,.82,-1.15]
    def add(name,pos,norm,uv,faces,material,joints=None,weights=None):
        if joints is None:
            joints=np.zeros((len(pos),4),dtype='<u2');weights=np.zeros((len(pos),4),dtype='<f4');weights[:,0]=1
        parts.append(dict(name=name,pos=pos,norm=norm,uv=uv,faces=faces,material=material,joints=joints,weights=weights))
        part_report.append(dict(name=name,triangles=len(faces),bounds=[pos.min(0).tolist(),pos.max(0).tolist()]))
    removed=0;peg_before=0
    for source,T,moff in [(peg,Tpeg,pm),(cart,Tcart,cm)]:
        for number,(node,pr) in enumerate(source.primitives()):
            a=pr['attributes'];p=source.read(a['POSITION']);normal=source.read(a['NORMAL']);uv=source.read(a['TEXCOORD_0']);faces=source.read(pr['indices']).reshape(-1,3)
            world=source.world[node];p=p@world[:3,:3].T+world[:3,3];normal=normal@np.linalg.inv(world[:3,:3])
            if source is peg:
                peg_before+=len(faces)
                # The textured rubble rises above the flat disk. Cut above the
                # full ground layer, not merely the disk's bottom. Hoof contact
                # tips require later sculpt review; do not silently keep a base.
                keep=(p[faces,1]>base_cut).all(1);removed+=int((~keep).sum());faces=faces[keep]
                used,remap=np.unique(faces,return_inverse=True);faces=remap.reshape(-1,3)
                p=p[used];normal=normal[used];uv=uv[used]
                reduced,tri,collapses=fs.simplify(p,faces,target_count=max(100,int(len(faces)*.065)),agg=7,return_collapses=True)
                reduced,tri,mapping=fs.replay_simplification(p,faces,collapses)
                error=np.square(p-reduced[mapping]).sum(1);order=np.lexsort((error,mapping));unique,first=np.unique(mapping[order],return_index=True)
                nearest=np.zeros(len(reduced),dtype=int);nearest[unique]=order[first]
                p=reduced;normal=normal[nearest];uv=uv[nearest];faces=tri
            p=p@T[:3,:3].T+T[:3,3];normal=normal@np.linalg.inv(T[:3,:3]);normal/=np.maximum(np.linalg.norm(normal,axis=1)[:,None],1e-8)
            add(('Pegasi'if source is peg else 'Chariot')+str(number),p,normal,uv,faces,moff+pr.get('material',0))
            print(part_report[-1]['name'],len(faces),flush=True)
    # Preserve source rider hierarchy and animation. A wrapper supplies assembly
    # placement; source joints and inverse binds retain the original deformation.
    offset=4;nodes=[dict(name='NodensAssembly',children=[1,2]),dict(name='NodensCombined',mesh=0,skin=0),dict(name='ProcessionRoot',children=[3]),dict(name='RiderPlacement',matrix=Trider.T.flatten().tolist(),children=[offset+i for i in rider.g['scenes'][0]['nodes']])]
    for node in rider.g['nodes']:
        n=copy.deepcopy(node);n.pop('mesh',None);n.pop('skin',None)
        if 'children'in n:n['children']=[i+offset for i in n['children']]
        nodes.append(n)
    skin=rider.g['skins'][0];jointnodes=skin['joints'];ibm=rider.read(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
    rnode,pr=next(rider.primitives());M=rider.world[rnode];a=pr['attributes'];p=rider.read(a['POSITION']);normal=rider.read(a['NORMAL']);T=Trider@M
    p=p@T[:3,:3].T+T[:3,3];normal=normal@np.linalg.inv(T[:3,:3]);normal/=np.maximum(np.linalg.norm(normal,axis=1)[:,None],1e-8)
    add('UndeadRider',p,normal,rider.read(a['TEXCOORD_0']),rider.read(pr['indices']).reshape(-1,3),rm,rider.read(a['JOINTS_0'])+1,rider.read(a['WEIGHTS_0']))
    inverse=[np.eye(4)]+[v@np.linalg.inv(T) for v in ibm]
    g['skins']=[dict(name='NodensProcessionRig',skeleton=2,joints=[2]+[offset+i for i in jointnodes],inverseBindMatrices=acc(np.array(inverse,dtype='<f4').transpose(0,2,1).reshape(-1,16),'MAT4'))]
    g['nodes']=nodes;g['scenes']=[dict(nodes=[0])];g['scene']=0
    right=next(i for i in jointnodes if rider.g['nodes'][i].get('name','').startswith('RightHand_'))
    left=next(i for i in jointnodes if rider.g['nodes'][i].get('name','').startswith('LeftHand_'))
    hand=(Trider@rider.world[right])[:3,3];left_hand=(Trider@rider.world[left])[:3,3]
    # Original procedural trident: straight shaft, crescent fork and three tines.
    # Rigid bind directly to anatomical RightHand, not a static floating prop.
    def tube(name,points,radius,material,joint=0):
        points=np.array(points);vertices=[];normals=[];triangles=[]
        for i,point in enumerate(points):
            d=points[min(i+1,len(points)-1)]-points[max(i-1,0)];d=d/np.linalg.norm(d)
            u=np.cross(d,[1,0,0] if abs(d[0])<.8 else [0,1,0]);u/=np.linalg.norm(u);v=np.cross(d,u)
            for j in range(8):
                n=u*math.cos(j*math.tau/8)+v*math.sin(j*math.tau/8);vertices.append(point+n*radius);normals.append(n)
        for i in range(len(points)-1):
            for j in range(8):
                a=i*8+j;b=i*8+(j+1)%8;c=a+8;d=b+8;triangles.extend([[a,b,c],[b,d,c]])
        # End caps avoid open silhouettes on fork tips and harness ends.
        for i in range(1,7):triangles.extend([[0,i+1,i],[(len(points)-1)*8,(len(points)-1)*8+i,(len(points)-1)*8+i+1]])
        joints=np.zeros((len(vertices),4),dtype='<u2');joints[:,0]=joint;weights=np.zeros((len(vertices),4),dtype='<f4');weights[:,0]=1
        add(name,np.array(vertices),np.array(normals),np.zeros((len(vertices),2)),np.array(triangles),material,joints,weights)
    # For generated hand prop IBM must invert the joint's actual world rest;
    # source skin IBM can encode exporter coordinates. A dedicated child joint
    # retains right-hand animation with an unambiguous identity bind.
    trident_joint=len(inverse);trident_node=len(nodes);nodes.append(dict(name='OriginalTridentGrip'))
    nodes[offset+right].setdefault('children',[]).append(trident_node)
    inverse.append(np.linalg.inv(Trider@rider.world[right]));g['skins'][0]['joints'].append(trident_node)
    g['skins'][0]['inverseBindMatrices']=acc(np.array(inverse,dtype='<f4').transpose(0,2,1).reshape(-1,16),'MAT4')
    if not airborne:
        tube('OriginalTridentShaft',[hand+[0,-.66,0],hand+[0,1.05,0]],.022,bronze,trident_joint)
        for side in [-1,0,1]:
            tube('OriginalTridentTine'+str(side),[hand+[0,.78,0],hand+[side*.17,.93,0],hand+[side*.19,1.25,0]],.028 if side else .035,bronze,trident_joint)
    else:
        gathered=[]
        for ni,pr in approved_trident.primitives():
            at=pr['attributes'];m=approved_trident.world[ni];pos=approved_trident.read(at['POSITION']);pos=pos@m[:3,:3].T+m[:3,3]
            gathered.append((pr,pos,m))
        allpos=np.concatenate([v[1]for v in gathered]);lo=allpos.min(0);hi=allpos.max(0);long=int(np.argmax(hi-lo));other=sorted([i for i in range(3)if i!=long],key=lambda i:hi[i]-lo[i],reverse=True)
        handed=float(np.linalg.det(np.eye(3)[[other[0],long,other[1]]]))
        # Tip has three distinct prongs: preserve source long-axis orientation;
        # anatomical grip is placed 35% up the shaft, not at mesh center.
        for pr,pos,m in gathered:
            at=pr['attributes'];s=1.92/(hi[long]-lo[long]);q=np.column_stack(((pos[:,other[0]]-(lo[other[0]]+hi[other[0]])/2)*s,(pos[:,long]-lo[long])*s-.67,(pos[:,other[1]]-(lo[other[1]]+hi[other[1]])/2)*s*handed))+hand
            norm=approved_trident.read(at['NORMAL'])@np.linalg.inv(m[:3,:3]);norm=norm[:,[other[0],long,other[1]]];norm[:,2]*=handed;norm/=np.maximum(np.linalg.norm(norm,axis=1)[:,None],1e-8)
            joints=np.zeros((len(q),4),dtype='<u2');joints[:,0]=trident_joint;weights=np.zeros((len(q),4),dtype='<f4');weights[:,0]=1
            add('BAMENTrident',q,norm,approved_trident.read(at['TEXCOORD_0']),approved_trident.read(pr['indices']).reshape(-1,3),tm+pr.get('material',0),joints,weights)
    # Reins and yoke are original assembly fittings, not sourced from NC art.
    for side in [-1,1]:
        neck=np.array([side*.82,1.30,2.62])
        tube('Rein'+str(side),[left_hand,[-.15+side*.12,1.29,.25],[side*.6,1.12,1.5],neck],.016,leather)
        tube('HorseCollar'+str(side),[neck+[-.16,-.22,-.06],neck+[-.22,0,0],neck+[0,.15,.04],neck+[.22,0,0],neck+[.16,-.22,-.06]],.036,bronze)
    tube('TowYoke',[[-.95,1.02,1.8],[0,.98,1.8],[.95,1.02,1.8]],.045,bronze)
    for anim in rider.g.get('animations',[]):
        result=copy.deepcopy(anim);result['name']='Nodens_RiderAlert_Procession'
        for sampler in result['samplers']:
            for field in ['input','output']:
                old=sampler[field];ac=rider.g['accessors'][old];sampler[field]=acc(rider.read(old),ac['type'],ac['componentType'])
        for channel in result['channels']:channel['target']['node']+=offset
        g['animations'].append(result)
    if airborne:
        motion=[]
        def bone(name,pivot,parent=2,parent_pivot=None):
            index=len(inverse);node=len(nodes);local=pivot if parent_pivot is None else pivot-parent_pivot
            nodes.append(dict(name=name,translation=local.tolist()));nodes[parent].setdefault('children',[]).append(node)
            inv=np.eye(4);inv[:3,3]=-pivot;inverse.append(inv);g['skins'][0]['joints'].append(node)
            return index,node
        def transform(p):return Tpeg[:3,:3]@np.array(p)+Tpeg[:3,3]
        legs={};wings={}
        for horse in [-1,1]:
            pivot=transform([-.2,1.45,horse*.95]);wings[horse]=bone(f'Pegasus_{horse}_Wing',pivot)
            motion.append((wings[horse][1],2,horse*math.radians(27),0,False))
            for front in [-1,1]:
                for side in [-1,1]:
                    pivot=transform([front*.45,1.05,horse*.8+side*.17]);knee=transform([front*.45,.62,horse*.8+side*.17])
                    upper=bone(f'Pegasus_{horse}_{front}_{side}_Hip',pivot);lower=bone(f'Pegasus_{horse}_{front}_{side}_Knee',knee,upper[1],pivot)
                    legs[horse,front,side]=(upper[0],lower[0]);phase=(horse+1)*.52+(front+1)*math.pi/2+(side+1)*.32
                    motion.extend([(upper[1],0,math.radians(30),phase,False),(lower[1],0,math.radians(48),phase+.65,True)])
        for part in parts:
            if not part['name'].startswith('Pegasi'):continue
            source=(part['pos']-Tpeg[:3,3])@np.linalg.inv(Tpeg[:3,:3]).T
            for i,(x,y,z) in enumerate(source):
                horse=1 if z>=0 else -1
                wing=np.clip((abs(z)-1.05)/.4,0,1)*np.clip((y-.90)/.35,0,1) if x<.45 else 0
                if wing>0:
                    part['joints'][i,:2]=[0,wings[horse][0]];part['weights'][i,:2]=[1-wing,wing]
                elif y<1.18 and abs(x)<1.0:
                    front=1 if x>=0 else -1;side=1 if z>horse*.8 else -1;upper,lower=legs[horse,front,side]
                    amount=float(np.clip((1.18-y)/.30,0,1));knee=float(np.clip((.83-y)/.32,0,1))
                    part['joints'][i,:3]=[0,upper,lower];part['weights'][i,:3]=[1-amount,amount*(1-knee),amount*knee]
        g['skins'][0]['inverseBindMatrices']=acc(np.array(inverse,dtype='<f4').transpose(0,2,1).reshape(-1,16),'MAT4')
        anim=g['animations'][0];anim['name']='Nodens_AirborneGallop';times=np.linspace(0,4,121,dtype='<f4');ti=acc(times[:,None],'SCALAR')
        for node,axis,amplitude,phase,knee in motion:
            values=[]
            for t in times:
                angle=amplitude*(.25+.75*(.5+.5*math.sin(t*math.tau*1.5+phase))) if knee else amplitude*math.sin(t*math.tau*(1 if axis==2 else 1.5)+phase)
                q=[0,0,0,math.cos(angle/2)];q[axis]=math.sin(angle/2);values.append(q)
            sampler=len(anim['samplers']);anim['samplers'].append(dict(input=ti,output=acc(np.array(values,dtype='<f4'),'VEC4'),interpolation='LINEAR'));anim['channels'].append(dict(sampler=sampler,target=dict(node=node,path='rotation')))
    primitives=[]
    # Batch the nine sculpt chunks sharing a material into one draw section.
    for material in range(len(g['materials'])):
        grouped=[v for v in parts if v['material']==material]
        if not grouped:continue
        faces=[];base=0
        for v in grouped:faces.append(v['faces']+base);base+=len(v['pos'])
        attrs={k:acc(np.concatenate([v[key]for v in grouped]).astype(dtype),kind,component) for k,key,dtype,kind,component in [
            ('POSITION','pos','<f4','VEC3',5126),('NORMAL','norm','<f4','VEC3',5126),('TEXCOORD_0','uv','<f4','VEC2',5126),('JOINTS_0','joints','<u2','VEC4',5123),('WEIGHTS_0','weights','<f4','VEC4',5126)]}
        primitives.append(dict(attributes=attrs,indices=acc(np.concatenate(faces).astype('<u4').reshape(-1,1),'SCALAR',5125),material=material))
    g['meshes']=[dict(name='NodensProcession',primitives=primitives)];g['buffers']=[dict(byteLength=len(blob))]
    provenance=[dict(file=str(s.path),sha256=hashlib.sha256(s.raw).hexdigest(),**s.g['asset']['extras'])for s in [peg,cart,rider]+([approved_trident]if airborne else [])]
    # Unreal imports asset extras as string metadata, not nested JSON values.
    g['asset']['extras']=dict(title='Nodens - Abyssal Procession',sources=json.dumps(provenance),original_parts='Reins, collars, tow yoke' if airborne else 'Trident, reins, collars, tow yoke',excluded='Golden Trident CC-BY-NC not read or used')
    js=json.dumps(g,separators=(',',':')).encode();js+=b' '*((-len(js))%4);blob+=b'\0'*((-len(blob))%4)
    target=out/'NodensProcession.glb';target.write_bytes(struct.pack('<III',0x46546c67,2,28+len(js)+len(blob))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(blob),0x004e4942)+blob)
    report=dict(sources=provenance,prepared=str(target),prepared_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),triangles=sum(len(v['faces'])for v in parts),pegasi_source_triangles=peg_before,pegasi_base_faces_removed=removed,base_plane_source_y=base_cut,parts=part_report,material_sections=len(primitives),joints=len(inverse),clips=len(g['animations']),trident_right_hand_node=right,limits='No articulated pegasi flight. Base cutoff, UV transfer, hoof tips, rider deck/hand placement need visual review; supplied rider Alert clip retained, no new full locomotion suite.')
    if airborne:report.update(articulated_pegasi_bones=18,limits='Provisional region-weighted pegasi wings and two-joint legs; supplied rider Alert retained. No game/visual motion certification; hoof edges, texture seams and deformation transitions need art review.')
    (W/'preparation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items()if k not in ['sources','parts']},indent=2))


if __name__=='__main__':main('--airborne' in sys.argv)
