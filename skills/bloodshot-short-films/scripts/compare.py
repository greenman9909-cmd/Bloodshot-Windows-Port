"""compare.py REF.png RENDER.png OUT_DIR : how well does a render match its drawing? both need a transparent (or one-colour) background"""
import sys
if __name__=='__main__' and len(sys.argv)<4: sys.exit(__doc__)
import sys,os,json,cv2,numpy as np
H=1000
def load(p):
    m=cv2.imread(p,cv2.IMREAD_UNCHANGED)
    if m is None: sys.exit("cannot read "+p)
    if m.ndim==2: m=cv2.cvtColor(m,cv2.COLOR_GRAY2BGR)
    if m.shape[2]==4 and (m[:,:,3]<20).mean()>.02: a=m[:,:,3]>128
    else:
        c=np.median(np.concatenate([m[:8,:,:3].reshape(-1,3),m[:,:8,:3].reshape(-1,3),m[:,-8:,:3].reshape(-1,3)]),0); a=np.abs(m[:,:,:3].astype(float)-c).max(2)>18
    n,l,s,_=cv2.connectedComponentsWithStats(a.astype(np.uint8),connectivity=8)
    if n<2: sys.exit("no figure found in "+p)
    a=l==1+s[1:,4].argmax(); y,x=np.where(a); b=m[y.min():y.max()+1,x.min():x.max()+1,:3]; a=a[y.min():y.max()+1,x.min():x.max()+1]; k=H/a.shape[0]; w=max(1,round(a.shape[1]*k)); b=cv2.resize(b,(w,H),interpolation=cv2.INTER_AREA if k<1 else cv2.INTER_CUBIC); a=cv2.resize(a.astype(np.uint8),(w,H),interpolation=cv2.INTER_NEAREST)>0; return b,a
def put(b,a,W,sh=0):
    x=np.where(a[:H//3])[1].mean() if a[:H//3].any() else a.shape[1]/2; o=int(round(W/2-x))+sh; B=np.zeros((H,W,3),np.uint8); A=np.zeros((H,W),bool); s=max(0,o); e=min(W,o+a.shape[1]); B[:,s:e]=b[:,s-o:e-o]; A[:,s:e]=a[:,s-o:e-o]; return B,A
def main(r,q,out):
    os.makedirs(out,exist_ok=True); (rb,ra),(qb,qa)=load(r),load(q); W=2*max(ra.shape[1],qa.shape[1])+40; R,RA=put(rb,ra,W); best=max(((lambda A:(RA&A).sum()/(RA|A).sum())(put(qb,qa,W,s)[1]),s) for s in range(-40,41,2)); Q,QA=put(qb,qa,W,best[1]); iou=float((RA&QA).sum()/(RA|QA).sum())
    ed=lambda A:np.array([(np.where(t)[0][0],np.where(t)[0][-1]) if t.any() else (W//2,W//2) for t in A]); d=np.abs(ed(RA)-ed(QA)).mean(1)/H*100; I=RA&QA; L=lambda m:cv2.cvtColor(m.astype(np.float32)/255,cv2.COLOR_BGR2Lab); bl=lambda m:cv2.GaussianBlur(m,(0,0),6); de=np.linalg.norm(bl(L(R))-bl(L(Q)),axis=2); col=float(de[I].mean()) if I.any() else 99.
    bands=[(k*10,round(float(d[k*H//10:(k+1)*H//10].mean()),2),round(float(de[k*H//10:(k+1)*H//10][I[k*H//10:(k+1)*H//10]].mean()) if I[k*H//10:(k+1)*H//10].any() else 99.,1)) for k in range(10)]; score=100*iou-2*float(d.mean())-.3*col
    v=np.full((H,W,3),30,np.uint8); v[RA&QA]=(120,120,120); v[RA&~QA]=(60,60,255); v[~RA&QA]=(255,160,40); [cv2.putText(m,t,(12,30),0,.8,(255,255,255),2) for m,t in((R,"drawing"),(Q,"render"),(v,"red: missing  blue: too much"))]; cv2.imwrite(os.path.join(out,"compare.jpg"),cv2.hconcat([R,Q,v]),[1,94]); J=dict(score=round(score,2),overlap=round(iou,4),outline_error_pct=round(float(d.mean()),2),colour_error=round(col,1),bands_from_top=[dict(at_pct=a,outline=b,colour=c) for a,b,c in bands],worst_outline_at_pct=max(bands,key=lambda t:t[1])[0]); json.dump(J,open(os.path.join(out,"compare.json"),"w"),indent=1); return J
if __name__=="__main__": print(json.dumps(main(*sys.argv[1:4]),indent=1))
