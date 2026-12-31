"""song.py FILE [BPM [BAR]] : finds tempo, bar lines, quiet parts and drops of a song, so cuts can sit on real beats.
Prints tempo guesses for each 12 s (some songs change tempo), then one line per bar: start second, loudness, and how hard a drum hits on beats 1 to 4.
A guess can be double or half the real tempo. Pick the value that stays the same through the song, and pass it as BPM for the bar list.
BAR is any second where you know a bar starts (the drop, for example). The script cannot hear which beat is beat 1."""
import sys
if __name__=='__main__' and len(sys.argv)<2: sys.exit(__doc__)
import sys,subprocess,numpy as np
from scipy.signal import stft
R=44100;H=128;fr=R/H
a=np.frombuffer(subprocess.run(['ffmpeg','-v','error','-i',sys.argv[1],'-ac','1','-ar',str(R),'-f','f32le','-'],capture_output=True).stdout,np.float32); L=len(a)/R
f,t,Z=stft(a,R,nperseg=1024,noverlap=1024-H,boundary=None); D=np.maximum(np.diff(np.log1p(30*np.abs(Z)),axis=1),0); b=lambda l,h:(lambda x:x/(x.std()+1e-9))(D[(f>=l)&(f<h)].sum(0)); o=b(20,150)*1.3+b(150,2000)+b(2000,9000)
def tempo(t0,t1):
    q=o[int(t0*fr):int(t1*fr)]; q=q-q.mean(); c=np.fft.irfft(np.abs(np.fft.rfft(q,2*len(q)))**2); c/=c[0]; B=np.arange(80,180,.05); s=np.array([np.mean([c[int(round(k*60/v*fr))-1:int(round(k*60/v*fr))+2].max() for k in(4,8,16)]) for v in B]); r=[]
    for j in np.argsort(s)[::-1]:
        if all(abs(B[j]-x)>1.5 for x,_ in r): r.append((round(float(B[j]),2),round(float(s[j]),2)))
        if len(r)==3: break
    return r
print('length %.2f s'%L)
for x in np.arange(0,L-11.9,12): print('%6.1f to %6.1f s  tempo guesses (likeness):'%(x,x+12),tempo(x,x+12))
if len(sys.argv)>2:
    v=float(sys.argv[2]); S=60/v*fr; n=int(len(o)/S)-1; g=lambda p,st,k:np.interp(p+np.arange(0,k)*st,np.arange(len(o)),np.convolve(o,np.ones(5)/5,'same'))
    P=np.arange(0,S,.5); p=P[int(np.argmax([g(q,S,n).sum() for q in P]))]; 
    e=np.array([np.log(1e-3+np.sqrt((a[int((p+i*S)*H):int((p+(i+1)*S)*H)]**2).mean())) for i in range(n)]); w=np.zeros(n); m=o.mean()
    for i in range(4,n-4): w[i]=abs(e[i:i+4].mean()-e[i-4:i].mean())
    top=sorted([i for i in np.argsort(w)[::-1] if w[i]>=w[max(0,i-3):i+4].max()][:8]); sec=lambda q:(q*H+512)/R
    print('beats fall on %.3f s + k x %.4f s'%(sec(p),60/v)); print('loudness changes most near:',', '.join('%.2f'%sec(p+i*S) for i in top),'s')
    if len(sys.argv)>3: p+=round((float(sys.argv[3])-sec(p))/(60/v)%4)*S
    else: print('NOT KNOWN: which beat is beat 1. New parts start on a bar line, so the drop is one. Listen, or ask a person, then run again with that second as the third value.')
    for k in range(int((len(o)-p)/(4*S))):
        q=p+k*4*S; w=a[int(q*H):int((q+4*S)*H)]; print('bar %3d  %7.3f s  loud %.3f %-20s drums'%(k,(q*H+512)/R,np.sqrt((w**2).mean()),'#'*int(40*np.sqrt((w**2).mean()))),' '.join('%4.1f'%(o[max(0,int(q+i*S)-9):int(q+i*S)+10].max()/m) for i in range(4)))
