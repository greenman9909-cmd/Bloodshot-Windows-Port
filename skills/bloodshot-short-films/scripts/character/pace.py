"""pace.py RIG [clip ...]: how fast the ground has to pass under each move (m/s) so that the standing foot doesn't slide.
Takes the points near the floor in each picture and the speed most of them share. A move with no pace (0) stands on the spot."""
import struct,sys,numpy as np
b=open(sys.argv[1],'rb').read();nv,ni,nb,nc,npt=struct.unpack_from('<5I',b,4);o=24+npt*12;cl=[struct.unpack_from('<2I',b,o+8*i) for i in range(nc)];o+=8*nc
V=np.frombuffer(b,'<f4',nv*16,o).reshape(-1,16);o+=nv*64+ni*4;low=V[:,1]<0.12;V=V[low][::7];P=np.c_[V[:,:3],np.ones(len(V))];J=V[:,8:12].astype(int);W=V[:,12:]
for c,(f,r) in enumerate(cl):
    M=np.frombuffer(b,'<f4',f*nb*12,o).reshape(f,nb,4,3);o+=f*nb*48
    if len(sys.argv)>2 and str(c) not in sys.argv[2:]: continue
    X=np.stack([np.einsum('vc,vcx->vx',P,np.einsum('vk,vkcx->vcx',W,m[J])) for m in M]);s=[]
    for i in range(f):
        j=(i+1)%f; t=(X[i,:,1]<X[i,:,1].min()+.006)&(X[j,:,1]<X[j,:,1].min()+.012)
        if t.any(): s.append(np.median(X[i,t,2]-X[j,t,2])*r)
    print(c,'pace %.2f m/s (from %.2f to %.2f in the middle half)'%(np.median(s),*np.percentile(s,[25,75])))
