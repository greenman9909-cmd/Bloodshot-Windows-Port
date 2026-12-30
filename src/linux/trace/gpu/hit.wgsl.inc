// Rope traversal of the same swept SAH as the reference. Depth-first
// successors allow divergent rays to descend without private stacks.
// Bits 2..7 are scrim sets. Keep the nearest-hit flag out of their way.
const nearestShadow=2u|256u;
fn reflectionMask(link:f32)->u32 {return 4u|(4u<<u32(link));}
struct Hit { t:f32, uv:vec2f, id:u32, index:u32, }
// Invocation-local coverage seed. Match the CPU ray_cov_key/alpha_covered
// contract; all shadow, continuation and probe rays get a deterministic
// decision from the same world ray, triangle id and sample seed.
var<private> coverageKey:u32;
fn rayCoverage(r:Ray)->u32 {
    let o=bitcast<vec3u>(r.o);let d=bitcast<vec3u>(r.d);
    let vx=o.x*0x9e3779b9u ^ d.x*0x27d4eb2du;
    let vy=o.y*0x85ebca6bu ^ d.y*0x94d049bbu;
    let vz=o.z*0xc2b2ae35u ^ d.z*0x369dea0fu;
    return coverageKey ^ hash32(vx^vy^vz);
}
fn alphaCovered(id:u32,ix:u32,uv:vec2f,key:u32)->bool {
    let m=objects[id];let binding=abs(m.pbr.w)-1.;
    // Holdout remains unsupported and is rejected in host pt_layout.
    if(binding<=0.){return true;}
    let a=vertexAt(indexAt(ix)).b.zw;
    let b=vertexAt(indexAt(ix+1u)).b.zw;
    let c=vertexAt(indexAt(ix+2u)).b.zw;
    let st0=a+(b-a)*uv.x+(c-a)*uv.y;
    let st=clamp(vec2f(st0.x*m.maps.w,1.-st0.y*m.maps.w),vec2f(-1.e30),vec2f(1.e30));
    let alpha=clamp(textureLevelR(binding,st,0.),0.,1.);
    if(m.optic.w>0.){return alpha>=m.optic.w;}
    return alpha>number(hash32(key ^ hash32(id+0x1cc3u) ^ hash32(indexAt(ix+3u)+0x2351u)));
}
struct Pose { axis:mat3x3f, dual:mat3x3f, origin:vec3f, }
fn srtQuat(x:vec3f,y:vec3f,z:vec3f,sc:ptr<function,vec3f>)->vec4f {
    var sx=length(x); let sy=length(y); let sz=length(z);
    var c0=x/max(sx,1.e-8); let c1=y/max(sy,1.e-8); let c2=z/max(sz,1.e-8);
    if(dot(c0,cross(c1,c2))<0.) {c0=-c0; sx=-sx;}
    *sc=vec3f(sx,sy,sz);
    let tr=c0.x+c1.y+c2.z;
    var q:vec4f;
    if(tr>0.) {
        let s=sqrt(tr+1.)*2.;
        q=vec4f((c1.z-c2.y)/s,(c2.x-c0.z)/s,(c0.y-c1.x)/s,.25*s);
    } else if(c0.x>c1.y && c0.x>c2.z) {
        let s=sqrt(max(0.,1.+c0.x-c1.y-c2.z))*2.;
        q=vec4f(.25*s,(c1.x+c0.y)/s,(c2.x+c0.z)/s,(c1.z-c2.y)/s);
    } else if(c1.y>c2.z) {
        let s=sqrt(max(0.,1.+c1.y-c0.x-c2.z))*2.;
        q=vec4f((c1.x+c0.y)/s,.25*s,(c2.y+c1.z)/s,(c2.x-c0.z)/s);
    } else {
        let s=sqrt(max(0.,1.+c2.z-c0.x-c1.y))*2.;
        q=vec4f((c2.x+c0.z)/s,(c2.y+c1.z)/s,.25*s,(c0.y-c1.x)/s);
    }
    return normalize(q);
}
fn srtEval(q0:vec4f,q1:vec4f,s0:vec3f,s1:vec3f,t:f32)->mat3x3f {
    let d=dot(q0,q1);
    var q:vec4f;
    if(d>.9995) {q=normalize(mix(q0,q1,t));}
    else {
        let th=acos(clamp(d,-1.,1.));
        let inv=1./sin(th);
        q=q0*(sin((1.-t)*th)*inv)+q1*(sin(t*th)*inv);
    }
    let sc=mix(s0,s1,t);
    let xx=q.x*q.x; let yy=q.y*q.y; let zz=q.z*q.z;
    let xy=q.x*q.y; let xz=q.x*q.z; let yz=q.y*q.z;
    let wx=q.w*q.x; let wy=q.w*q.y; let wz=q.w*q.z;
    return mat3x3f(
        vec3f(1.-2.*(yy+zz),2.*(xy+wz),2.*(xz-wy))*sc.x,
        vec3f(2.*(xy-wz),1.-2.*(xx+zz),2.*(yz+wx))*sc.y,
        vec3f(2.*(xz+wy),2.*(yz-wx),1.-2.*(xx+yy))*sc.z);
}
fn pose(id:u32,t:f32)->Pose {
    let m=objects[id];
    if(m.closeOffset.w==0.) {
        return Pose(mat3x3f(m.x.xyz,m.y.xyz,m.z.xyz),mat3x3f(m.nx.xyz,m.ny.xyz,m.nz.xyz),m.offset.xyz);
    }
    var a:vec3f; var b:vec3f; var c:vec3f;
    if(m.closeOffset.w==3.) {
        var s0:vec3f; var s1:vec3f;
        let q0=srtQuat(m.x.xyz,m.y.xyz,m.z.xyz,&s0);
        var q1=srtQuat(m.closeX.xyz,m.closeY.xyz,m.closeZ.xyz,&s1);
        if(dot(q0,q1)<0.) {q1=-q1;}
        let u=clamp(t,0.,1.)*8.;
        let seg=min(u32(u),7u);
        let f=u-f32(seg);
        let m0=srtEval(q0,q1,s0,s1,f32(seg)*.125);
        let m1=srtEval(q0,q1,s0,s1,f32(seg+1u)*.125);
        a=mix(m0[0],m1[0],f); b=mix(m0[1],m1[1],f); c=mix(m0[2],m1[2],f);
    } else {
        a=m.x.xyz+t*(m.closeX.xyz-m.x.xyz);
        b=m.y.xyz+t*(m.closeY.xyz-m.y.xyz);
        c=m.z.xyz+t*(m.closeZ.xyz-m.z.xyz);
    }
    let k=cross(b,c);
    let dual=mat3x3f(k,cross(c,a),cross(a,b))*(1./dot(a,k));
    return Pose(mat3x3f(a,b,c),dual,m.offset.xyz+t*(m.closeOffset.xyz-m.offset.xyz));
}
fn inverseDirection(d:vec3f)->vec3f {
    return 1./select(vec3f(1.e-30),d,abs(d)>vec3f(1.e-30));
}
fn overlaps(b:Node,o:vec3f,inv:vec3f,end:f32)->bool {
    let p=(b.low-o)*inv;let q=(b.high-o)*inv;
    return max(0.,peak(min(p,q)))<=min(end,-peak(-max(p,q)))*1.0000004;
}
// Canonical endpoint order keeps shared edges strictly antisymmetric under FMA.
fn wtEdge(p:vec2f,q:vec2f)->f32 {
    if(all(p==q)) {return 0.;}
    let flip=(p.x>q.x) || (p.x==q.x && p.y>q.y);
    let a=select(p,q,flip);let b=select(q,p,flip);
    let e=a.x*b.y-a.y*b.x;
    return select(e,-e,flip);
}
fn closeOffset(span:u32)->u32 {
    return select(0u,span&BS_SPAN_COUNT_MASK,(span&BS_SPAN_MOVING)!=0u);
}
fn position(id:u32,delta:u32,t:f32)->vec3f {
    let a=vertexAt(id).a.xyz;
    if(delta==0u) {return a;}
    return a+(vertexAt(id+delta).a.xyz-a)*t;
}
fn normal(id:u32,delta:u32,t:f32)->vec3f {
    let a=vec3f(vertexAt(id).a.w,vertexAt(id).b.xy);
    if(delta==0u) {return a;}
    return a+(vec3f(vertexAt(id+delta).a.w,vertexAt(id+delta).b.xy)-a)*t;
}
// Analytic sphere records use the original CPU-validated, world-space
// swept BVH and packed data, not a resampled mesh approximation.
struct SphereRecord { pr:vec4f, motion:vec4f, axis:vec3f, tint:u32, rot:vec4f, }
fn sphereRecord(prim:u32)->SphereRecord {
    let i=cam.sphereBase+2u*prim;
    let a=vertexAt(i);let b=vertexAt(i+1u);
    return SphereRecord(a.a,a.b,b.a.xyz,u32(b.a.w),b.b);
}
fn sphereRoot(f:vec3f,d:vec3f,radius:f32,start:f32,end:f32)->f32 {
    let a=dot(d,d);
    if(a<=0.) {return -1.;}
    let invA=1./a;
    let b=-dot(f,d);
    let qc=f+(b*invA)*d;
    let r2=radius*radius;
    let disc=r2-dot(qc,qc);
    if(disc<0.) {return -1.;}
    let c=dot(f,f)-r2;
    let root=sqrt(a*disc);
    let q=b+select(root,-root,b<0.);
    var t0:f32;var t1:f32;
    if(q==0.) {t1=sqrt(max(0.,disc*invA));t0=-t1;}
    else {t0=c/q;t1=q*invA;}
    let near=min(t0,t1);let far0=max(t0,t1);
    if(near>start && near<=end){return near;}
    if(far0>start && far0<=end){return far0;}
    return -1.;
}
fn sphereDistance(r:Ray,sp:SphereRecord,time:f32,start:f32,end:f32)->f32 {
    if(!(sp.pr.w>0.)){return -1.;}
    let center=sp.pr.xyz+sp.motion.xyz*(time-.5);
    let f=r.o-center;
    let stretch=sp.motion.w;
    if(stretch==1.) {return sphereRoot(f,r.d,sp.pr.w,start,end);}
    let sc=1./stretch-1.;
    let fs=f+sc*dot(f,sp.axis)*sp.axis;
    let ds=r.d+sc*dot(r.d,sp.axis)*sp.axis;
    return sphereRoot(fs,ds,sp.pr.w,start,end);
}
fn sphereTraverse(r:Ray,time:f32,mask:u32,start:f32,prior:Hit)->Hit {
    var h=prior;if(cam.sphereTop==none||h.t<=start) {return h;}
    let inv=inverseDirection(r.d);var k=cam.sphereTop;
    while(k!=none){
        let n=nodeAt(k);
        if(!overlaps(n,r.o,inv,h.t)){k=n.escape;continue;}
        if(n.list==none){k++;continue;}
        k=n.escape;
        let count=indexAt(n.list);
        for(var j=0u;j<count;j++){
            let ix=n.list+1u+2u*j;
            let prim=indexAt(ix);let id=cam.draws+indexAt(ix+1u);
            if((objects[id].mask&mask)==0u){continue;}
            let t=sphereDistance(r,sphereRecord(prim),time,start,h.t);
            if(!(t>start && t<=h.t)){continue;}
            if(t==h.t && (id>h.id || (id==h.id && prim>=h.index))){continue;}
            h=Hit(t,vec2f(0),id,prim);
            if(mask==2u){return h;}
        }
    }
    return h;
}
struct SphereFrame { p:vec3f, n:vec3f, }
fn sphereFrame(sp:SphereRecord,p:vec3f,time:f32,fallback:vec3f)->SphereFrame {
    let center=sp.pr.xyz+sp.motion.xyz*(time-.5);
    let dp=p-center;let k=sp.motion.w;
    if(k==1.){
        let n=select(fallback,unit(dp),dot(dp,dp)>0.);
        return SphereFrame(center+n*sp.pr.w,n);
    }
    let u=sp.axis;let s=dot(dp,u);let q=(dp-s*u)+(s/k)*u;
    let qn=select(fallback,unit(q),dot(q,q)>0.);
    let v=dot(qn,u);let perp=qn-v*u;
    let ng=perp+(v/k)*u;
    let n=select(fallback,unit(ng),dot(ng,ng)>0.);
    return SphereFrame(center+sp.pr.w*(perp+v*k*u),n);
}
fn sphereTint(bits:u32)->vec3f {
    return vec3f(f32(bits&255u),f32((bits>>8u)&255u),f32((bits>>16u)&255u))*(1./255.);
}
fn sphereQuat(q:vec4f,v:vec3f)->vec3f {
    let t=2.*cross(q.xyz,v);return v+q.w*t+cross(q.xyz,t);
}
fn traverse(r:Ray,t:f32,mask:u32,start:f32,end:f32)->Hit {
    var h=Hit(end,vec2f(0),none,none);
    var key=0u;if(hasAlpha){key=rayCoverage(r);}
    let inv=inverseDirection(r.d);
    var i=cam.top;
    while (i!=none) {
        let a=nodeAt(i);
        if(!overlaps(a,r.o,inv,h.t)) {i=a.escape; continue;}
        if(a.list==none) {i++;continue;}
        i=a.escape;
        let n=indexAt(a.list);
        for(var j=1u;j<=n;j++) {
            let id=indexAt(a.list+j);
            if((objects[id].mask&mask)==0u) {continue;}
            let delta=closeOffset(objects[id].span);
            let m=pose(id,t);
            let o=(r.o-m.origin)*m.dual;
            let d=r.d*m.dual;
            let invD=inverseDirection(d);
            let ad=abs(d);
            let kz=select(select(2u,1u,ad.y>=ad.z),0u,ad.x>=ad.y && ad.x>=ad.z);
            var kx=select(kz+1u,0u,kz==2u);
            var ky=select(kx+1u,0u,kx==2u);
            let dz=d[kz];
            if(dz==0.) {continue;}
            if(dz<0.) {let tmp=kx;kx=ky;ky=tmp;}
            let sz=1./dz;let sx=d[kx]*sz;let sy=d[ky]*sz;
            var k=objects[id].mesh;
            while(k!=none) {
                let b=nodeAt(k);
                if(!overlaps(b,o,invD,h.t)) {k=b.escape;continue;}
                if(b.list==none) {k++;continue;}
                k=b.escape;
                let count=indexAt(b.list);
                for(var u=0u;u<count;u++) {
                    let ix=b.list+4u*u+1u;
                    let va=position(indexAt(ix),delta,t)-o;
                    let vb=position(indexAt(ix+1u),delta,t)-o;
                    let vc=position(indexAt(ix+2u),delta,t)-o;
                    let pa=vec2f(va[kx]-sx*va[kz],va[ky]-sy*va[kz]);
                    let pb=vec2f(vb[kx]-sx*vb[kz],vb[ky]-sy*vb[kz]);
                    let pc=vec2f(vc[kx]-sx*vc[kz],vc[ky]-sy*vc[kz]);
                    let u0=wtEdge(pc,pb);
                    let u1=wtEdge(pa,pc);
                    let u2=wtEdge(pb,pa);
                    if((u0<0. || u1<0. || u2<0.) && (u0>0. || u1>0. || u2>0.)) {continue;}
                    let det=u0+u1+u2;
                    if(det==0.) {continue;}
                    let dist=(u0*(sz*va[kz])+u1*(sz*vb[kz])+u2*(sz*vc[kz]))/det;
                    if(!(dist>start && dist<=h.t)) {continue;}
                    if(dist==h.t && (id>h.id || (id==h.id && indexAt(ix+3u)>=indexAt(h.index+3u)))) {continue;}
                    let uv=vec2f(u1/det,u2/det);
                    if(hasAlpha && !alphaCovered(id,ix,uv,key)){continue;}
                    h=Hit(dist,uv,id,ix);
                    if(mask==2u) {return h;}
                }
            }
        }
    }
    if(hasSphere){return sphereTraverse(r,t,mask,start,h);}
    return h;
}
fn intersect(r:Ray,t:f32,mask:u32,end:f32)->Hit {
    return traverse(r,t,mask,0.,end);
}
