# mixlib.py : places sounds on a picture clock. cue = (seconds, file, from, length, peak dB, pan, fade in, fade out). Checks the sound rules before it writes.
import numpy as np,subprocess,json,os,re
R=48000;SND=os.environ.get('EDIT_SOUNDS','sounds')+'/'   # folder with your .mp3 or .wav files
_c={}
def load(f,rate=1.0,af=''):
    k=(f,rate,af)
    if k not in _c:
        p=f if os.path.exists(f) else SND+f+('.wav' if os.path.exists(SND+f+'.wav') else '.mp3')
        fl=','.join(x for x in(f'asetrate={int(R*rate)},aresample={R}' if rate!=1 else '',af) if x)
        c=['ffmpeg','-v','error','-i',p,'-ar',str(R),'-ac','2']+(['-af',f'aresample={R},'+fl] if fl else [])+['-f','f32le','-']
        r=subprocess.run(c,capture_output=True);assert r.returncode==0,(f,r.stderr[-300:]);_c[k]=np.frombuffer(r.stdout,np.float32).reshape(-1,2).copy()
    return _c[k]
def fade(a,i,o):
    a=a.copy();i=min(int(i*R),len(a));o=min(int(o*R),len(a))
    if i:a[:i]*=np.sin(np.linspace(0,np.pi/2,i))[:,None]**2
    if o:a[-o:]*=np.cos(np.linspace(0,np.pi/2,o))[:,None]**2
    return a
class Mix:
    def __init__(s,sec):s.n=int(sec*R);s.fx=np.zeros((s.n,2),np.float32);s.mu=np.zeros((s.n,2),np.float32);s.vo=np.zeros((s.n,2),np.float32);s.cues=[]
    def add(s,bus,t,a):
        i=int(round(t*R));j=max(0,-i);a=a[j:];i=max(i,0);a=a[:max(0,s.n-i)];bus[i:i+len(a)]+=a
    def cue(s,t,f,why,at=0,sec=None,db=-10,pan=0,i=.004,o=.08,rate=1,af='',bed=False):
        a=load(f,rate,af);a=a[int(at*R):];a=a[:int(sec*R)] if sec else a;a=fade(a,i,o);a=a/(np.abs(a).max()+1e-9)*10**(db/20)
        a=a*np.array([min(1,1-pan),min(1,1+pan)]);s.add(s.fx,t,a);s.cues.append((round(t,2),f,why,bed))
    def hit(s,t,f,why,at=0,sec=None,rate=1,**k):
        # puts the loudest moment of (this part of) the file on time t
        a=load(f,rate,k.get('af',''))[int(at*R):];a=a[:int(sec*R)] if sec else a;p=np.abs(a).max(1);j=int(np.argmax(p>.7*p.max()))/R
        pre=k.pop('pre',.12);d=max(0,j-pre);s.cue(t-(j-d),f,why,at=at+d,sec=(sec-d) if sec else None,rate=rate,**k)
    def voice(s,t,f,db=-4,af='highpass=f=70'):
        a=load(f,1,af);s.add(s.vo,t,a/(np.abs(a).max()+1e-9)*10**(db/20));return t+len(a)/R
    def check(s):
        bad=[c for c in s.cues if re.search('swish|whoosh|woosh|swoosh|rise',c[1])]
        for c in s.cues:
            if c[3]:continue
            m=[d for d in s.cues if d[1]==c[1] and not d[3] and 0<=d[0]-c[0]<10]
            if len(m)>2:bad.append(('more than twice in 10 s',c))
        return bad
    def write(s,out,duck=.35,lufs=-14):
        env=np.abs(s.vo).max(1);w=int(.18*R);env=np.convolve(env,np.ones(w)/w,'same') if env.any() else env;g=1-duck*np.clip(env*12,0,1)
        m=(s.mu*g[:,None]+s.fx*(1-.4*(1-g)[:,None])+s.vo).astype(np.float32);raw=out+'.f32';m.tofile(raw)
        def run(af,o):return subprocess.run(['ffmpeg','-y','-v','info','-f','f32le','-ar',str(R),'-ac','2','-i',raw,'-af',af]+o,capture_output=True,text=True).stderr
        l=float(re.findall(r'I:\s+(-?[\d.]+) LUFS',run('ebur128',['-f','null','-']))[-1]);run(f'volume={lufs-l}dB,alimiter=limit=0.84:attack=2:release=60:level=0,aresample={R}',['-c:a','pcm_s24le',out]);os.remove(raw)
        r=subprocess.run(['ffmpeg','-v','info','-i',out,'-af','ebur128=peak=true','-f','null','-'],capture_output=True,text=True).stderr
        print(out,'I',re.findall(r'I:\s+(-?[\d.]+) LUFS',r)[-1],'peak',re.findall(r'Peak:\s+(-?[\d.]+)',r)[-1],'cues',len(s.cues),'rule breaks',s.check())
        json.dump(s.cues,open(out+'.cues.json','w'),indent=0)
