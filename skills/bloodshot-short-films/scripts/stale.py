"""stale.py SPEC FILM a b : which pictures of the edit SPEC show pictures a..b of FILM. Delete those after you rendered a..b again, then run edit.py."""
import sys
if __name__=='__main__' and len(sys.argv)<5: sys.exit(__doc__)
import sys,importlib,numpy as np,os
os.environ['CLEAN']='1'
sys.path[:0]=[os.path.dirname(os.path.abspath(__file__)),os.getcwd()]
import edit as e
m,F,a,b=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]); Z=np.zeros((8,8,3),np.float32); R=set()
def pic(f,i): R.add((f,int(i))); return Z
def between(f,x):
    i=int(np.floor(x+1e-4)); r=x-i
    if r<=.94: pic(f,i)
    if r>=.06: pic(f,i+1)
    return Z
e.pic=pic; e.between=between; e.affine=lambda I,*k,**q:I; e.finish=lambda I,*k,**q:I; e.zoomblur=lambda I,*k,**q:I; e.impact=lambda I,*k,**q:I
for n in('ash','slash','smash','cards','ring','melt','whip'): setattr(e,n,lambda A,B,p,**q:A)
def rng(l):
    o=[]
    for i in sorted(l):
        if o and i==o[-1][1]+1: o[-1][1]=i
        else: o.append([i,i])
    return o
M=importlib.import_module(m); hit=[]
for k in range(int(M.SHOTS[-1][0]*M.BPF)):
    R.clear(); e.frame(M.SHOTS,k,M.BPF)
    if any(f==F and a<=i<=b for f,i in R): hit.append(k)
print(len(hit),'edit pictures:',rng(hit))
