"""Actual skin/clip geometry checks, no engine and no writes by default."""
from pathlib import Path
import hashlib,json,sys
P=Path(__file__).resolve().parents[1];W=P/'Saved/HydraSwimming20261203'
sys.path.insert(0,str(P/'Tests'))
from test_nodens_assembly import Glb,np


def main():
    report=json.loads((W/'preparation.json').read_text());skin=Glb(report['prepared']);source=Glb(report['source']);g=skin.g
    assert hashlib.sha256(skin.raw).hexdigest()==report['prepared_sha256']
    assert len(g['skins'][0]['joints'])==26 and len(g['meshes'][0]['primitives'])==4 and report['triangles']==60067
    assert len(g['animations'])==4 and len(skin.raw)<15*1024**2
    rest,_=skin.pose();weight_error=0;geometry_error=0
    for original,pr,points in zip(source.g['meshes'][0]['primitives'],g['meshes'][0]['primitives'],rest):
        for attr in ['POSITION','NORMAL','TEXCOORD_0']:assert np.array_equal(source.read(original['attributes'][attr]),skin.read(pr['attributes'][attr]))
        assert original['material']==pr['material'] and np.array_equal(source.read(original['indices']),skin.read(pr['indices']))
        w=skin.read(pr['attributes']['WEIGHTS_0']);j=skin.read(pr['attributes']['JOINTS_0']);assert w.min()>=0 and j.max()<26
        weight_error=max(weight_error,float(np.abs(w.sum(1)-1).max()));geometry_error=max(geometry_error,float(np.abs(points-source.read(original['attributes']['POSITION'])).max()))
    assert weight_error<1e-5 and geometry_error<.001
    animations=list(g['animations']);checks=[]
    for anim in animations:
        g['animations']=[anim];duration=max(float(skin.read(v['input']).max())for v in anim['samplers'])
        start,_=skin.pose(0);end,_=skin.pose(duration);middle,_=skin.pose(duration*.5);next_frame,_=skin.pose(duration*.5+1/30)
        seam=max(float(np.abs(a-b).max())for a,b in zip(start,end));step=max(float(np.linalg.norm(a-b,axis=1).max())for a,b in zip(middle,next_frame));assert seam<.001
        height=float(np.ptp(np.concatenate(rest)[:,1]));assert 0<step<height*.06
        ratios=[]
        for pr,a,b in zip(g['meshes'][0]['primitives'],rest,middle):
            faces=skin.read(pr['indices']).reshape(-1,3);edges=np.concatenate([faces[:,[0,1]],faces[:,[1,2]],faces[:,[2,0]]]);old=np.linalg.norm(a[edges[:,0]]-a[edges[:,1]],axis=1);new=np.linalg.norm(b[edges[:,0]]-b[edges[:,1]],axis=1);ratios.extend((new[old>.5]/old[old>.5]).tolist())
        stretch=float(np.quantile(ratios,.99));assert stretch<1.5,(anim['name'],stretch,step,height)
        checks.append(dict(clip=anim['name'],seconds=duration,loop_seam_error=seam,max_vertex_step_30fps=step,step_fraction_of_height=step/height,edge_stretch_99th_percentile=stretch))
    print(json.dumps(dict(passed=True,bones=26,triangles=60067,materials=4,rest_geometry_error=geometry_error,weight_error=weight_error,clips=checks,limits='Sampled offline deformation, no rendered/gameplay or all-pose guarantee.'),indent=2))


if __name__=='__main__':main()
