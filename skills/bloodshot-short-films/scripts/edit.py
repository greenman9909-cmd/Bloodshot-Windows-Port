"""edit.py SPEC FRAMES OUT [from to] [--sheet STEP COLS] : makes an edit frame by frame from numbered pictures.
SPEC.py (in the current folder) holds BPF (output frames per beat, 1 if the times are already frames) and SHOTS. FRAMES/<film>/f0.png, f1.png, ... are the rendered pictures.
Shot: (beat, film, a, b, {options}) shows film frames a..b until the next shot's beat; a > b plays backwards. The last line of SHOTS is (end beat, (beat, beats, title, size, y), ...).
Options: ease (fast, ramp, snap), t=(transition, beats, args) into this shot, punch, shake, zoom, hit=[(beat, mode)] impact picture, via=[(beat, frame)] picture that must land on a moment, fade, style.
--cuts prints the first picture of every shot (for vertical.py) and makes nothing. CLEAN=1 leaves the titles out. STRICT=1 only uses finished final pictures and leaves a frame out when one is missing (run it again later). J = worker count.
Finished pictures are kept, so it can be stopped and started again. After you change a shot, delete the output pictures that use it (stale.py lists them)."""
import sys
if __name__=='__main__' and len(sys.argv)<4: sys.exit(__doc__)
import sys,os,importlib,subprocess,json,time,shutil; sys.path[:0]=[os.path.dirname(os.path.abspath(__file__)),os.getcwd()]
from fxlib import *; from concurrent.futures import ProcessPoolExecutor
E=os.environ.get('EDIT_FRAMES','frames')+'/'; STRICT=bool(os.environ.get('STRICT'))
@functools.lru_cache(24)
def pic(film,i):
    if STRICT:                                              # only final pictures, and only when they are completely written
        f=f'{E}{film}/f{i}.png'
        if not os.path.exists(f) or time.time()-os.path.getmtime(f)<15: raise FileNotFoundError(f)
    for d in (film,'prev_'+film):                             # previews stand in until the final picture exists
        if d and os.path.exists(f:=f'{E}{d}/f{i}.png'):
            x=cv2.imread(f)
            if x is not None:
                if x.shape[1]!=W: x=cv2.resize(x,(W,H),interpolation=cv2.INTER_CUBIC)
                return cv2.cvtColor(x,cv2.COLOR_BGR2RGB).astype(np.float32)/255
    x=np.full((H,W,3),20,np.uint8); cv2.putText(x,f'{film} {i}',(500,560),0,4,(180,50,50),6); return x.astype(np.float32)/255
def between(film,x):
    """A picture at any fractional frame: neighbours are moved along their own motion and mixed."""
    i=int(np.floor(x+1e-4)); f=x-i
    if f<.06: return pic(film,i)
    if f>.94: return pic(film,i+1)
    a,b=pic(film,i),pic(film,i+1); g=lambda I:(cv2.cvtColor(cv2.resize(I,(960,540),interpolation=cv2.INTER_AREA),cv2.COLOR_RGB2GRAY)*255).astype(np.uint8); ga,gb=g(a),g(b)
    if np.abs(ga.astype(int)-gb).mean()>34: return a if f<.5 else b
    D=cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM); fw=cv2.resize(D.calc(ga,gb,None),(W,H))*2; bw=cv2.resize(D.calc(gb,ga,None),(W,H))*2
    return warp(a,XX-fw[...,0]*f,YY-fw[...,1]*f)*(1-f)+warp(b,XX-bw[...,0]*(1-f),YY-bw[...,1]*(1-f))*f
def curve(e,u):
    if e=='fast': return 1-(1-u)**2.2          # lands on speed, then drinks the moment
    if e=='ramp': return .5*u+.5*(4*u**3 if u<.5 else 1-(-2*u+2)**3/2)
    if e=='snap': w=2*u-1; return .55*u+.45*(w**3+1)/2
    return u
def shot(S,n,F):
    s=S[n]; a,b=s[2],s[3]; st=s[0]*F; en=S[n+1][0]*F; o=s[4] if len(s)>4 else {}; return s,o,a,b,st,en
def picture(S,n,k,F):
    s,o,a,b,st,en=shot(S,n,F); L=en-st; u=np.clip((k-st)/max(1,L),-.4,1.4); f=lambda u:a+(b-a)*(curve(o.get('ease','line'),u) if 0<=u<=1 else u if o.get('ease','line')=='line' else (curve(o['ease'],np.clip(u,0,1))+(u-np.clip(u,0,1))*.8))
    if 'via' in o: P=[(0,a)]+list(o['via'])+[(L,b)]; f=lambda u:float(np.interp(u*L,[p[0] for p in P],[p[1] for p in P])) if 0<=u<=1 else a+(P[1][1]-a)/P[1][0]*u*L if u<0 else b+(b-P[-2][1])/(L-P[-2][0])*(u-1)*L   # an impact keeps its picture
    x,y=f(u),f(u+1/max(1,L)); lo,hi=min(a,b),max(a,b); x=float(np.clip(x,lo,max(lo,hi-1))); y=float(np.clip(y,lo,max(lo,hi-1))); sp=abs(y-x)
    if sp>1.45: m=min(6,int(np.ceil(sp))); I=sum(pic(s[1],int(round(x+(y-x)*j/m*.8))) for j in range(m))/m
    else: I=between(s[1],x)
    if o.get('flip'): I=I[:,::-1]
    z=o.get('zoom',(1.0,1.045)); q=float(np.clip(u,0,1)); return affine(I,lerp(z[0],z[1],q),o.get('roll',0)*(q-.5),cx=o.get('cx',W/2),cy=o.get('cy',H/2))
def frame(S,k,F):
    n=max(i for i in range(len(S)-1) if S[i][0]*F<=k+1e-6); s,o,a,b,st,en=shot(S,n,F); I=picture(S,n,k,F)
    nx=S[n+1][4] if n+1<len(S)-1 and len(S[n+1])>4 else {}; tr=None
    # a transition straddles its cut: 45 % before the beat, the rest after it
    if 't' in o and (k-st)<o['t'][1]*F*.55: tr=(n-1,n,o['t'],st)
    elif 't' in nx and (en-k)<=nx['t'][1]*F*.45: tr=(n,n+1,nx['t'],en)
    if tr:
        i,j,t,c=tr; p=float(np.clip((k-(c-t[1]*F*.45))/(t[1]*F),0,1)); A=picture(S,i,min(k,c+t[1]*F),F) if j==n else I; B=I if j==n else picture(S,j,k,F); ar=t[2] if len(t)>2 else {}
        if t[0]=='cards': ar=dict(ar,hist=[picture(S,i,min(k,c)-4*q,F) for q in range(8,-1,-1)])
        I={'ash':ash,'slash':slash,'smash':smash,'cards':cards,'ring':ring,'melt':melt,'whip':whip}[t[0]](np.clip(A,0,1).astype(np.float32),np.clip(B,0,1).astype(np.float32),p,**ar)
    age=k-st; r=np.random.default_rng(k); P=o.get('punch',.05); pu=P*np.exp(-age/2.4) if not(tr and tr[2][0] in('ash','melt','ring')) else 0; sh=o.get('shake',0); amp=sh*np.exp(-age/5); ca=1.2+9*np.exp(-age/2.2)*(P>0)
    for bt,md in o.get('hit',[]):
        d=k-round((s[0]+bt)*F)
        if d==0 and md is not None: I=impact(np.clip(I,0,1).astype(np.float32),md,seed=k)
        if d>=0: pu+=.09*np.exp(-d/2.6); amp+=22*np.exp(-d/3.2); ca+=10*np.exp(-d/2.5)
    sx,sy=(r.random(2)*2-1)*amp
    if pu>.02: I=zoomblur(I,min(.10,pu*.7))
    fin=finish(I.astype(np.float32),k,pu,(float(sx),float(sy)),ca)
    for q in ([] if os.environ.get('CLEAN') else S[-1][1:]):                                    # titles sit over the finished picture, in film beats
        bt,ln,tx,sz,y=q[:5]; t0,t1=round(bt*F),round((bt+ln)*F)
        if t0<=k<t1: fin=slam(fin,tx,k-t0,t1-k,sz,y*H,seed=len(tx),**(q[5] if len(q)>5 else {}))
    if o.get('fade'): fin=fin*np.clip((en-k)/(o['fade']*F),0,1)
    return np.clip(fin,0,1)
def job(a):
    m,k,out,small=a; M=importlib.import_module(m)
    if not small:
        o=f'{out}/f{k:05d}.png'
        if os.path.exists(o) and os.path.getsize(o)>1000: return k,1
    try: return make(a,M)
    except FileNotFoundError: return k,0
def make(a,M):
    m,k,out,small=a; I=(frame(M.SHOTS,k,M.BPF)[...,::-1]*255+.5).astype(np.uint8)
    if small: return k,cv2.resize(I,small,interpolation=cv2.INTER_AREA)
    cv2.imwrite(f'{out}/f{k:05d}.png',I,[cv2.IMWRITE_PNG_COMPRESSION,1]); return k,1
if __name__=='__main__':
    m,E,O=sys.argv[1:4]; os.environ['EDIT_FRAMES']=E; '--cuts' in sys.argv or os.makedirs(O,exist_ok=True); M=importlib.import_module(m); N=int(M.SHOTS[-1][0]*M.BPF); q=sys.argv[4:]; w=int(os.environ.get('J','6'))
    if '--cuts' in q: print(*[round(s[0]*M.BPF) for s in M.SHOTS[:-1]]); sys.exit()
    if '--sheet' in q:
        i=q.index('--sheet'); st,co=int(q[i+1]),int(q[i+2]); r=[int(x) for x in q[:i]]; a,b=(r+[0,N])[:2] if len(r)==2 else (0,N); sz=(1920//co,1080//co)
        with ProcessPoolExecutor(w) as x: R=list(x.map(job,[(m,k,None,sz) for k in range(a,b,st)]))
        L=[cv2.putText(I.copy(),str(k),(4,13),0,.42,(0,255,255),1) for k,I in R]
        while len(L)%co: L.append(L[0]*0)
        cv2.imwrite(f'{O}/{m}_sheet.jpg',np.vstack([np.hstack(L[i:i+co]) for i in range(0,len(L),co)]),[1,86]); print(len(R),'frames on the sheet of',N)
    else:
        a,b=(int(q[0]),int(q[1])) if len(q)>1 else (0,N); out=O
        with ProcessPoolExecutor(w) as x: R=list(x.map(job,[(m,k,out,None) for k in range(a,b)],chunksize=3))
        n=sum(v for _,v in R); print(n,'of',len(R),'pictures'); sys.exit(0 if n==len(R) else 4)
