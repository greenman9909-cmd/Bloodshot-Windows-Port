"""conform.py : re-times a finished cut to another song.
Cuts are pulled to beats, impacts to drum hits you can hear, and every sound effect follows its picture.
Song(file, pieces): pieces = [(from, to)] in song seconds, joined to one track. conform(SHOTS, old_bpf, segments, grid, song) -> new shots in output frames + a map old beat -> new second."""
import numpy as np,subprocess
from scipy.signal import stft
import os; FPS=30; R=48000; M=os.environ.get('MUSIC','')
class Song:
    def __init__(s,f,pieces,xf=.012):
        a=np.frombuffer(subprocess.run(['ffmpeg','-v','error','-i',f if os.path.isabs(f) else M+f,'-ar',str(R),'-ac','2','-f','f32le','-'],capture_output=True).stdout,np.float32).reshape(-1,2); s.pieces=pieces; out=np.zeros((0,2),np.float32); n=int(xf*R)
        for t0,t1 in pieces:
            q=a[int(round(t0*R)):int(round(t1*R))+n].copy()
            if len(out): w=np.sin(np.linspace(0,np.pi/2,n))[:,None]**2; out[-n:]=out[-n:]*(1-w)+q[:n]*w; out=np.vstack([out,q[n:]])
            else: out=q
        s.a=out; H=128; f_,t,Z=stft(out.mean(1),R,nperseg=1024,noverlap=1024-H,boundary=None); D=np.maximum(np.diff(np.log1p(30*np.abs(Z)),axis=1),0); b=lambda l,h:(lambda x:x/x.std())(D[(f_>=l)&(f_<h)].sum(0)); s.o=b(20,150)*1.3+b(150,2000)+b(2000,9000); s.t=(np.arange(len(s.o))*H+576)/R
        g=np.convolve(s.o,np.ones(1500)/1500,'same'); s.o=s.o/(g+1e-6)
    def at(s,t,w=.028): i=np.abs(s.t-t)<w; return float(s.o[i].max()) if i.any() else 0
    def edit(s,x):                                          # song second -> second in the joined track
        e=0
        for t0,t1 in s.pieces:
            if t0-1e-6<=x<=t1+1e-6: return e+x-t0
            e+=t1-t0
        raise ValueError(x)
def grid(parts):
    """parts=[(start, bpm, bars)] -> [(second, weight)] for every 16th: bar 1.3, beat 1, eighth .55, sixteenth .15"""
    return sorted({round(t0+k*15/b,5):(1.3 if k%16==0 else 1. if k%4==0 else .55 if k%2==0 else .15) for t0,b,n in parts for k in range(int(n*16)+1)}.items())
def src(s,x):                                               # source picture shown x of the way through a shot
    from edit import curve
    o=s[4] if len(s)>4 else {}; return s[2]+(s[3]-s[2])*curve(o.get('ease','line'),x)
def conform(SHOTS,F,segs,G,song,show=False):
    new=[];mp=[];S=[s for s in SHOTS]; G=[(t,w,min(song.at(t),6)/6) for t,w in G]
    for b0,b1,t0,t1 in segs:
        sh=[s for s in S if b0<=s[0]<b1]; ends=[s[0] for s in sh[1:]]+[b1]; ev=[]
        for i,s in enumerate(sh):
            ev.append((s[0],'cut',i))
            for h,m in (s[4] if len(s)>4 else {}).get('hit',[]):
                if h>0: ev.append((s[0]+h,'hit',i))
        k=(t1-t0)/(b1-b0); ev.sort(); old=np.array([e[0] for e in ev]+[b1]); tgt=t0+(old-b0)*k
        C=[[(t0,0)]]
        for j in range(1,len(ev)):
            hit=ev[j][1]=='hit'; c=[(t,-(.35*w+1.5*o if hit else w+.7*o)+(abs(t-tgt[j])/.30)**2*.5) for t,w,o in G if abs(t-tgt[j])<.62 and t0<t<t1]; assert c,(ev[j],tgt[j]); C.append(c)
        C.append([(t1,0)]); B=[[(0,-1)]]
        for j in range(1,len(C)):
            d0=tgt[j]-tgt[j-1]; row=[]
            for t,c in C[j]:
                b=(1e9,0)
                for i,(u,_) in enumerate(C[j-1]):
                    d=t-u
                    if d<.095: continue
                    v=B[j-1][i][0]+c+1.6*np.log(d/d0)**2
                    if v<b[0]: b=(v,i)
                row.append(b)
            B.append(row)
        i=0;T=[]
        for j in range(len(C)-1,-1,-1): T.append(C[j][i][0]); i=B[j][i][1]
        T=T[::-1]; mp.append((b0,b1,old,np.array(T)))
        for i,s in enumerate(sh):
            a=[T[j] for j,e in enumerate(ev) if e[1]=='cut' and e[2]==i][0]; o=dict(s[4]) if len(s)>4 else {}; L=ends[i]-s[0]; A=round(a*FPS)
            if 'hit' in o:
                hs=[]; via=[]
                for h,m in o['hit']:
                    if h>0: x=[T[j] for j,e in enumerate(ev) if e[1]=='hit' and e[2]==i and abs(e[0]-s[0]-h)<1e-6][0]; d=round(x*FPS)-A; via.append((d,float(src(s,h/L))))
                    else: d=0
                    hs.append((d,m))
                o['hit']=hs
                if via: o['via']=via
            if 't' in o: o['t']=(o['t'][0],o['t'][1]*F)+tuple(o['t'][2:])
            if 'fade' in o: o['fade']=o['fade']*F
            new.append((A,s[1],s[2],s[3],o))
            if show: print(f"{s[0]:6.1f} {s[1]:8s}{s[2]:5d}-{s[3]:<5d} {tgt[[j for j,e in enumerate(ev) if e[1]=='cut' and e[2]==i][0]]:7.2f} -> {a:7.2f} drum {song.at(a):.1f}", [(round((A+d)/FPS,2),round(song.at((A+d)/FPS),1)) for d,_ in o.get('hit',[])])
    def f(x):
        for b0,b1,o,T in mp:
            if b0-1e-6<=x<b1: return float(np.interp(x,o,T))
        return float(mp[-1][3][-1])
    return new,f
