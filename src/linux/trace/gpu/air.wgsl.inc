// World-space packet. Like air.c, clip both the eye ray and the light
// connector to the nearer of geometry, the authored horizon and the box.
fn rim(p:vec3f)->f32 {
    let x=1.-abs(p-cam.box.xyz)/cam.extent.xyz;
    let fade=smoothstep(vec3f(0),vec3f(cam.extent.w),x);
    return fade.x*fade.y*fade.z;
}
fn featherIntegral(p:vec3f,d:vec3f)->f32 {
    // Split at the inner faces and integrate a product of three cubics.
    let halfSize=cam.extent.xyz*(1.-cam.extent.w);
    let origin=cam.box.xyz-p;
    var cuts:array<f32,8>;
    cuts[1]=1.;
    var n=2u;
    for(var i=0u;i<3u;i++) {
        if(abs(d[i])<1.e-24) {continue;}
        for(var s=-1;s<=1;s+=2) {
            let t=(origin[i]+f32(s)*halfSize[i])/d[i];
            if(t<=0. || t>=1.) {continue;}
            var j=n;
            while(j>0u && cuts[j-1u]>t) {cuts[j]=cuts[j-1u];j--;}
            cuts[j]=t;n++;
        }
    }
    var total=0.;
    for(var j=1u;j<n;j++) {
        let m=p+d*((cuts[j]+cuts[j-1u])*.5);
        let arc=cuts[j]-cuts[j-1u];
        let a=.269234655*arc*d;let b=.453089923*arc*d;
        total+=arc*(.284444444*rim(m)+.239314335*(rim(m-a)+rim(m+a))+.118463443*(rim(m-b)+rim(m+b)));
    }
    return total;
}
fn billow(q:vec3f,t:f32)->vec3f {
    let p=q*1.51+vec3f(.19,-.14,.11)*t;
    let v=cos(p.yzx+.73*sin(p.zxy))-sin(p.zxy-.57*cos(p.yzx));
    let b=q+v*.46+vec3f(.13,-.106,.048)*t;
    return b+.18*sin(b.zxy*3.04+cos(b.yzx*2.37+.13*t));
}
fn volumeDensity(p:vec3f,stellar:bool)->f32 {
    if(stellar) {return (.5+noise(6.7*p))/sq(max(1.,dot(p,p)));}
    var fade=1.;
    if(cam.box.w>0. && cam.extent.w>0.) {fade=rim(p);}
    let q=billow(p*cam.dust.z,cam.dust.w);
    let f=dot(vec3f(.59,.275,.135),.5+vec3f(relief(q).w,relief(2.71*q).w,relief(6.31*q).w));
    let smoke=.20+1.40*smoothstep(.26,.73,f)+.42*exp(-abs(f-.49)*24.);
    return fade*mix(1.,smoke,cam.dust.y);
}
fn comb(p:vec3f,d:vec3f,depth:f32,seed:u32,taps:u32,stellar:bool)->f32 {
    // Endpoint control for each stratified estimate. Apply the stochastic
    // Taylor remainder on selected paths, not a clamped optical depth.
    let order=hash32(seed^0x392c814bu);
    let ends=volumeDensity(p+d,stellar)-volumeDensity(p,stellar);
    let survival=clamp(depth*.15,1./64.,.1);
    var pivot=vec3f(0);
    var product=vec3f(0);
    var series=vec3f(0);
    for(var k=0u;;k++) {
        let shift=random01(seed+0x9e3779b9u*(k+1u));
        var sum=(.5-shift)*ends;
        for(var j=0u;j<taps;j++) {sum+=volumeDensity(p+d*((f32(j)+shift)/f32(taps)),stellar);}
        let y=-depth*(sum/f32(taps));
        if(random01(order)>=survival) {return exp(y);}
        if(k<2u) {pivot[k]=y;continue;}
        if(k==2u) {
            pivot.z=y;
            let a=pivot.yzx-pivot;let b=pivot.zxy-pivot;
            let scale=.5/survival;
            product=scale*a*b;
            series=1.+scale*(a+b)+product;
        } else {
            product*=.5*(y-pivot);
            series+=product;
        }
        if(random01((order^0x85ebca6bu)+k)*f32(k+1u)>=2.) {break;}
    }
    return dot(exp(pivot),series)/3.;
}
fn chord(p:vec3f,d:vec3f,dist:f32,thermal:bool)->vec2f {
    var start=0.;var end=min(dist,cam.air.w);
    if(cam.box.w>0. || (thermal && cam.box.w<0.)) {
        let q=cam.box.xyz-p;
        for(var i=0u;i<3u;i++) {
            if(abs(d[i])<1.e-24) {
                if(abs(q[i])>cam.extent[i]) {return vec2f(0);}
                continue;
            }
            let a=(q[i]-cam.extent[i])/d[i];let b=(q[i]+cam.extent[i])/d[i];
            start=max(start,min(a,b));end=min(end,max(a,b));
        }
    }
    return vec2f(start,end-start);
}
fn attenuation(p:vec3f,d:vec3f,dist:f32,seed:u32)->f32 {
    if(!hasAir || cam.air.x+cam.air.y<=0.) {return 1.;}
    let h=chord(p,d,dist,false);
    let start=h.x;let span=h.y;
    if(span<=0.) {return 1.;}
    let depth=(cam.air.x+cam.air.y)*span;
    if(cam.dust.y==0.) {
        if(cam.box.w>0. && cam.extent.w!=0.) {return exp(-depth*featherIntegral(p+d*start,d*span));}
        return exp(-depth);
    }
    let n=u32(clamp(ceil(min(span*cam.dust.z,22.*depth*max(cam.dust.y,cam.extent.w))),2.,8.));
    return comb(p+d*start,d*span,depth,seed,n,false);
}

fn eddy(p:vec2f,axis:vec2f,strength:f32)->vec2f {
    let d=p-axis;
    let a=strength/(.065+dot(d,d));
    return axis+cos(a)*d+sin(a)*vec2f(-d.y,d.x);
}
fn mistDensity(q:vec3f,roll:f32,seed:f32)->f32 {
    let core=saturate(1.-dot(q,q));let a=seed+.47*roll;
    let b=vec3f(q.xy,.033*q.z)+vec3f(.018,-.035,.04)*roll;
    // The relief field is centred around zero, unlike the pigment noise.
    var curls=.012*vec2f(relief(121.*b+seed).w,relief(139.*b-seed).w);
    curls+=.032*vec2f(relief(29.*b+seed).w,relief(31.*b-seed).w);
    curls+=.085*vec2f(relief(9.*b+seed).w,relief(11.*b-seed).w);
    var p=q.xy+.811*(curls+.0015);
    p+=.037*sin(11.*p.yx+cos(7.*p+seed)+a)+.008*sin(53.*p.yx+.12*q.z-a);
    p.x+=.10*sin(6.*p.y+.086*q.z-a);
    p.y+=.213*sin(5.*p.x+.108*q.z+seed)+.076*sin(10.*p.x+.38*q.z+a);
    p=eddy(p,vec2f(-.32,.055+.018*q.z),.327+.372*roll);
    p=eddy(p,vec2f(.31,-.053+.08*cos(2.*a)),-.363-.352*roll);
    p+=.067*sin(15.*p.yx+1.7*sin(6.*p+.14*q.z)+a);
    p=eddy(p,vec2f(.19*cos(a),.103*sin(seed)),.125+.137*roll);
    p+=.021*sin(49.*p.yx+1.36*cos(23.*p+seed)+a);
    p+=.007*cos(119.*p.yx+.8*sin(47.*p+seed)+a);
    let u=p.y+.04*sin(12.*p.x+seed)+.019*q.z;
    let group=.5+.5*cos(10.*p.x+.39*q.z-a);
    let edge=u-.017-.098*group;let wisp=u+.064+.153*sin(6.23*p.x+.06*q.z+a);
    let body=.187*exp2(-17.*sq(u))+.479*exp2(-115.*sq(u))+1.27*exp2(-1921.*sq(u))+2.98*exp2(-18300.*sq(u));
    let fringe=1.36*exp2(-4600.*sq(edge))+1.23*exp2(-4190.*sq(wisp))+
               .91*exp2(-8230.*sq(wisp+.093*group))+.24*exp2(-115.*sq(wisp));
    return core*(.001+body+fringe)*exp2(-2.26*sq(q.z));
}
fn fogHorizonSky(dir:vec3f)->vec3f {
    let h=vec3f(dir.x,max(dir.y,0.),dir.z);let hl=length(h);
    let hd=select(vec3f(0,1,0),h/max(hl,1.e-6),hl>1.e-6);
    var sky=cam.sky.xyz+cam.dome.xyz*pow(saturate(hd.y),cam.dome.w);
    if(cam.envP>0.) {
        if(dir.y<0. && hl>1.e-6) {
            let sp=min(-dir.y*1.8,.36);
            if(sp>=1.e-4) {
                let weights=array<f32,5>(.06,.24,.40,.24,.06);var acc=vec3f(0);
                for(var i=0u;i<5u;i++) {
                    let a=(f32(i)-2.)*sp*.5;let ca=cos(a);let sa=sin(a);
                    let rd=vec3f(hd.x*ca-hd.z*sa,0.,hd.x*sa+hd.z*ca);
                    acc+=domeDirection(rd)*weights[i];
                }
                return sky+acc;
            }
        }
        sky+=domeDirection(hd);
    }
    return sky;
}

// Exact counterpart of CPU air.c fog_fbm/fog_analytic_tau/fog_inv_tau.
// Integrate in cumulative analytic optical depth, not uniform distance.
fn fogFbmEval(q:vec3f,t:f32,foot:f32)->vec2f {
    var d=q+vec3f(.085,-.008,.032)*t;
    d+=.46*(sin(d.zxy*1.15+vec3f(.04,-.03,.025)*t)+.5*cos(d.yzx*1.9-.03*t));
    let vis0=1.-smoothstep(.55,1.65,foot);
    let vis1=1.-smoothstep(.55,1.65,foot*2.13);
    let vis2=1.-smoothstep(.55,1.65,foot*4.37);
    var o0=.5;var o1=.5;var o2=.5;var ab0=.5;var ab1=.5;
    if(vis0>0.){o0=mix(.5,noise(d),vis0);ab0=mix(.5,noise(d+vec3f(0,.62,0)),vis0);}
    if(vis1>0.){o1=mix(.5,noise(d*2.13),vis1);ab1=mix(.5,noise(d*2.13+vec3f(0,.85,0)),vis1);}
    if(vis2>0.){o2=mix(.5,noise(d*4.37),vis2);}
    return vec2f(.56*o0+.29*o1+.15*o2,.68*ab0+.32*ab1);
}
fn fogFbm(q:vec3f,t:f32,loopHz:f32,foot:f32)->vec2f {
    if(loopHz<=0.){return fogFbmEval(q,t,foot);}
    let period=1./loopHz;let u0=fract(t*loopHz);let u1=fract(u0+.5);
    let s=sin(pi*u0);let w0=s*s;let w1=1.-w0;
    let n0=fogFbmEval(q,u0*period,foot);
    let n1=fogFbmEval(q+vec3f(17.3,5.7,-11.9),u1*period,foot);
    return clamp(vec2f(.5)+(w0*(n0-.5)+w1*(n1-.5))*inverseSqrt(w0*w0+w1*w1),vec2f(0),vec2f(1));
}
fn fogLog1p(x:f32)->f32 {
    if(abs(x)<1.e-3){return x*(1.-x*(.5-x*(1./3.)));}
    return log(1.+x);
}
fn fogExpm1(x:f32)->f32 {
    if(abs(x)<1.e-3){return x*(1.+x*(.5+x*(1./6.)));}
    return exp(x)-1.;
}
fn fogAnalyticTau(density:f32,falloff:f32,baseY:f32,origin:vec3f,dir:vec3f,ta:f32,tb:f32)->f32 {
    let len=tb-ta;
    if(len<=0.){return 0.;}
    if(falloff<=0.){return min(density*len,1.e30);}
    let u0=-falloff*(origin.y+ta*dir.y-baseY);
    let u1=-falloff*(origin.y+tb*dir.y-baseY);
    let um=max(u0,u1);
    if(um<-80.){return 0.;}
    if(um>80.){return 1.e30;}
    let du=abs(u0-u1);
    var phi=1.-.5*du+du*du*(1./6.);
    if(du>=1.e-4){phi=(1.-exp(-min(du,80.)))/du;}
    let base=density*(len*phi);
    if(um>0. && base>=1.e30*exp(-um)){return 1.e30;}
    return min(base*exp(um),1.e30);
}
fn fogInvTau(density:f32,falloff:f32,baseY:f32,originY:f32,dirY:f32,t0:f32,t1:f32,tauTotal:f32,targetDepth:f32)->f32 {
    if(targetDepth<=0.){return t0;}
    if(targetDepth>=tauTotal){return t1;}
    if(falloff<=0.){return clamp(t0+targetDepth/density,t0,t1);}
    let u0=-falloff*(originY+t0*dirY-baseY);
    let u1=-falloff*(originY+t1*dirY-baseY);
    let a=-falloff*dirY;let du=abs(u1-u0);
    if(du<1.e-4 || abs(a)<1.e-30){
        if(max(u0,u1)>80. || tauTotal>=1.e30){return t0;}
        return clamp(t0+(targetDepth/tauTotal)*(t1-t0),t0,t1);
    }
    if(a>0.){
        if(targetDepth<1.e-37){return t0;}
        let lc=log(a)+log(targetDepth)-log(max(density,1.e-37));
        if(lc<u0){
            let d=lc-u0;var duT=0.;
            if(d>=-80.){duT=fogLog1p(exp(d));}
            return clamp(t0+duT/a,t0,t1);
        }
        let d=u0-lc;var u=lc;
        if(d>=-80.){u+=fogLog1p(exp(d));}
        let t=select(t1+(u-u1)/a,t0+(u-u0)/a,u-u0<=u1-u);
        return clamp(t,t0,t1);
    }
    let b=-a;
    if(u0>80. || tauTotal>=1.e30){
        if(targetDepth<1.e-37){return t0;}
        let d=log(b)+log(targetDepth)-log(max(density,1.e-37))-u0;
        if(d<-80.){return t0;}
        let ratio=min(exp(min(d,0.)),1.-1.e-7);
        return clamp(t0-fogLog1p(-ratio)/b,t0,t1);
    }
    let f=clamp(targetDepth/tauTotal,0.,1.);
    var em=0.;var oneMinusEm=1.;
    if(du<=80.){em=exp(-du);oneMinusEm=-fogExpm1(-du);}
    let ratio=f*oneMinusEm;
    var duT=0.;
    if(ratio<.5){duT=-fogLog1p(-ratio);}
    else{duT=-log(max(1.-f+f*em,1.e-37));}
    return clamp(t0+duT/b,t0,t1);
}
fn fogHeterogeneous(origin:vec3f,dir:vec3f,t0:f32,tHit:f32,density:f32,falloff:f32,baseY:f32)->vec2f {
    let t1=min(tHit,1.e20);
    let tauTotal=fogAnalyticTau(density,falloff,baseY,origin,dir,t0,t1);
    if(!(tauTotal>0.)){return vec2f(0,1);}
    if(tauTotal<=1.e-6){return vec2f(1.-exp(-tauTotal),1);}
    let tauEnd=min(tauTotal,12.);
    let L=fogLog1p(tauEnd/.75);
    let freq=cam.fog3.w;let timeS=cam.fog4.x;let loopHz=cam.fog4.y;
    var tr=1.;var shadeSum=0.;var tauA=0.;var ta=t0;
    for(var k=0u;k<24u;k++){
        var tauB=tauEnd;
        if(k!=23u){tauB=.75*fogExpm1(f32(k+1u)*(1./24.)*L);}
        let dtauBase=max(0.,tauB-tauA);let tauMid=.5*(tauA+tauB);
        let tb=max(ta,fogInvTau(density,falloff,baseY,origin.y,dir.y,t0,t1,tauTotal,tauB));
        let tm=clamp(fogInvTau(density,falloff,baseY,origin.y,dir.y,t0,t1,tauTotal,tauMid),ta,tb);
        let pm=origin+dir*tm;var dtEff=tb-ta;
        if(falloff>0.){
            let uMid=-falloff*(pm.y-baseY);
            if(uMid>80.){dtEff=0.;}
            else if(uMid>-80.){
                let sigmaMid=density*exp(uMid);
                if(sigmaMid>1.e-30){dtEff=min(dtEff,dtauBase/sigmaMid);}
            }
        }
        let varEff=cam.fog3.z*(1.-smoothstep(8.,12.,tauMid));
        let ns=fogFbm(vec3f(pm.x,pm.y*2.8,pm.z)*freq,timeS,loopHz,dtEff*freq*.28);
        let bank=.04+2.15*smoothstep(.28,.72,ns.x);
        let dtau=clamp(dtauBase*mix(1.,bank,varEff),0.,80.);
        let stepTr=exp(-dtau);let stepA=1.-stepTr;
        let shade=.42+1.16*smoothstep(.22,.78,1.-ns.y);
        let lit=mix(1.,shade,varEff*.90);
        shadeSum+=tr*stepA*lit;tr*=stepTr;tauA=tauB;ta=tb;
        if(tr<1.e-4){break;}
    }
    if(tauTotal>tauEnd && tr>=1.e-4){
        let tauTail=tauTotal-tauEnd;var tailTr=0.;
        if(tauTail<=80.){tailTr=exp(-tauTail);}
        shadeSum+=tr*(1.-tailTr);tr*=tailTr;
    }
    let raw=1.-tr;var shade=1.;
    if(raw>1.e-6){shade=shadeSum/raw;}
    return vec2f(raw,shade);
}

fn analyticFog(origin:vec3f,dir:vec3f,tHit:f32,priorDist:f32,priorOp:f32)->vec4f {
    let density=cam.fog0.x;let falloff=cam.fog0.y;let baseY=cam.fog0.z;let t0=max(0.,cam.fog0.w-priorDist);
    let maxOp=cam.fog1.w;
    if(density<=0. || maxOp<=0. || priorOp>=maxOp || tHit<=t0) {return vec4f(0);}
    let len=tHit-t0;
    var tau=density*len;
    if(falloff>0.) {
        let u0=-falloff*(origin.y+t0*dir.y-baseY);
        let u1=-falloff*(origin.y+tHit*dir.y-baseY);
        let um=max(u0,u1);
        if(um<-80.) {return vec4f(0);}
        let du=abs(u0-u1);
        let phi=select((1.-exp(-min(du,80.)))/max(du,1.e-4),1.-.5*du+du*du*(1./6.),du<1.e-4);
        tau=select(density*len*exp(min(um,80.))*phi,1.e30,um>80.);
    }
    var raw=select(1.-exp(-max(0.,tau)),1.,tau>80.);
    var meanShade=1.;
    if(hasHeteroFog && cam.fog3.z>0.){let fog=fogHeterogeneous(origin,dir,t0,tHit,density,falloff,baseY);raw=fog.x;meanShade=fog.y;}
    let rem=1.-priorOp;
    let totalOp=min(maxOp,priorOp+rem*raw);
    let op=select(0.,max(0.,(totalOp-priorOp)/max(rem,1.e-6)),rem>1.e-6);
    if(op<=0.) {return vec4f(0);}
    var inscatter=cam.fog1.xyz;
    if(hasFogSky && cam.fog3.y>0.){inscatter=mix(inscatter,fogHorizonSky(dir),cam.fog3.y);}
    inscatter*=meanShade;
    if(cam.fogSunInscatter>0.) {
        let g=cam.fogAnisotropy;let g2=g*g;
        for(var j=0u;j<cam.lights;j++) {
            let lm=objects[objects[j].light];
            if(lm.finish.w!=6.) {continue;}
            let mu=dot(dir,unit(-lm.z.xyz));
            let denom=max(1.e-4,1.+g2-2.*g*mu);
            let hg=(1.-g2)/(4.*pi*denom*sqrt(denom));
            inscatter+=lm.emit.xyz*(cam.fogSunInscatter*hg);
        }
    }
    return vec4f(inscatter,op);
}
fn mistColumn(o:Object,r:Ray,end:f32,time:f32,phase:f32)->vec2f {
    let dual=mat3x3f(o.nx.xyz,o.ny.xyz,o.nz.xyz);
    let p=(r.o-mix(o.offset.xyz,o.closeOffset.xyz,time))*dual;
    var d=r.d*dual;
    let inv=inverseSqrt(max(dot(d,d),1.e-24));
    d*=inv;
    let t=dot(p,d);
    let h=p-d*t;
    let k=1.-dot(h,h);
    if(k<=0.) {return vec2f(0);}
    let a=max(-sqrt(k),t);let b=min(sqrt(k),t+end/inv);
    if(b<=a) {return vec2f(0);}
    let tMid=max(0.,(.5*(a+b)-t)*inv);
    let mid=sq(.5*(a+b));let v=sq(.5*(b-a));
    let mass=sq(k-mid)+(2.*mid-2.*k/3.)*v+.2*v*v;
    let span=(b-a)*inv;
    if(o.cone.y==0.) {return vec2f(span*mass,tMid);}
    let seed=tau*fract(o.cone.z*.618034);
    var sum=0.;
    for(var j=0u;j<24u;j++) {sum+=mistDensity(h+d*mix(a,b,(f32(j)+phase)/24.),o.cone.x,seed);}
    return vec2f(span*mix(mass,sum/24.,o.cone.y),tMid);
}
struct Mist { trans:vec3f, light:vec3f, }
fn mist(r:Ray,end:f32,time:f32,n:Net,turn:u32,fogDist:f32,fogOp:f32)->Mist {
    let phase=draw(Net(n.seed+0x391b31u+7177u*turn,n.sample),0u);
    var optical=vec3f(0);var source=vec3f(0);
    for(var j=0u;j<cam.mists;j++) {
        let o=objects[objects[cam.draws-1u-j].light];
        let col=mistColumn(o,r,end,time,fract(phase+.618034*f32(j)));
        let depth=o.medium.xyz*col.x;
        var src=o.base.xyz;
        if(cam.fog0.x>0. && peak(depth)>0.) {
            let fog=analyticFog(r.o,r.d,col.y,fogDist,fogOp);
            if(fog.w>0.) {src=mix(src,fog.xyz,fog.w);}
        }
        optical+=depth;source+=depth*src;
    }
    let trans=exp(-optical);
    return Mist(trans,(1.-trans)*source/max(optical,vec3f(1.e-10)));
}
