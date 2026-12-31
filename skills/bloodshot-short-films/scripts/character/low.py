import struct,sys,numpy as np
b=open(sys.argv[1],'rb').read();nv,ni,nb,nc,npt=struct.unpack_from('<5I',b,4);o=24+npt*12;cl=[struct.unpack_from('<2I',b,o+8*i) for i in range(nc)];o+=8*nc
V=np.frombuffer(b,'<f4',nv*16,o).reshape(-1,16);o+=nv*64+ni*4;P=np.c_[V[:,:3],np.ones(nv)];J=V[:,8:12].astype(int);W=V[:,12:]
for c,(f,r) in enumerate(cl):
    M=np.frombuffer(b,'<f4',f*nb*12,o).reshape(f,nb,4,3);o+=f*nb*48
    if len(sys.argv)>2 and str(c) not in sys.argv[2:]: continue
    lo=[]
    for m in M[::max(1,f//24)]: S=np.einsum('vk,vkcx->vcx',W,m[J]);lo.append(np.einsum('vc,vcx->vx',P,S)[:,1].min()*1000)
    print(c,'lowest point mm: least %.1f most %.1f'%(min(lo),max(lo)))
