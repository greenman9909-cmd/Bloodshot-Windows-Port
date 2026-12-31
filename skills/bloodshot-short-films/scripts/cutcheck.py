"""cutcheck.py FILE [SECONDS_PER_TILE] [OUT_DIR] : stills, freezes, black and a contact sheet of a finished cut, from the encoded file"""
import sys
if __name__=='__main__' and len(sys.argv)<2: sys.exit(__doc__)
import subprocess,sys,numpy as np,cv2
f=sys.argv[1];w,h,r=subprocess.run(['ffprobe','-v','error','-select_streams','v:0','-show_entries','stream=width,height,r_frame_rate','-of','csv=p=0',f],capture_output=True,text=True,check=True).stdout.strip().split(',')[:3]
R=eval(r);z=480/max(int(w),int(h));W,H=round(int(w)*z/2)*2,round(int(h)*z/2)*2   # upright films and other rates too
p=subprocess.Popen(['ffmpeg','-v','error','-i',f,'-vf',f'scale={W}:{H}:flags=area','-pix_fmt','bgr24','-f','rawvideo','-'],stdout=subprocess.PIPE)
F=[]
while True:
    b=p.stdout.read(W*H*3)
    if len(b)<W*H*3:break
    F.append(np.frombuffer(b,np.uint8).reshape(H,W,3))
n=len(F);d=np.array([0]+[np.abs(F[i].astype(np.int16)-F[i-1]).mean() for i in range(1,n)]);m=np.array([x.mean() for x in F])
print('pictures',n,'%.2f s'%(n/R),'at %.4g a second'%R)
def runs(c,k):
    o=[];s=None
    for i,v in enumerate(list(c)+[False]):
        if v and s is None:s=i
        if not v and s is not None:
            if i-s>=k:o.append((s,i-s))
            s=None
    return o
print('identical pictures (diff<0.05):',[(round(a/R,2),l) for a,l in runs(d<.05,2)])
print('nearly still, 0.3 s or longer:',[(round(a/R,2),l) for a,l in runs(d<.6,round(.3*R))])
print('dark (mean<8):',[(round(a/R,2),l) for a,l in runs(m<8,3)])
cuts=[i for i in range(1,n) if d[i]>28];print('hard changes:',len(cuts))
O=sys.argv[3] if len(sys.argv)>3 else '.';t=sys.argv[2] if len(sys.argv)>2 else '1';k=max(1,int(float(t)*R));T=[];tw,th,co=(320,180,6) if W>=H else (180,320,10);O and __import__('os').makedirs(O,exist_ok=True)
for i in range(0,n,k):
    a=cv2.resize(F[i],(tw,th),interpolation=cv2.INTER_AREA);cv2.putText(a,'%.1f'%(i/R),(4,14),0,.45,(255,255,255),1);T.append(a)
while len(T)%co:T.append(T[0]*0)
Q=[np.hstack(T[i:i+co]) for i in range(0,len(T),co)]
for j in range(0,len(Q),7):cv2.imwrite(f'{O}/cut{j//7}.jpg',np.vstack(Q[j:j+7]),[1,88])
