"""motion.py DIR [cuts in frames,..]: repeats, near-freezes, flicker, flashes, black frames in a folder of f*.png"""
import sys
if __name__=='__main__' and len(sys.argv)<2: sys.exit(__doc__)
import sys,glob,re,numpy as np
from PIL import Image
d=sys.argv[1]; cuts=[int(x) for x in sys.argv[2].split(',')] if len(sys.argv)>2 and sys.argv[2] else []
fs=sorted(glob.glob(d+'/f*.png'),key=lambda p:int(re.findall(r'f(\d+)\.png',p)[0])); ns=[int(re.findall(r'f(\d+)\.png',p)[0]) for p in fs]
from concurrent.futures import ThreadPoolExecutor
import cv2;cv2.setNumThreads(1)
rd=lambda p:cv2.resize(cv2.imread(p,cv2.IMREAD_REDUCED_COLOR_4),(160,90),interpolation=cv2.INTER_AREA)[...,::-1].astype(np.float32)/255
A=list(ThreadPoolExecutor(12).map(rd,fs))
A=np.array(A); Y=A@np.array([.2126,.7152,.0722]); m=Y.mean((1,2)); df=np.abs(np.diff(A,axis=0)).mean((1,2,3))
gap=[ns[i] for i in range(1,len(ns)) if ns[i]!=ns[i-1]+1]
print(len(fs),'frames',ns[0],'-',ns[-1],'gaps',gap[:9]); print('repeats',[ns[i+1] for i in range(len(df)) if df[i]<1e-5][:20])
run=0; low=[]
for i in range(len(df)):
    if df[i]<0.0012: run+=1
    else:
        if run>=8: low.append((ns[i-run],run))
        run=0
if run>=8: low.append((ns[-1]-run,run))
print('almost still >=8 frames',low[:20]); print('dark mean<0.012:',[ns[i] for i in range(len(m)) if m[i]<0.012][:30])
big=[(ns[i+1],round(float(df[i]),3)) for i in range(1,len(df)-1) if df[i]>0.05 and df[i]>3*max(df[i-1],df[i+1])]
print('single jumps',big[:40]); print('not at a cut',[b for b in big if min([abs(b[0]-c) for c in cuts] or [99])>1][:40])
# spikes: frame differs from both neighbours while neighbours agree (flicker)
sp=[ns[i] for i in range(1,len(A)-1) if min(df[i-1],df[i])>0.02 and np.abs(A[i+1]-A[i-1]).mean()<0.5*min(df[i-1],df[i])]
print('one-frame odd ones',sp[:40])
# flashes: area share with luminance change >10% up then down (pairs) per second
L=Y; ext=[]
for i in range(1,len(L)):
    up=((L[i]-L[i-1]>.1)&(np.minimum(L[i],L[i-1])<.8)).mean(); dn=((L[i-1]-L[i]>.1)&(np.minimum(L[i],L[i-1])<.8)).mean(); ext.append(1 if up>.25 else -1 if dn>.25 else 0)
ev=[]; last=0
for i,e in enumerate(ext):
    if e and e!=last: ev.append((ns[i+1],e)); last=e
bad=[f for f,_ in ev if sum(1 for g,_ in ev if f<=g<f+24)>6]
print('flash changes',ev[:30],'too many from',bad[:9])
