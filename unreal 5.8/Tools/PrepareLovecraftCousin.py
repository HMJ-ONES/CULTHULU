"""Remove the inspected low flat plinth from the user-approved static GLB.
Original preserved. Triangles intersecting the cut are clipped with interpolated
UVs/normals; no wholesale mesh deletion or texture replacement.
"""
from pathlib import Path
import sys,struct,json,copy,hashlib
P=Path(__file__).resolve().parents[1];W=P/'Saved/LeviathanCombat20261203'
sys.path.insert(0,str(W/'AuthoringDeps'))
import numpy as np
import fast_simplification as fs


def main():
    source=Path.home()/'Downloads/lovecraft_cousin.glb';raw=source.read_bytes();n=struct.unpack_from('<I',raw,12)[0]
    g=json.loads(raw[20:20+n]);binary=raw[28+n:];original=copy.deepcopy(g)
    def read(index):
        a=g['accessors'][index];v=g['bufferViews'][a['bufferView']];dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']]
        size={'SCALAR':1,'VEC3':3,'VEC2':2}[a['type']]
        return np.ndarray((a['count'],size),dtype=dtype,buffer=binary,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',np.dtype(dtype).itemsize*size),np.dtype(dtype).itemsize)).copy()
    output=[];before=0;removed=0;plane=-.22
    for mesh in g['meshes']:
        for primitive in mesh['primitives']:
            attrs=primitive['attributes'];vertices=np.column_stack([read(attrs['POSITION']),read(attrs['NORMAL']),read(attrs['TEXCOORD_0'])])
            triangles=read(primitive['indices']).reshape(-1,3) if 'indices' in primitive else np.arange(len(vertices)).reshape(-1,3)
            for triangle in triangles:
                before+=1;polygon=[v.copy() for v in vertices[triangle]];clipped=[]
                for a,b in zip(polygon,polygon[1:]+polygon[:1]):
                    ina,inb=a[1]>=plane,b[1]>=plane
                    if ina:clipped.append(a)
                    if ina!=inb:clipped.append(a+(b-a)*((plane-a[1])/(b[1]-a[1])))
                if len(clipped)<3:removed+=1;continue
                for i in range(1,len(clipped)-1):output.extend([clipped[0],clipped[i],clipped[i+1]])
    data=np.array(output,dtype='<f4');assert removed>before*.12
    assert np.min(data[:,1])>=plane-1e-5
    clipped_count=len(data)//3
    # Weld identical corner attributes, then reduce the static sculpt. Keep
    # a representative original UV/normal for each collapse cluster.
    unique,inverse=np.unique(data,axis=0,return_inverse=True)
    faces=inverse.reshape(-1,3)
    reduced,faces,collapses=fs.simplify(unique[:,:3],faces,target_count=40000,agg=7,return_collapses=True)
    reduced,faces,mapping=fs.replay_simplification(unique[:,:3],inverse.reshape(-1,3),collapses)
    error=np.square(unique[:,:3]-reduced[mapping]).sum(1);order=np.lexsort((error,mapping));ids,first=np.unique(mapping[order],return_index=True)
    nearest=np.zeros(len(reduced),dtype=int);nearest[ids]=order[first]
    vertex=unique[nearest].copy();vertex[:,:3]=reduced
    data=vertex[faces.reshape(-1)]
    assert len(data)//3<=65000
    data[:,3:6]/=np.maximum(np.linalg.norm(data[:,3:6],axis=1)[:,None],1e-8)
    result=copy.deepcopy(original);result['bufferViews']=[];result['accessors']=[];blob=bytearray()
    def view(bytes_):
        while len(blob)%4:blob.append(0)
        index=len(result['bufferViews']);result['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(bytes_)));blob.extend(bytes_);return index
    def accessor(array,kind):
        index=len(result['accessors']);array=np.ascontiguousarray(array);result['accessors'].append(dict(bufferView=view(array.tobytes()),componentType=5126,type=kind,count=len(array),min=array.min(0).tolist(),max=array.max(0).tolist()));return index
    for image in result['images']:
        old=original['bufferViews'][image['bufferView']];start=old.get('byteOffset',0);image['bufferView']=view(binary[start:start+old['byteLength']])
    attrs=dict(POSITION=accessor(data[:,:3],'VEC3'),NORMAL=accessor(data[:,3:6],'VEC3'),TEXCOORD_0=accessor(data[:,6:8],'VEC2'))
    result['meshes']=[dict(name='GhatanCousinNoGround',primitives=[dict(attributes=attrs,material=0,mode=4)])]
    result['nodes']=[dict(mesh=0,name='CreatureWithoutPlinth')];result['scenes']=[dict(nodes=[0])];result['scene']=0
    result['buffers']=[dict(byteLength=len(blob))]
    result['asset']['extras']['modifications']='Low plinth cropped at sourceY=-0.22; intersecting triangles clipped with UV/normal interpolation. Cut contact zone needs later visual review.'
    js=json.dumps(result,separators=(',',':')).encode();js+=b' '*((-len(js))%4);blob+=b'\0'*((-len(blob))%4)
    out=W/'Prepared/LovecraftCousinNoGround.glb';out.write_bytes(struct.pack('<III',0x46546c67,2,28+len(js)+len(blob))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(blob),0x004e4942)+blob)
    report=dict(source=str(source),source_sha256=hashlib.sha256(raw).hexdigest(),original_triangles=before,removed_below_plinth_plane=removed,clipped_triangles=clipped_count,prepared_triangles=len(data)//3,cut_source_y=plane,prepared_bytes=out.stat().st_size,limits='Low plinth removed and topology reduced with transferred attributes. Static orthographic inspection; contact/cut edge, texture seams and orientation not verified in-game; no claim of a rig or animations.')
    (W/'cousin_preparation.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))


if __name__=='__main__':main()
