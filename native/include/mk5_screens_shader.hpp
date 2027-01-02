#pragma once
// The screens between the fights, painted (mk5_screens.hpp; the sheets the user picked on 01/01/2027). Places and sizes are
// those of the sheets, 2560 x 1440 points whatever the window; 4:3 is the middle 1920. Field: the noises, once; Still: the
// background that does not move, once; Mask: the letters' softened shapes, at the arcade's size; Post: each frame's picture,
// its alpha the screen's fade. The letters go over it in mk5_crt_shader.hpp (screenOver), as the window always drew them.
namespace mk5screens {
inline constexpr char kShader[] = R"HLSL(cbuffer U:register(b0){float2 res;float tim;float vw;int which;float light;}   // vw: the picture's width, in points
Texture2D tP:register(t0);Texture2D tF:register(t1);Texture2D tM:register(t2);Texture2D tA:register(t3);Texture2D tB:register(t4);SamplerState S:register(s0);   // the atlas, the arcade's frame, Mask, Field, Still
float4 VS(uint i:SV_VertexID):SV_Position{return float4(i==1?3.:-1.,i==2?-3.:1.,0,1);}
#define sat saturate
#define ss(a,b,x) smoothstep(a,b,x)
#define W 2560.
#define H 1440.
float3 col(float r,float g,float b){return float3(r,g,b)/255.;}
float2 at(float2 sp){return float2((sp.x/res.x-.5)*vw+W/2,sp.y/res.y*H);}   // a pixel's place, in points
float mx(float3 c){return max(c.r,max(c.g,c.b));} float mn(float3 c){return min(c.r,min(c.g,c.b));}
float h21(float2 p){float3 q=frac(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return frac((q.x+q.y)*q.z);}
int4 place(int k){int4 a=int4(tP.Load(int3(2*k,0,0))*255+.5),b=int4(tP.Load(int3(2*k+1,0,0))*255+.5);return int4(a.r+a.g*256,a.b+a.a*256,b.r+b.g*256,b.b+b.a*256);}
float value(int4 r,int2 q){float4 v=tP.Load(int3(r.xy+clamp(q,0,r.zw-1),0));return (v.r*65280+v.g*255)/65535;}
float cub(float d){d=abs(d);return d<1?(1.5*d-2.5)*d*d+1:d<2?((-.5*d+2.5)*d-4)*d+2:0;}
// The octaves from the k-th lattice on, n of them, of cell c: mk5_screens.hpp's Noise, each enlarged by cubic interpolation
float fb(float2 p,int k,int n,float gain,float c,float2 a){float s=0,t=0,g=1;[loop]for(int i=0;i<n;++i){int4 r=place(k+i);float2 q=(p+floor(c*a*1.5))/(c*a)-.5,b=floor(q);float v=0;
    [loop]for(int y=-1;y<=2;++y){float w=0;[loop]for(int x=-1;x<=2;++x)w+=cub(q.x-b.x-x)*value(r,int2(b)+int2(x,y));v+=w*cub(q.y-b.y-y);}
    s+=g*v;t+=g;g*=gain;c/=2;}return s/t;}
float2 turn(float2 p){p=abs(p);return float2(W,H)-abs(float2(W,H)-p);}   // past an edge, back again
float rect(float2 p,float x0,float y0,float x1,float y1,float r){float2 q=abs(p-float2(x0+x1,y0+y1)/2)-float2(x1-x0,y1-y0)/2+r;return length(max(q,0))+min(max(q.x,q.y),0)-r;}
float slope(float2 g,float k){return clamp((g.x*.55+g.y*.85)*k,-1,1);}   // the light from the top left on a height's slope
float3 vign(float3 c,float2 p,float k,float rx,float ry){return c*(1-k*ss(.45,1.25,length((p/float2(W,H)-.5)/float2(rx,ry))));}
float erf_(float x){return sign(x)*sqrt(1-exp(-1.2732*x*x));}
float soft(float2 p,float x0,float y0,float x1,float y1,float s){s*=1.41421;return .25*(erf_((x1-p.x)/s)+erf_((p.x-x0)/s))*(erf_((y1-p.y)/s)+erf_((p.y-y0)/s));}   // a blurred rectangle
// ---- Field
float dark(float2 p){int4 r=place(47);float2 q=(p-float2(121*4.794007,11*5.669291))/float2(4.794007,5.669291)-.5,b=floor(q);float s=0,t=0;   // the emblem, where the dragon's own screen shows it, its steps rounded
    [loop]for(int y=-3;y<=4;++y)[loop]for(int x=-3;x<=4;++x){float2 d=(b+float2(x,y)-q)*float2(4.794,5.669);int2 i=int2(b)+int2(x,y);float w=exp(-dot(d,d)/50.);t+=w;if(all(i>=0)&&all(i<r.zw))s+=w*value(r,i);}return s/t;}
float net(float2 p,int k,float c,float wide,int f,float2 tn,float2 gn,int o,int o2){   // broken smoky veins: the edges between the cells of points
    float2 u=p+float2(fb(p,f,o,.58,c*1.1,1)-.5,fb(p,f+o,o,.58,c*1.1,1)-.5)*c*float2(1.7,1.5),span=float2(W,H)+4*c;u=(u+2*c)/span;int2 from=place(k).xy+clamp(int2(u*float2(48,32)),0,int2(47,31))*int2(12,1);float a=1e9,b=1e9;
    [loop]for(int i=0;i<12;++i){float4 v=tP.Load(int3(from+int2(i,0),0));float2 e=(float2(v.r*255+v.g*65280,v.b*255+v.a*65280)/65535-u)*span/float2(1.8,1);float d=dot(e,e);if(d<a){b=a;a=d;}else if(d<b)b=d;}
    float e=sqrt(b)-sqrt(a),t=(fb(p,f+2*o,o2,.6,c*.45,1)-tn.x)/(tn.y-tn.x),q=wide*(.15+1.9*pow(ss(.45,.95,t),1.5));
    return (exp(-pow(max(e/q,1e-4),1.2))*.9+exp(-e/(wide*7))*.16)*ss(.30,.62,(fb(p,f+2*o+o2,5,.55,c*.8,1)-gn.x)/(gn.y-gn.x))*(.55+.75*t);}
float4 Field(float4 sp:SV_Position):SV_Target{float2 p=at(sp.xy);
    if(which==1){p=turn((p-float2(W/2-vw/2,0))*float2(W/vw,1)*1.25-float2(320,180));return float4(fb(p,0,4,.5,520,1),fb(p,4,4,.5,520,1),fb(p,8,8,.52,560,float2(1.5,.8)),fb(p,16,7,.55,360,float2(1.7,.8)))-.5;}   // the whole wide sky and a margin, in 4:3 too: it drifts
    if(which==2){float e=length((p-float2(1278,722))/float2(618,650));float m=ss(.42,.58,dark(p)*ss(1.004,.996,e));return float4(fb(p,23,3,.5,420,1)-.5,fb(p,26,5,.58,46,float2(1.5,1))-.5,sat(max(m*ss(.955,.945,e),ss(1.,.995,e)*ss(.945,.95,e))),0);}
    if(which==4)return float4(fb(p,31,3,.5,420,1),fb(p,34,5,.58,46,float2(1.5,1)),fb(p,39,3,.5,420,1),fb(p,42,5,.58,46,float2(1.5,1)))-.5;
    if(which==5)return float4(max(net(p,57,330,7.,0,float2(.095653,.901058),float2(.138660,.923900),8,6),net(p,58,150,4.,27,float2(.067975,.935907),float2(.078046,.915586),7,6)*.55),(fb(p,52,5,.5,500,1)-.100049)/.768813,0,0);
    return 0;}
// ---- Still
float4 field(float2 p){return tA.SampleLevel(S,float2((p.x-W/2)/vw+.5,p.y/H),0);}
float2 rise(float2 p,int c){return float2(field(p+float2(1,0))[c]-field(p-float2(1,0))[c],field(p+float2(0,1))[c]-field(p-float2(0,1))[c])/2;}
float3 stone(float2 p,int c,float3 tone,float rough){return sat(tone*(1+field(p)[c]*.22+slope(rise(p,c+1)*14*rough,1)*.46));}
float2 blurred(float2 p,float s){float2 g=0;float t=0;[loop]for(int y=-7;y<=7;++y)[loop]for(int x=-7;x<=7;++x){float2 o=float2(x,y)*s*.42;float w=exp(-dot(o,o)/(2*s*s));t+=w;g+=field(p+o).z*w*o;}return g/(t*s*s);}   // the slope of the shape, blurred
float2 tilt(float d0,float dx,float dy){return float2(dx-d0,dy-d0);}
// A recess whose outline is d: a bevelled lip, the shadow from the top left, its floor
float3 sink(float3 o,float d,float2 g,float w,float3 ground,float drop,float3 edge,float line_){
    float band=d<0&&d>-w?1:0;float lip=-slope(-g*band,1.35),a=ss(.7,-.7,d+w),ring=ss(.7,-.7,d)*(1-a);
    float3 f=ground*(.35+.65*sat(drop*1.35-.2));o=lerp(o,sat(o*.95+lip*.5),ring);o=lerp(o,f,a);
    float tl=sat(.55+slope(-g*(d<0&&d>-line_*3?1:0),2.2)*.9);return lerp(o,edge*tl,ss(line_,line_-1.4,abs(d+line_*.5))*.95);}
float3 silver(float3 o,float d,float2 g,float t,float3 c){o=lerp(o,o*.3,ss(t+3,t,abs(d-1.5))*.8);float tl=.72+.5*slope(g*(abs(d)<t?1:0),2.);return lerp(o,c*tl,ss(t*.62,t*.62-1.3,abs(d))*.9);}
float corner(float2 p){return max(rect(p,1284,131,2144,1262,0),-rect(p,1845,0,2400,456,0));}   // the right recess, the medal's corner left out
#define GRAD(f) tilt(f(p),f(p+float2(1,0)),f(p+float2(0,1)))
#define LEFT(q) rect(q,441,139,1184,969,0)
#define NAME(q) rect(q,681,1010,1103,1162,0)
#define RULE1(q) rect(q,399,91,1217,1196,4)
#define RULE2(q) rect(q,1257,91,2177,1305,4)
float4 Still(float4 sp:SV_Position):SV_Target{float2 p=at(sp.xy);float3 c=0;
    if(which==2){
        float shp=field(p).z,rl=clamp(slope(blurred(p,3)*9,1.1)+slope(blurred(p,9)*30,.8),-1,1);
        c=vign(stone(p,0,col(56,63,80),.55),p,.85,.5,.66)*(1-.42*shp);c=sat(c*(1-rl*.95)+col(140,154,186)*pow(sat(-rl),1.3)*.17);
        c*=1-.60*exp(-pow((p.x-1287.5)/760,2)-pow((p.y-656.5)/190,2));}
    if(which==4){
        c=vign(stone(p,0,col(34,39,50),.45),p,.55,.7,.95);float3 in_=stone(p,2,col(20,24,33),.35)*(1.35-.55*p.y/H),e=col(206,214,228);float2 q=p-float2(12,16);
        c=sink(c,LEFT(p)-15,GRAD(LEFT),15,in_,soft(q,441,139,1184,969,18),e,3.4);
        c=sink(c,NAME(p)-15,GRAD(NAME),15,in_,soft(q,681,1010,1103,1162,18),e,3.4);
        c=sink(c,corner(p)-15,GRAD(corner),15,in_,soft(q,1284,131,2144,1262,18)-soft(q,1845,131,2144,456,18),e,3.4);
        c=silver(c,RULE1(p),GRAD(RULE1),3.,col(200,208,224));c=silver(c,RULE2(p),GRAD(RULE2),3.,col(200,208,224));}
    if(which==5){
        float2 f=field(p).xy;c=col(15,17,20)*(.7+.9*f.y)+col(150,158,170)*f.x*.78;
        c=vign(c*(.55+.75*exp(-pow((p.x-900)/1300,2)-pow((p.y-200)/900,2))),p,.5,.62,.75);
        c*=1-.62*exp(-pow((p.x-1290)/640,4)-pow((p.y-600)/620,4));c*=1-.8*ss(1080,1200,p.y)*exp(-pow((p.x-1280)/900,4));
        c*=1-.93*ss(1.16,.95,length((p-float2(1297,600))/float2(590,592)));}
    return float4(c,1);}
)HLSL"
    R"HLSL(// ---- Mask: x the letters' shadow, y the red's glow, z the photo's body or the medal's light, w the film's words
float3 frame(int2 q){int w,h;tF.GetDimensions(w,h);q=clamp(q,0,int2(w,h)-1);return sat(tF.Load(int3(q,0)).rgb/max(light,.06));}
bool boxed(float2 p,float m){return LEFT(p)<m||NAME(p)<m;}
float cover(float3 c,float2 p){   // the sheets' letters, by screen
    if(which==1)return ss(.03,.22,mx(abs(c-col(0,0,19))));if(which==2)return ss(.03,.2,mx(c));
    return max(boxed(p,-4)?ss(.25,.6,mx(c)):0,ss(.22,.5,mx(c)-mn(c)));}
float lit(int2 q){return dot(pow(frame(q),2.4/2.2),1/3.);}   // as the sheets measured it: after the arcade's colour curve
float4 Mask(float4 sp:SV_Position):SV_Target{int2 q=int2(sp.xy);int w,h;tF.GetDimensions(w,h);float2 k=float2(vw/w,H/h),p=at(sp.xy);float4 o=0;
    if(which==3)return 0;
    float s=which==4?5:which==5?9:7,t=0,t2=0;
    [loop]for(int y=-6;y<=6;++y)[loop]for(int x=-6;x<=6;++x){float2 d=float2(x,y)*k;float3 c=frame(q+int2(x,y));float2 e=p+d;float g=exp(-dot(d,d)/(2*s*s));t+=g;
        if(which==5){bool words=e.y>1150;float l=mx(c),b=exp(-dot(d,d)/72);t2+=b;if(words)o.w+=ss(.05,.3,l)*b;else o.z+=min(l*3.2,1)*g;}
        else{o.x+=cover(c,e)*g;if(which==4){float r=exp(-dot(d,d)/512);t2+=r;o.y+=ss(.5,.8,c.r-max(c.g,c.b))*r;}}}
    return which==5?float4(0,0,ss(.08,.40,o.z/t),sat(o.w/t2*2.2)):float4(o.x/t,o.y/max(t2,1e-6),which==4&&length((p-float2(2017,269))/float2(155,185))<1?lit(q):0,0);}
// Mask at a place, its texels' steps rounded off (a quadratic spline)
float4 mask(float2 p){int w,h;tM.GetDimensions(w,h);float2 u=float2((p.x-W/2)/vw+.5,p.y/H),r=1/float2(w,h);return (tM.SampleLevel(S,u+r*float2(.25,.25),0)+tM.SampleLevel(S,u+r*float2(-.25,.25),0)+tM.SampleLevel(S,u+r*float2(.25,-.25),0)+tM.SampleLevel(S,u-r*.25,0))/4;}
// ---- Post
float medal(float2 p){float s=0;   // the arcade medal's light, its dots evened: the median of nine places a few points apart, four times
    [unroll]for(int n=0;n<4;++n){float v[9];float2 o=p+float2(n&1?1.6:-1.6,n&2?1.6:-1.6);
        [unroll]for(int i=0;i<9;++i){float2 e=o+float2(i%3-1,i/3-1)*3;v[i]=tM.SampleLevel(S,float2((e.x-W/2)/vw+.5,e.y/H),0).z;}
        float m=v[4];[unroll]for(int j=0;j<9;++j){int below=0,same=0;[unroll]for(int k=0;k<9;++k){below+=v[k]<v[j]?1:0;same+=v[k]==v[j]?1:0;}if(below<=4&&below+same>4)m=v[j];}
        s+=m/4;}
    return s;}
float4 sky(float2 p){return tA.SampleLevel(S,(turn(p)+float2(320,180))/float2(W,H)/1.25,0);}
float3 storm(float2 p){   // the title's night clouds: dark blue, lit on their edges, drifting slowly
    float2 a=float2(tim*9,tim*-2.5),b=float2(tim*14,tim*1.5);float2 w=sky(p+a*.6).xy*float2(520,300);
    float n=(sky(p+w+a).z+.5-.193721)/.762782,r=1-abs(2*(sky(p+w*.8+b).w+.5-.097107)/.761401-1),body=ss(.44,.8,n),fil=pow(sat(r),7)*ss(.38,.6,n);
    float d=(body*.40+fil*.56)*(1-.9*exp(-pow((p.x-1280)/900,4)-pow((p.y-700)/200,4)));
    float l=.62+.7*exp(-pow((p.x-620)/620,2)-pow((p.y-150)/300,2))+.35*exp(-pow((p.x-1980)/760,2)-pow((p.y-1210)/300,2)),hi=.78*(1-exp(-d*l/.78));
    return vign(sat(col(2,3,15)+col(64,104,150)*hi+col(120,150,170)*pow(sat(hi-.36),1.5)*.9),p,.5,.62,.75);}
float3 waves(float2 p){   // the sound leaving the plate to both sides
    float u=abs(p.x-1256)-445.5,env=ss(0,300,u)*exp(-max(u,0)/560);float3 c=col(1,2,12)+col(6,24,120)*exp(-pow((p.y-736)/330,2))*.55;
    static const float4 A[4]={float4(.0125,210,0,1),float4(.0183,150,1.3,.75),float4(.0271,95,2.1,.55),float4(.0094,255,.7,.45)};static const float3 C[4]={float3(70,140,255),float3(40,90,255),float3(110,170,255),float3(40,70,220)};
    [loop]for(int i=0;i<4;++i){float4 a=A[i];float ph=a.z-tim*(1.5+.35*i),th=u*a.x+ph,am=a.y*env*(.75+.25*sin(u*.0037+a.z*2-tim*.5)),y=736+sin(th)*am;
        float dy=cos(th)*a.x*am-sin(th)*am/560,s=abs(p.y-y)/sqrt(1+dy*dy);
        c+=C[i]/255*(ss(3.4,1.2,s)*.8+exp(-s/13)*.26+exp(-s/34)*.07)*(u>-20?1:0)*(.35+.65*exp(-max(u,0)/700))*a.w;}
    return vign(c,p,.35,.75,1.);}
float4 Post(float4 sp:SV_Position):SV_Target{float2 p=at(sp.xy);float3 c=tB.SampleLevel(S,sp.xy/res,0).rgb;
    if(which==1)c=storm(p)*(1-sat(mask(p-float2(5,7)).x*.75));
    if(which==2)c*=1-sat(mask(p-float2(5,7)).x*.9);
    if(which==3)c=waves(p)*(1-.6*soft(p,827,522,1718,1019,26));
    if(which==4){
        float e=length((p-float2(2017,269))/float2(139,166));
        if(e<1.03){float m=medal(p)-.345;m=sign(m)*sat(abs(m)-.03)*ss(1.03,1.,e)*(1-ss(360,380,p.y)*ss(.93,.88,e));m=clamp(m*5.5,-1,1);c=sat(c*sat(1-sat(-m)*1.1)+col(226,232,244)*sat(m));}
        c=c*(1-sat(mask(p-float2(4,5)).x*.5))+col(255,40,24)*mask(p).y*.55;}
    if(which==5){float4 m=mask(p);c=c*(p.y<=1150?1-m.z:1)*(1-m.w)+col(255,20,10)*exp(-pow((p.x-1325)/90,2)-pow((p.y-240)/60,2))*.05;}
    return float4(sat(c+(h21(sp.xy)-.5)/255),light);}
)HLSL";
}  // namespace mk5screens
