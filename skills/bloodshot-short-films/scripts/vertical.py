"""vertical.py : an upright 1080x1920 version of a wide film that follows the action. It enlarges a crop, so it is a little softer than the film.
  vertical.py track FILM.mp4 WORK          finds the shots, guesses where the action is, writes WORK/keys.json and WORK/track0.jpg ...
  vertical.py make  FILM.mp4 WORK OUT.mp4  makes the video, copies the sound unchanged
Look at the track sheets: the green frame is what stays. Where it misses the subject, change "keys" of that shot in keys.json
([picture, centre in percent of the width], as many as needed) and set "auto" to false. Run track again to see it: shots with "auto": false are kept.
The shot finder misses cuts hidden in long transitions. If you have the edit list, write the first picture of every shot into WORK/cuts.txt:
  edit.py SPEC FRAMES OUT --cuts > WORK/cuts.txt"""
import sys
if __name__=='__main__' and (len(sys.argv)<4 or sys.argv[1] not in('track','make') or sys.argv[1]=='make' and len(sys.argv)<5): sys.exit(__doc__)
import json,os,subprocess,numpy as np,cv2
from concurrent.futures import ThreadPoolExecutor
W,H=240,135; CW=H*9/16; LO,HI=CW/2/W*100,100-CW/2/W*100
def probe(f):
    q=json.loads(subprocess.run(['ffprobe','-v','error','-select_streams','v:0','-show_entries','stream=width,height,r_frame_rate','-of','json',f],capture_output=True,text=True,check=True).stdout)['streams'][0]
    return q['width'],q['height'],q['r_frame_rate']
def small(f):
    p=subprocess.Popen(['ffmpeg','-v','error','-i',f,'-an','-vf',f'scale={W}:{H}:flags=area','-pix_fmt','bgr24','-f','rawvideo','-'],stdout=subprocess.PIPE); F=[]
    while len(b:=p.stdout.read(W*H*3))==W*H*3: F.append(np.frombuffer(b,np.uint8).reshape(H,W,3))
    return np.stack(F)
def cuts(F):                         # a cut changes the picture much more than the pictures around it do
    d=np.array([0]+[np.abs(F[i].astype(np.int16)-F[i-1]).mean() for i in range(1,len(F))]); c=[0]
    for i in range(1,len(F)):
        n=np.r_[d[max(1,i-4):i],d[i+1:i+5]]
        if d[i]>14 and d[i]>2.2*np.median(n) and i-c[-1]>=5: c.append(i)
    return c
def interest(F,first):               # fine detail, warm colour and movement, less at the top and bottom edge
    o=np.zeros((len(F),W),np.float32); pv=None
    for i,f in enumerate(F):
        y=f.mean(2).astype(np.float32); h=cv2.cvtColor(f,cv2.COLOR_BGR2HSV)
        e=np.abs(y-cv2.GaussianBlur(y,(0,0),5)); s=h[...,1]/255.*np.minimum(1,h[...,2]/90.)*(f[...,2]>f[...,0]); d=0*y if pv is None or i in first else np.abs(y-pv)
        m=e/(e.mean()+3)+.7*s/(s.mean()+.05)+.35*d/(d.mean()+2); m[:8]*=.4; m[-10:]*=.4; o[i]=m.mean(0); pv=y
    return o
def best(a):
    k=int(CW); s=np.convolve(a/a.mean(),np.ones(k)/k,'valid'); c=np.arange(len(s))+k/2
    return float(c[np.argmax(s*(.55+.45*np.exp(-((c-W/2)/70)**2)))])/W*100
def centres(S,n):
    X=np.full(n,50.)
    for s in S: r=np.arange(s['from'],s['to']); X[r]=np.interp(r,*zip(*s['keys']))
    return np.clip(X,LO,HI)
def track(film,work):
    os.makedirs(work,exist_ok=True); F=small(film); n=len(F); own=f'{work}/cuts.txt'; J=f'{work}/keys.json'
    c=sorted({0}|{int(x) for x in open(own).read().split() if int(x)<n}) if os.path.exists(own) else cuts(F)
    col=interest(F,set(c)); kept=[s for s in json.load(open(J)) if not s['auto']] if os.path.exists(J) else []; S=[]
    for a,b in zip(c,c[1:]+[n]):
        old=[s for s in kept if s['from']==a and s['to']==b]
        if old: S+=old; kept.remove(old[0]); continue
        k=max(3,(b-a)//3); u,v=best(col[a:a+k].mean(0)),best(col[b-k:b].mean(0))
        if b-a<16 or abs(u-v)<6 or abs(u-v)/(b-a)>.9: u=v=best(col[a:b].mean(0))   # too short or too fast to pan: stay
        S.append({'from':a,'to':b,'auto':True,'keys':[[a,round(u,1)],[b-1,round(v,1)]]})
    if kept: sys.exit(f'The shots changed, these hand-made ones no longer fit: {[(s["from"],s["to"]) for s in kept]}. Nothing written.')
    open(J,'w').write('[\n'+',\n'.join(json.dumps(s) for s in S)+'\n]\n'); X=centres(S,n); T=[]
    for i,s in enumerate(S):
        a,b=s['from'],s['to']
        for q in ((.1,.5,.9) if b-a>=12 else (.5,)):
            f=int(a+(b-1-a)*q); t=cv2.resize(cv2.convertScaleAbs(F[f],alpha=1.4,beta=10),(320,180)); x=X[f]*3.2; w=CW/W*160
            cv2.rectangle(t,(int(x-w),0),(int(x+w),179),(0,255,0),1); cv2.putText(t,f'{i}: {f}',(4,14),0,.45,(0,255,255),1)
            for g in range(20,100,20): cv2.putText(t,str(g),(int(g*3.2)-8,174),0,.35,(255,255,255),1)
            T.append(t)
    T+=[T[0]*0]*(-len(T)%6)
    for j in range(0,len(T),60): cv2.imwrite(f'{work}/track{j//60}.jpg',np.vstack([np.hstack(T[r:r+6]) for r in range(j,min(j+60,len(T)),6)]),[1,88])
    print(n,'pictures,',len(S),'shots. Look at',f'{work}/track0.jpg','and change',J)
def make(film,work,out):
    S=json.load(open(f'{work}/keys.json')); n=S[-1]['to']; X=centres(S,n); w,h,fps=probe(film); z=1920/h; cv2.setNumThreads(1)
    r=subprocess.Popen(['ffmpeg','-v','error','-i',film,'-an','-f','rawvideo','-pix_fmt','bgr24','-'],stdout=subprocess.PIPE)
    e=subprocess.Popen(['ffmpeg','-y','-v','error','-f','rawvideo','-pix_fmt','bgr24','-s','1080x1920','-r',fps,'-i','-','-i',film,'-map','0:v','-map','1:a?','-c:a','copy','-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p','-c:v','libx264','-crf','15','-maxrate','28M','-bufsize','56M','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709','-movflags','+faststart',out],stdin=subprocess.PIPE)
    def one(a):
        b,i=a; x0=min(max(X[i]/100*w-540/z,0),w-1080/z)
        o=cv2.warpAffine(np.frombuffer(b,np.uint8).reshape(h,w,3),np.float32([[z,0,-x0*z+(z-1)/2],[0,z,(z-1)/2]]),(1080,1920),flags=cv2.INTER_LANCZOS4,borderMode=cv2.BORDER_REPLICATE)
        return cv2.addWeighted(o,1.45,cv2.GaussianBlur(o,(0,0),1.6),-.45,0).tobytes()
    i=0
    with ThreadPoolExecutor(min(16,os.cpu_count() or 4)) as p:
        while i<n:
            B=[]
            while len(B)<32 and i<n and len(b:=r.stdout.read(w*h*3))==w*h*3: B.append((b,i)); i+=1
            if not B: break
            for o in p.map(one,B): e.stdin.write(o)
    e.stdin.close(); c=e.wait(); r.kill()
    if c or i!=n: sys.exit(f'not complete: {i} of {n} pictures, encoder said {c}')
    print(i,'pictures ->',out)
if __name__=='__main__': track(*sys.argv[2:4]) if sys.argv[1]=='track' else make(*sys.argv[2:5])
