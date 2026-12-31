"""fxlib: transitions, titles and finishing for The Edit. Every function is a pure function of its inputs, so any frame can be made on its own.
Pictures are float32 RGB 0..1 at 1920x1080. p runs 0..1 through a transition from picture A to picture B.
The title font is anton.ttf from the engine. It is found by itself inside this repository; anywhere else set EDIT_FONT to a font file. Needs numpy, opencv-python and pillow."""
import numpy as np, cv2, functools, os, sys
from PIL import Image, ImageDraw, ImageFont
W,H=1920,1080
YY,XX=np.mgrid[0:H,0:W].astype(np.float32)
cv2.setNumThreads(2)
def ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def lerp(a,b,t): return a+(b-a)*t
def warp(img,mx,my,border=cv2.BORDER_REFLECT_101): return cv2.remap(img,mx.astype(np.float32),my.astype(np.float32),cv2.INTER_LINEAR,borderMode=border)
def affine(img,scale=1.0,rot=0.0,dx=0.0,dy=0.0,cx=W/2,cy=H/2,border=cv2.BORDER_REFLECT_101):
    M=cv2.getRotationMatrix2D((cx,cy),rot,scale); M[0,2]+=dx; M[1,2]+=dy
    return cv2.warpAffine(img,M,(W,H),flags=cv2.INTER_CUBIC if scale<1.6 else cv2.INTER_LANCZOS4,borderMode=border)
@functools.lru_cache(16)
def fbm(seed,cell=220,octaves=6):
    r=np.random.default_rng(seed); out=np.zeros((H,W),np.float32); a=1.0; t=0
    for o in range(octaves):
        c=max(3,cell/2**o); g=r.random((int(H/c)+3,int(W/c)+3),dtype=np.float32); out+=a*cv2.resize(g,(int(g.shape[1]*c),int(g.shape[0]*c)),interpolation=cv2.INTER_CUBIC)[:H,:W]; t+=a; a*=.55
    out/=t; s=np.sort(out[::8,::8].ravel()); return np.interp(out,s,np.linspace(0,1,len(s))).astype(np.float32)
def add_glow(img,layer,sig=14,gain=1.0):
    s=cv2.resize(layer,(W//4,H//4),interpolation=cv2.INTER_AREA); g=cv2.GaussianBlur(s,(0,0),sig/4)+.5*cv2.GaussianBlur(s,(0,0),sig); return img+layer+gain*cv2.resize(g,(W,H),interpolation=cv2.INTER_LINEAR)
def zoomblur(img,amt,cx=W/2,cy=H/2,n=9):
    if amt<.004: return img
    o=np.zeros_like(img)
    for i in range(n): o+=affine(img,1+amt*i/(n-1),0,cx=cx,cy=cy)
    return o/n
# ---------------------------------------------------------------- transitions
def ash(A,B,p,seed=1,wind=(.35,-1.0)):
    """A burns: a glowing edge eats it, and what burned lifts off as embers and flakes of its own colour."""
    n=fbm(seed); lean=(XX/W*wind[0]+(1-YY/H)*.35)/(wind[0]+.35); f=.62*n+.38*lean; th=-0.06+1.14*p; d=f-th
    left=ss(0,.012,d)[...,None]; char=ss(.012,.085,d)[...,None]; a=A*(char*.92+.08)
    heat=np.clip(1-np.abs(d-.010)/.022,0,1)**2; core=np.clip(1-np.abs(d-.004)/.008,0,1)**2
    o=B*(1-left)+a*left; fire=np.stack([heat*1.5+core*1.4,heat*.42+core*.95,heat*.06+core*.45],-1).astype(np.float32)
    r=np.random.default_rng(seed+77); N=5200; x0=r.random(N)*W; y0=r.random(N)*H; b=f[np.minimum(y0.astype(int),H-1),np.minimum(x0.astype(int),W-1)]
    age=(th-b); ok=(age>0)&(age<.42); x0,y0,age=x0[ok],y0[ok],age[ok]; z=r.random(N)[ok]; q=r.random(N)[ok]*6.28; u=age/.42
    x=x0+(wind[0]*620*u+70*u*np.sin(q+u*9)+40*np.sin(y0*.011+u*5)); y=y0+wind[1]*(420+520*z)*u*u-60*u+34*np.sin(q*2+u*7); s=(1.2+6.5*z**3)*(1-u)**.6
    fl=np.zeros((H,W,3),np.float32); al=np.zeros((H,W),np.float32); em=np.zeros((H,W,3),np.float32)
    for i in np.argsort(z):
        if not(0<=x[i]<W and 0<=y[i]<H) or s[i]<.5: continue
        c=(int(x[i]*8),int(y[i]*8)); w=q[i]+u[i]*14
        if s[i]>2.6:
            t=np.array([[np.cos(w+k)*s[i]*m,np.sin(w+k)*s[i]*m*abs(np.cos(w*.7))] for k,m in((0,1.5),(1.7,1.0),(3.0,1.4),(4.5,.8))]); poly=((t+[x[i],y[i]])*8).astype(np.int32); col=A[int(y0[i]),int(x0[i])]*max(0,.55-u[i]*.5)+np.array([.9,.25,.03])*max(0,.5-u[i])
            cv2.fillConvexPoly(fl,poly,tuple(float(v) for v in col),cv2.LINE_AA,3); cv2.fillConvexPoly(al,poly,1.0,cv2.LINE_AA,3)
        else:
            k=(1-u[i])**1.5*2.2; cv2.circle(em,c,int(max(.7,s[i]*.75)*8),tuple(float(h*k) for h in(1.0,.38,.07)),-1,cv2.LINE_AA,3)
    o=o*(1-al[...,None])+fl; return add_glow(o,fire+em,18,1.1)
def slash(A,B,p,ang=-24,seed=1,at=.5):
    """One cut: a line of light crosses, then the two halves of A slide apart along it."""
    t=np.deg2rad(ang); dx,dy=np.cos(t),np.sin(t); nx,ny=-dy,dx; cx,cy=W*at,H*.5; side=(XX-cx)*nx+(YY-cy)*ny; al=(XX-cx)*dx+(YY-cy)*dy
    line=np.clip(p/.26,0,1); gap=np.clip((p-.26)/.74,0,1); g=gap**2.2; off=g*980; sl=g*420; o=B.copy(); o=zoomblur(B,.10*(1-gap)) if gap>0 else o
    for s in(1,-1):
        mx=XX-nx*off*s-dx*sl*s; my=YY-ny*off*s-dy*sl*s; sd=(mx-cx)*nx+(my-cy)*ny; m=np.clip(sd*s+.5,0,1)*(1.0 if gap>0 else 1); lay=warp(A,mx,my); inside=((mx>=0)&(mx<W)&(my>=0)&(my<H)).astype(np.float32); m=(m*inside)[...,None]; edge=np.exp(-np.clip(sd*s,0,None)/(5+20*gap))[...,None]*m
        o=o*(1-m)+lay*m+edge*np.array([1.6,1.25,1.0])*(1-gap)
    if gap<=0: o=A.copy()
    L=np.exp(-(side/(2.2+5*(1-line)))**2)*ss(0,60,(line*2.3-1.15)*W-al)*(1-ss(.0,.5,gap)); return add_glow(o,(L[...,None]*np.array([1.9,1.7,1.5])).astype(np.float32),26,1.6)
@functools.lru_cache(8)
def shards(seed,cx,cy,n=90):
    r=np.random.default_rng(seed); a=r.random(n)*6.283; d=(r.random(n)**1.7)*1500+20; pts=np.stack([cx+np.cos(a)*d,cy+np.sin(a)*d],1); pts=pts[(pts[:,0]>-200)&(pts[:,0]<W+200)&(pts[:,1]>-200)&(pts[:,1]<H+200)]
    sd=cv2.Subdiv2D((-400,-400,W+800,H+800)); [sd.insert((float(x),float(y))) for x,y in pts]; f,c=sd.getVoronoiFacetList([]); return [(np.clip(q,(-60,-60),(W+60,H+60)).astype(np.float32),c[i]) for i,q in enumerate(f)]
def smash(A,B,p,cx=W/2,cy=H/2,seed=3):
    """The picture is glass: it breaks where it was hit and the pieces fall past the lens."""
    if p<=.02: return A
    o=zoomblur(B,.16*(1-p)**2,cx,cy); r=np.random.default_rng(seed); P=shards(seed,cx,cy); q=[]
    for f,c in P:
        d=np.hypot(c[0]-cx,c[1]-cy); t=max(0,p*1.35-d/5200); q.append((r.random(),r.random(3)*2-1,f,c,d,t))
    for z,v,f,c,d,t in sorted(q,key=lambda e:e[0]):
        k=1+t*t*(1.2+2.6*z)+t*.12; rx=v[0]*3.2*t; ry=v[1]*3.2*t; rz=v[2]*1.6*t; ux,uy=(c[0]-cx)/(d+1),(c[1]-cy)/(d+1); px=c[0]+ux*760*t*(.5+z); py=c[1]+uy*560*t*(.5+z)+900*t*t
        l=f-np.array(c,np.float32); X=l[:,0]*np.cos(ry); Zz=l[:,0]*np.sin(ry); Y=l[:,1]*np.cos(rx); Zz=Zz+l[:,1]*np.sin(rx); w=k/(1+Zz/1700); X,Y=(X*np.cos(rz)-Y*np.sin(rz))*w,(X*np.sin(rz)+Y*np.cos(rz))*w; g=np.stack([X+px,Y+py],1).astype(np.float32)
        if len(f)<4 or (1+Zz/1700).min()<.12: continue
        i=[0,len(f)//4,len(f)//2,3*len(f)//4]
        x0,y0=np.floor(g.min(0)).astype(int)-2; x1,y1=np.ceil(g.max(0)).astype(int)+2; x0,y0=max(x0,0),max(y0,0); x1,y1=min(x1,W),min(y1,H)
        if x1-x0<3 or y1-y0<3: continue
        M,_=cv2.findHomography(f,g); 
        if M is None: continue
        T=np.array([[1,0,-x0],[0,1,-y0],[0,0,1]],float); lay=cv2.warpPerspective(A,T@M,(x1-x0,y1-y0),flags=cv2.INTER_LINEAR,borderMode=cv2.BORDER_REPLICATE); m=np.zeros((y1-y0,x1-x0),np.float32); poly=((g-[x0,y0])*16).astype(np.int32); cv2.fillPoly(m,[poly],1.0,cv2.LINE_AA,4)
        rim=np.zeros_like(m); cv2.polylines(rim,[poly],True,1.0,2,cv2.LINE_AA,4); glint=.75+.5*max(0,np.cos(rx*1.7+ry+v[0]*2)); m=m[...,None]*float(1-ss(.82,1,p)); s=o[y0:y1,x0:x1]; s[:]=s*(1-m)+(lay*glint+rim[...,None]*np.array([.75,.85,1.0])*.55)*m
    return o
def cards(A,B,p,hist,seed=2):
    """Frames tear loose from the film: the last pictures of A fly at the lens as cards while B arrives behind them."""
    o=zoomblur(affine(B,lerp(1.35,1,1-(1-p)**3)),.14*(1-p)**2)*(.35+.65*ss(0,.5,p)); r=np.random.default_rng(seed); n=len(hist); base=float(1-ss(.0,.10,p))
    for i in range(n):
        im=hist[i]; v=r.random(6)*2-1; t=float(np.clip(p*1.45-.45*(n-1-i)/n,0,1)); e=t**1.7
        if i==n-1 and t<=0: pass
        q=1-(1-t)**2.6; a0=6.283*(i*.382+v[5]*.06); z=lerp(1.0,.34+.10*v[3],min(1,q*1.15)); ang=v[2]*70*e+v[0]*10*q; ry=v[0]*1.5*e; rx=v[1]*1.0*e; rad=(150*q+1650*t**3); px=W/2+np.cos(a0+t*1.1)*rad*1.15; py=H/2+np.sin(a0+t*1.1)*rad*.72
        c=np.array([[-W/2,-H/2],[W/2,-H/2],[W/2,H/2],[-W/2,H/2]],np.float32); X=c[:,0]*np.cos(ry); Zz=c[:,0]*np.sin(ry)+c[:,1]*np.sin(rx); Y=c[:,1]*np.cos(rx); w=z/(1+Zz/2600); a=np.deg2rad(ang); g=np.stack([(X*np.cos(a)-Y*np.sin(a))*w+px,(X*np.sin(a)+Y*np.cos(a))*w+py],1).astype(np.float32)
        M=cv2.getPerspectiveTransform((c+[W/2,H/2]).astype(np.float32),g); fr=im.copy(); b=int(26*min(1,e*5)); 
        if b: fr[:b]=fr[-b:]=.93; fr[:,:b]=fr[:,-b:]=.93
        lay=cv2.warpPerspective(fr,M,(W,H),flags=cv2.INTER_LINEAR); m=cv2.warpPerspective(np.ones((H,W),np.float32),M,(W,H)); sh=cv2.GaussianBlur(cv2.resize(m,(W//8,H//8)),(0,0),5); sh=cv2.resize(np.roll(sh,3,0),(W,H)); k=float(1-ss(.86,1,p)); o=o*(1-.45*sh[...,None]*k*min(1,e*4)); m=m[...,None]*k; o=o*(1-m)+lay*m
    return o
def ring(A,B,p,a,b,spin=50):
    """Match morph on a round thing: circle a=(x,y,r) in A becomes circle b in B."""
    q=ss(0,1,p); x,y=lerp(a[0],b[0],q),lerp(a[1],b[1],q); R=a[2]*(b[2]/a[2])**q
    def fit(I,c,rot):
        k=R/c[2]; t=np.deg2rad(rot); X,Y=XX-x,YY-y; d=np.sqrt(X*X+Y*Y)/R; s=np.exp(-d*.55)*t; cs,sn=np.cos(s),np.sin(s); return warp(I,(X*cs-Y*sn)/k+c[0],(X*sn+Y*cs)/k+c[1])
    fa=fit(A,a,spin*q); fb=fit(B,b,-spin*(1-q)); d=np.sqrt((XX-x)**2+(YY-y)**2)/R; n=fbm(5,160)-.5; m=ss(-.18,.18,(q*2.9-.35)-np.abs(d-1)*.75+n*.35)[...,None]
    edge=np.exp(-((d-1)/.035)**2)*np.sin(np.pi*q)**2*.45; return add_glow(fa*(1-m)+fb*m,(edge[...,None]*np.array([1.0,.55,.22])).astype(np.float32),24,.8)
def melt(A,B,p,k=1.0):
    """Liquid morph: both pictures are pulled towards each other's shapes while they trade places."""
    g=lambda I:cv2.GaussianBlur(cv2.resize((np.clip(I,0,1)*255).astype(np.uint8),(240,135),interpolation=cv2.INTER_AREA)[...,1],(0,0),3)
    D=cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM); fw=D.calc(g(A),g(B),None); bw=D.calc(g(B),g(A),None); S=W/240
    up=lambda f:cv2.resize(cv2.GaussianBlur(f,(0,0),4),(W,H),interpolation=cv2.INTER_CUBIC)*S*k
    fw,bw=up(fw),up(bw); q=ss(0,1,p); n=fbm(9,300)-.5; a=warp(A,XX-fw[...,0]*q+n*260*q,YY-fw[...,1]*q-n*200*q); b=warp(B,XX-bw[...,0]*(1-q)-n*260*(1-q),YY-bw[...,1]*(1-q)+n*200*(1-q)); m=ss(.0,1.0,(q-.5)*2.2+.5+n*.9)[...,None]; return a*(1-m)+b*m
def whip(A,B,p,dx=1):
    """The lens is thrown sideways: A leaves, B arrives, both smeared along the move."""
    e=ss(0,1,p); sp=np.sin(np.pi*p); I=np.concatenate([A,B],1) if dx>0 else np.concatenate([B,A],1); o=np.zeros_like(A); n=14
    for i in range(n):
        x=(e+sp*.16*(i/(n-1)-.5))*W; x=x if dx>0 else W-x; o+=warp(I,XX+np.clip(x,0,W),YY) if False else cv2.remap(I,(XX+np.float32(np.clip(x,0,W-1))),YY,cv2.INTER_LINEAR,borderMode=cv2.BORDER_REPLICATE)
    return o/n
# ---------------------------------------------------------------- impact, type, finish
def impact(I,mode=0,cx=W/2,cy=H/2,seed=0):
    """One drawn frame on a hit: two tones, ink and speed lines."""
    g=cv2.GaussianBlur(I@np.array([.3,.55,.15],np.float32),(0,0),1.6); t=np.quantile(g[::8,::8],.72); m=ss(t*.92,t*1.08,g); r=np.random.default_rng(seed); a=np.arctan2(YY-cy,XX-cx); d=np.hypot(XX-cx,YY-cy); k=r.random(720).astype(np.float32); v=k[((a+np.pi)/(2*np.pi)*719).astype(int)]; ray=(v>.80)*ss(300+500*v,900,d); m=np.clip(m*(1-ray)+ray*(1-m),0,1)[...,None]
    c=[((.02,.02,.025),(.97,.96,.93)),((.96,.95,.92),(.015,.015,.02)),((.02,.0,.005),(.95,.06,.05))][mode]; return (np.array(c[0])*(1-m)+np.array(c[1])*m).astype(np.float32)
@functools.lru_cache(64)
def title_font():
    here=os.path.dirname(os.path.abspath(__file__)); repo=os.path.join(here,'..','..','..')
    for f in (os.environ.get('EDIT_FONT',''),'anton.ttf',repo+'/.work/engine/assets/fonts/anton.ttf',repo+'/upstream/assets/fonts/anton.ttf'):
        if f and os.path.exists(f): return f
    sys.exit('No title font found. Set EDIT_FONT to a .ttf file, for example assets/fonts/anton.ttf in the engine folder.')
def glyphs(txt,size,track=0,shear=.18,font=None):
    font=font or title_font(); f=ImageFont.truetype(font,size*2); w=sum(f.getlength(c)+track*2 for c in txt)-track*2; im=Image.new('L',(int(w+size*1.2),int(size*3.2)),0); d=ImageDraw.Draw(im); x=size*.6
    for c in txt: d.text((x,size*.35),c,font=f,fill=255); x+=f.getlength(c)+track*2
    a=np.asarray(im,np.float32)/255; h,w=a.shape; M=np.float32([[1,-shear,shear*h/2],[0,1,0]]); a=cv2.warpAffine(a,M,(w,h)); ys,xs=np.where(a>.02); a=a[ys.min():ys.max()+1,xs.min():xs.max()+1]; return cv2.resize(a,(a.shape[1]//2,a.shape[0]//2),interpolation=cv2.INTER_AREA)
def slam(I,txt,age,left,size=330,y=H/2,x=W/2,fill=(.97,.95,.92),hot=(1.0,.10,.04),track=6,behind=None,seed=0):
    """Type that hits: it lands in three frames, shakes the picture, holds with a crawl of heat, and is torn off."""
    g=glyphs(txt,size,track); inn=np.clip(age/3,0,1); out=np.clip(1-left/3,0,1); sc=lerp(2.6,1.0,1-(1-inn)**3)*(1+.0035*min(age,15)+.0008*max(age-15,0))*(1+out*.9); h,w=g.shape; fit=min(1,1700/w); sc*=fit; r=np.random.default_rng(seed*999+int(age)); j=(1-inn)*0+np.exp(-max(0,age-2)/3)*13; jx,jy=(r.random(2)*2-1)*j; M=np.float32([[sc,0,x-w*sc/2+jx],[0,sc,y-h*sc/2+jy]])
    m=cv2.warpAffine(g,M,(W,H),flags=cv2.INTER_AREA if sc<1 else cv2.INTER_CUBIC); 
    if inn<1 or out>0: m=zoomblur(m[...,None].repeat(3,2),.22*max(1-inn,out),x,y)[...,0]
    a=np.clip(m,0,1)*(1-out*.6); 
    if behind is not None: a=a*(1-behind)
    n=fbm(31+seed,90); scr=(np.modf(n*37)[0]>.965)*(n>.42); grad=np.clip((YY-(y-h*sc/2))/(h*sc+1),0,1); col=np.array(fill)*(1.04-.42*grad[...,None]**1.6)*(1-.55*scr[...,None]); hotm=np.clip(1-np.abs(n-(.15+age*.02))/.03,0,1)[...,None]*.9; col=col*(1-hotm)+np.array(hot)*2.0*hotm
    sh=cv2.GaussianBlur(cv2.resize(np.roll(a,10,0),(W//4,H//4)),(0,0),6); sh=cv2.resize(sh,(W,H)); o=I*(1-.62*sh[...,None]); ed=np.roll(a,(5,7),(0,1)); o=o*(1-ed[...,None])+np.array(hot)*.75*ed[...,None]; return (o*(1-a[...,None])+col*a[...,None]).astype(np.float32)
@functools.lru_cache(4)
def _grain(k): return np.random.default_rng(900+k).normal(0,1,(H,W,1)).astype(np.float32)
VIG=(1-.30*ss(.55,1.25,np.hypot((XX-W/2)/(W/2),(YY-H/2)/(H/2))))[...,None]
def finish(I,k,punch=0.0,shake=(0,0),ca=0.0,grain=.016,hal=.16):
    if punch or shake[0] or shake[1]: I=affine(I,1+punch+.012*(abs(shake[0])+abs(shake[1])>0),shake[0]*.05,shake[0],shake[1])
    if ca>.2: I=np.stack([affine(I[...,0],1+ca/W*2),I[...,1],affine(I[...,2],1-ca/W*2+0.0)],-1)
    s=cv2.resize(I,(W//4,H//4),interpolation=cv2.INTER_AREA); br=np.clip(s-.72,0,2); g=cv2.GaussianBlur(br,(0,0),5)+.7*cv2.GaussianBlur(br,(0,0),18); I=I+cv2.resize(g,(W,H))*np.array([1.0,.55,.38],np.float32)*hal*3; I=I*VIG; I=np.clip(I,0,None); I=I/(1+np.clip(I-.82,0,None)*.75); l=(I@np.array([.3,.55,.15],np.float32))[...,None]; I=l+(I-l)*1.10; I=np.clip(I,0,1); I=I*I*(3-2*I)*.35+I*.65
    return np.clip(I+_grain(k%4)*grain*(.35+1.0*np.sqrt(np.clip(l,0,1))*(1-np.clip(l,0,1))),0,1).astype(np.float32)
