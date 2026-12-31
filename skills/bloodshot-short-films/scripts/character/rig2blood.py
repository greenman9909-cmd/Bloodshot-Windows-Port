"""rig2blood.py FIGURE.glb OUT.rig [clip ...]
Turns a rigged glTF binary into one flat file that Bloodshot can pose on the fly.
Layout, little endian: u32 magic 'BRIG', verts, indices, bones, clips, parts
 parts:  first index, index count, material number (u32 each)
 clips:  frames, frame rate (u32 each)
 verts:  position 3, normal 3, uv 2, bone 4, weight 4 (f32 each), then indices (u32)
 poses:  per clip, frame, bone: 12 f32 = columns x, y, z and origin of (bone world * inverse bind)
Prints the clip names in order."""
import sys, json, struct
import numpy as np
src, out, want = sys.argv[1], sys.argv[2], sys.argv[3:]
b = open(src, 'rb').read(); n = struct.unpack_from('<I', b, 12)[0]; doc = json.loads(b[20:20+n]); B = b[28+n:]
T = {5120:'<i1',5121:'<u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}; W = {'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}
def acc(i):
    a = doc['accessors'][i]; v = doc['bufferViews'][a['bufferView']]; t = np.dtype(T[a['componentType']]); w = W[a['type']]
    o = v.get('byteOffset',0)+a.get('byteOffset',0); s = v.get('byteStride') or t.itemsize*w
    r = np.ndarray((a['count'],w), t, B, o, (s,t.itemsize)).astype(np.float32 if t.kind=='f' or a.get('normalized') else np.int64)
    if a.get('normalized'): r = np.maximum(r/float(np.iinfo(t).max), -1).astype(np.float32)
    return r
N = doc['nodes']; up = {c:i for i,x in enumerate(N) for c in x.get('children',[])}
def mat(t,q,s):
    x,y,z,w = np.moveaxis(q,-1,0); m = np.zeros(q.shape[:-1]+(4,4)); m[...,3,3] = 1
    R = np.stack([1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)],-1).reshape(q.shape[:-1]+(3,3))
    m[...,:3,:3] = R*s[...,None,:]; m[...,:3,3] = t; return m
rest = [(np.array(x.get('translation',[0,0,0]),float),np.array(x.get('rotation',[0,0,0,1]),float),np.array(x.get('scale',[1,1,1]),float)) for x in N]
# every primitive, skinned or hung on one bone, becomes points on the one skeleton
skin = doc['skins'][0]; J = skin['joints']; ib = acc(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1).astype(float)
bones, binds = list(J), list(ib); V, I, P = [], [], []; at = 0
for ni, x in enumerate(N):
    if 'mesh' not in x: continue
    for p in doc['meshes'][x['mesh']]['primitives']:
        A = p['attributes']; pos = acc(A['POSITION']); k = len(pos); nr = acc(A['NORMAL']); uv = acc(A['TEXCOORD_0']) if 'TEXCOORD_0' in A else np.zeros((k,2),'f4')
        if 'skin' in x and 'JOINTS_0' in A: jo, we = acc(A['JOINTS_0']).astype('f4'), acc(A['WEIGHTS_0']); we = we/np.maximum(we.sum(1,keepdims=True),1e-9)
        else:
            if ni not in bones: bones.append(ni); binds.append(np.eye(4))
            jo = np.zeros((k,4),'f4'); jo[:,0] = bones.index(ni); we = np.zeros((k,4),'f4'); we[:,0] = 1
        ix = acc(p['indices']).ravel() if 'indices' in p else np.arange(k); P.append((sum(map(len,I)),len(ix),p.get('material',0)))
        V.append(np.hstack([pos,nr,uv,jo,we]).astype('<f4')); I.append((ix+at).astype('<u4')); at += k
def world(loc):
    done = {}
    def w(i):
        if i not in done: done[i] = loc[i] if i not in up else w(up[i])@loc[i]
        return done[i]
    return [w(i) for i in bones]
FPS = 60; clips, poses, names = [], [], []
for a in doc.get('animations',[]):
    if want and a.get('name') not in want: continue
    ch = {}; end = 0
    for c in a['channels']:
        s = a['samplers'][c['sampler']]; t = acc(s['input']).ravel(); end = max(end,t[-1]); ch[(c['target'].get('node'),c['target']['path'])] = (t,acc(s['output']).astype(float),s.get('interpolation','LINEAR'))
    f = max(1,int(round(end*FPS))); tt = np.arange(f)/FPS; loc = []
    for i in range(len(N)):
        v = [np.repeat(r[None],f,0) for r in rest[i]]
        for j,path in enumerate(('translation','rotation','scale')):
            if (i,path) not in ch: continue
            t,o,how = ch[(i,path)]
            if how == 'CUBICSPLINE': o = o[1::3]
            if len(t) == 1: v[j] = np.repeat(o[:1],f,0); continue
            h = np.clip(np.searchsorted(t,tt,'right')-1,0,len(t)-2); u = np.clip((tt-t[h])/np.maximum(t[h+1]-t[h],1e-9),0,1)[:,None]
            if how == 'STEP': u = np.floor(u)
            p, q = o[h], o[h+1]
            if j == 1: q = np.where((p*q).sum(1,keepdims=True)<0,-q,q); r = p*(1-u)+q*u; v[j] = r/np.linalg.norm(r,axis=1,keepdims=True)
            else: v[j] = p*(1-u)+q*u
        loc.append(mat(*v))
    M = np.stack([m@bi for m,bi in zip(world(loc),binds)],1)[:,:,:3,:].transpose(0,1,3,2)   # frame, bone, column, xyz
    clips.append((f,FPS)); poses.append(M.astype('<f4')); names.append(a.get('name','?'))
V, I = np.vstack(V), np.concatenate(I)
with open(out,'wb') as o:
    o.write(b'BRIG'+struct.pack('<5I',len(V),len(I),len(bones),len(clips),len(P)))
    for p in P: o.write(struct.pack('<3I',*p))
    for c in clips: o.write(struct.pack('<2I',*c))
    o.write(V.tobytes()); o.write(I.tobytes())
    for m in poses: o.write(m.tobytes())
print(len(V),'points',len(I)//3,'triangles',len(bones),'bones',len(P),'parts')
for q,(n,(f,_)) in enumerate(zip(names,clips)): print(q,n,f,'frames',round(f/FPS,2),'s')
