#pragma once
// MK3 Remastered's select screen (mk3_select.hpp; the user's pick by the sheet of 27/12/2026): the same passes as MK1's
// (mk5_select_shader.hpp, whose kHead comes first), a wall of its own: slabs of polished marble, a steel frame held by
// screws, the cursors as lit tubes, letters of steel, a floor that mirrors. Lengths are in 1440ths of the picture's height.
namespace mk5select {
inline constexpr char kShader3[] = R"HLSL(#define SHEET float2(5760,1472)   // fifteen portraits of 384 x 472 a row, plain and confirmed, then three bands of letters 176 high
#define LETTERS 944
#define Z 1440.
#define FY 1283.                                   // where the wall meets the floor
static const float2 C0=float2(-512,378),CP=float2(254,368.5),CH=float2(116,168);   // the grid: the first portrait's middle, the way to the next, their half size
float2 U(float2 p){return p*Z;}                    // from the picture's middle and its top
float2 at(int i){return C0+CP*float2(uint(i)%5,uint(i)/5);}
float px(float d){return sat(.5-d*res.y/Z);}
float rr(float2 u,float2 c,float2 h,float r){return box(u-c,h-r)-r;}
float cell(float2 u,out int id){int2 c=clamp(int2(floor((u-C0)/CP+.5)),0,int2(4,2));id=c.y*5+c.x;return rr(u,at(id),CH,5);}
static const float2 OC=float2(-4,738.5)+float2(0,0),OH=float2(664,566.5);   // the frame: its middle, its half size
float outer(float2 u){return rr(u,OC,OH,16);}
uint mode(int i){return cells>>(2*i)&3;}           // how the arcade shows it: 0 plain, 1 confirmed, 2 the flash between
float3 port(int i,float2 u,float l){float2 q=clamp((u-at(i))/CH*.5+.5,.004,.996);return tP.SampleLevel(S,(float2(i,mode(i)==1)+q)*float2(384,472)/SHEET,l+max(0,log2(472*Z/(336*res.y)))).rgb;}
static const float3 KEY=normalize(float3(-.55,-.75,.62)),HALF=normalize(normalize(float3(-.55,-.75,.62))+float3(0,0,1));
float lamp(float2 u){float2 a=(u-float2(-1030,-60))/float2(1050,820),b=(u-float2(0,120))/float2(1050,760);return exp(-dot(a,a))*2.6+exp(-dot(b,b))*1.55+.20;}
// what the steel mirrors: a soft lamp above on the left, the dark room below, a thin horizon
float env(float3 n,float x){float ry=2*n.z*n.y,rx=2*n.z*n.x;return .10+.95*exp(-pow((ry+.62)/.30,2))*(.5+.5*exp(-pow((rx+.45)/.7,2)))+.40*exp(-pow((ry+.05)/.16,2))*(.6+.4*sin(x/310+1.1))+.12*exp(-pow((ry-.55)/.25,2));}
#define C1 float3(.03,.92,.10)
#define C2 float3(1.0,.035,.025)
bool on(int s){return s?cur.w>0:cur.z>0;}          // a fighter stands there
bool choosing(int s){return s?cur.w==1:cur.z==1;}  // his cursor shows: the arcade takes it away once he is chosen
float pulse(){return .92+.08*sin(tim*5.);}
float2 mid(int s){return at(s?cur.y:cur.x);}
float ring(float2 u,int s){return rr(u,mid(s),CH+6,11);}
bool both(){return choosing(0)&&choosing(1)&&cur.x==cur.y;}   // on one portrait: a half each, cut on the slant
float half_(float2 u,int s,float w){if(!both())return 1;float2 q=(u-mid(0))/CH;float k=sm(-w,w,q.x+q.y);return s?k:1-k;}
float3 near_(float2 u,int s,float w){if(!choosing(s))return 0;float t=abs(ring(u,s));return (exp(-t/26)*.9+exp(-t/90)*.30)*(s?C2:C1)*half_(u,s,w)*pulse();}
float fighter(int s,float2 p,float l){return (p.x<0)==(s==0)?tF.SampleLevel(S,Q(p),l).a:0;}
// ---- the wall: every slab cut from its own place in the block
float vein(float2 q,float s,float w,float2 off,float k,float seed){float v=abs(fbm((q+off*k+float2(q.y*.55,0))/s+seed,6)-.5);return exp(-v/w);}
float screw(float2 u,out float slot){   // on every crossing of the frame's bars
    float2 g0=float2(-647,192),d;float r=1e9;slot=0;[unroll]for(int i=0;i<2;++i)[unroll]for(int j=0;j<2;++j){
        int a=clamp((int)floor((u.x+647)/254)+i,0,5),b=clamp((int)floor((u.y-192)/368.5)+j,0,3);float2 c=float2(a==0?-647:a==5?639:-385+254*(a-1),b==0?192:b==3?1294:562+368.5*(b-1));d=u-c;float l=length(d);if(l<r){r=l;float t=fmod(a*37.+b*61.,180.)*PI/180;slot=sm(2.1,.9,abs(d.x*sin(t)-d.y*cos(t)))*sm(7.,5.5,l);}}
    return sm(9.,5.5,r);}
bool upright(float2 u){float x=u.x+668;if(x<40||u.x>=604)return true;return frac((u.x+396)/254)*254<22&&u.x>-400&&u.x<604;}
// The stone once: the wall's marble (its colour, height in a); on the frame the steel's wear, its brushing and its depth, height in a
float4 Scene(float4 sp:SV_Position):SV_Target{float2 u=U(P(sp.xy));float o=outer(u);
    if(o<1){int id;float c=cell(u,id),d=clamp(-max(o,-c),0,60),lip=rr(u,OC,OH-15,8);float slot,s=screw(u,slot);
        float wear=fbm(u/70+3,6),br=upright(u)?fbm(u/float2(2.2,120)+9,3)-.5:fbm(u/float2(160,2.2)+5,3)-.5;
        float h=11*sm(0,10,d)-(o>-24?3.2*exp(-pow(lip/2.4,2)):0)+3.5*s-3*slot+br*1.2+wear*1.5;return float4(wear,br,d,h);}
    float2 bs=float2(690,476),g=(u-float2(-1065,-62))/bs,i=floor(g),e=(.5-abs(frac(g)-.5))*bs;float jd=min(e.x,e.y);
    float4 r=float4(h22(i+float2(1,3)),h22(i+float2(11,7))),t=float4(h22(i+float2(5,21)),h22(i+float2(31,2)));
    float2 q=float2(r.x>.5?u.x:-u.x,r.y>.5?u.y:Z-u.y)+t.xy*float2(3900,2700)+float2(1280,0);
    float2 w=(float2(fbm(q/300+3,6),fbm(q/300+41,6))-.5)*300;
    float cl=clamp((fbm((q+w*.8)/float2(210,150)+7,6)-.5)/.125,-2,2);
    float v1=vein(q,620,.0075,w,.9,13)*sm(.42,.62,fbm(q/260+23,3)),v2=vein(q,260,.012,w,.7,29)*sm(.45,.7,fbm(q/180+51,3)),v3=vein(q,420,.05,w,1.1,37);
    float cr=fbm(u/7,3)*.6+fbm(u/26+3,3)*.4,seam=sm(3.2,.6,jd);
    float3 a=float3(.050,.057,.053)*exp(.34*cl)+float3(.036,.040,.036)*v3+float3(.15,.16,.145)*(v1*.62+v2*.28);a*=(.72+.56*cr)*(.90+.20*r.z)*(1-.85*seam);
    return float4(a,(fbm(u/420+17,3)-.5)*30+3*sm(0,7,jd)+cr*.5+(r.w*frac(g.x)*bs.x+t.z*frac(g.y)*bs.y)*.012);}
)HLSL"
    R"HLSL(float hh(float2 p){return tA.SampleLevel(S,Q(p),0).a;}
// torches: MK1's, none here. stone: the surface for each frame's light: the steel's slope, the wall's lightness, how much is steel
struct Baked{float4 still:SV_Target0;float4 torches:SV_Target1;float4 stone:SV_Target2;};
Baked Bake(float4 sp:SV_Position){float2 p=P(sp.xy),u=U(p);float4 g=tA.SampleLevel(S,Q(p),0);float o=outer(u),steel=px(o),l=lamp(u),e=max(1/res.y,1/Z);bool st=o<1;
    float2 G=float2(hh(p+float2(e,0))-hh(p-float2(e,0)),hh(p+float2(0,e))-hh(p-float2(0,e)))/(2*e*Z);if(!st&&o<2.5)G=0;G=clamp(G,-3,3);
    float3 n=normalize(float3(-G*(st?.42:.35),1)),c;
    if(st){float wear=g.x,br=g.y,d=g.z,v=env(n,u.x+1280+wear*90);
        c=(float3(.060,.064,.066)*(sat(dot(n,KEY))*.75+.10)+float3(.62,.66,.68)*(pow(v,1.5)*(.45+1.1*wear)*(.75+1.5*br))*.62)*(.55+.42*l);
        c*=(1-.55*sm(.50,.66,wear)*sm(6,1,d))*(1-.5*exp(-d/2));c=lerp(.006,c,steel);}
    else{c=g.rgb*l*(.25+1.05*sat(dot(n,KEY)))*float3(1,1.02,.98)+float3(.80,.86,.82)*pow(sat(dot(n,HALF)),60)*.11*l*sat(lum(g.rgb)*30);
        c*=1-.72*sm(30,-30,outer(u-float2(20,26)));}   // the frame's shadow on it
    Baked b;b.still=float4(max(c,0),1);b.torches=0;b.stone=float4(st?n.xy:0,st?0:lum(g.rgb),st?1:0);return b;}
// ---- a portrait behind its glass, set back in the frame; the cursors' light on it
float3 pic(int i,float2 u,float l){float2 q=u-at(i)+CH,k=2*CH-q;float3 c=lin(port(i,u,l));
    if(i==7){float e=1.6;float2 G=float2(lum(lin(port(i,u+float2(e,0),l)))-lum(lin(port(i,u-float2(e,0),l))),lum(lin(port(i,u+float2(0,e),l)))-lum(lin(port(i,u-float2(0,e),l))))/(2*e);
        float v=env(normalize(float3(-G*8,1)),q.x*3);c=(c*.65+float3(.55,.58,.58)*pow(lum(c),.6)*v*.42)*1.1;}   // the dragon: polished metal
    if(mode(i)==2)c=lerp(c,1,.85);
    q=max(q,0);k=max(k,0);c*=(1-.62*exp(-q.y/15))*(1-.45*exp(-q.x/12))*(1-.25*exp(-k.x/7))*(1-.18*exp(-k.y/8))*.98;
    float2 f=q/(2*CH);c+=float3(.8,.9,1)*.035*sm(0,.25,f.x-f.y*.55-.1)*sm(.62,.3,f.x-f.y*.55);
    [unroll]for(int s=0;s<2;++s)c+=near_(u,s,.5)*.11;return c;}
float3 tube(float2 u,float3 c){[unroll]for(int s=0;s<2;++s)if(choosing(s)){float t=abs(ring(u,s));float k=exp(-pow(t/4.6,4))*half_(u,s,.02);c=lerp(c,((s?C2:C1)*1.25+exp(-pow(t/1.9,2))*.75)*pulse(),k);}return c;}
// The wall, the frame and the portraits under the cursors' light
float3 above(float2 u,float l){float2 q=Q(u/Z);float3 c=tG.SampleLevel(S,q,0).rgb;float4 m=tI.SampleLevel(S,q,0);
    [unroll]for(int s=0;s<2;++s)if(choosing(s)){float2 d=u-mid(s);float lit=clamp(.35+.9*(.3-.6*dot(m.xy,sign(d))),0,2);c+=near_(u,s,.5)*(m.w>.5?lit*.42:.30*(.6+8*m.z));}
    int id;float k=cell(u,id);c=lerp(c,pic(id,u,l),px(k));return tube(u,c);}
float4 Floor(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy),u=U(p);float o=outer(u);float3 c;
    if(u.y<FY||o<0){c=above(u,0);
        if(o>0){[unroll]for(int s=0;s<2;++s)if(on(s)){float f=0;[loop]for(int j=0;j<8;++j){float t=j*2.39996;f+=fighter(s,(u-float2(8,16)+22*sqrt((j+.5)/8.)*float2(cos(t),sin(t)))/Z,2.5);}c*=1-.55*f/8;}}   // the fighters' shadows
        return float4(max(c,0),1);}
    // the floor: dark granite, a mirror gone soft
    float f=sat((u.y-FY)/(Z-FY)),y=u.y-FY,grain=.35+.3*fbm(u/float2(90,8)+3,3),rip=(fbm(u/float2(60,7)+31,4)-.5)*16*f;
    float3 m=0;[loop]for(int j=0;j<12;++j){float r=sqrt((j+.5)/12.)*2,t=j*2.39996;m+=above(float2(u.x+rip*.7+cos(t)*r*3.5,min(FY-y+rip+sin(t)*r*5,FY-1)),2.5);}m/=12;
    c=float3(.030,.034,.032)*(.5+1.2*grain)*(.6+.9*exp(-u.x*u.x/1e6))+m*(.40-.12*f)*(.75+.5*grain);c*=1-.48*exp(-y/9);
    c*=1-.75*sm(16,-4,rr(u,float2(OC.x,1305),float2(OH.x+6,6),6));
    // the fighters in it, and where their feet stand
    [unroll]for(int s=0;s<2;++s)if(on(s)){float foot=0;[loop]for(int k=-3;k<=3;++k)foot+=fighter(s,float2(u.x+k*13,1298)/Z,2)*exp(-k*k*.18);c*=1-.75*sat(foot/3)*exp(-pow((u.y-1306)/14,2));
        float v=2*1312-u.y;if(u.y>1300){float4 a=0;[loop]for(int n=0;n<8;++n){float r=sqrt((n+.5)/8.)*2,t=n*2.39996;float4 b=tF.SampleLevel(S,Q((float2(u.x,v)+float2(cos(t)*3,sin(t)*5)*r)/Z),1);b.a*=(u.x<0)==(s==0);a+=float4(lin(b.rgb)*b.a,b.a);}a/=8;c=c*(1-.55*a.a)+a.rgb*.20;}}
    return float4(max(c,0),1);}
)HLSL"
    R"HLSL(float3 film(float3 c){c*=1.02;return pow(sat(lerp(c,.7+.3*tanh((c-.7)/.3),step(.7,c))),1/2.2);}
float4 Post(float4 sp:SV_Position):SV_Target{float2 q=sp.xy/res,p=P(sp.xy),u=U(p);float3 c=tB.SampleLevel(S,q,0).rgb,b=0;
    [loop]for(int i=2;i<7;++i){float2 o=exp2(i)/res*.6;float3 s=0;[unroll]for(int j=0;j<4;++j)s+=max(tB.SampleLevel(S,q+o*float2(j&1?1:-1,j&2?1:-1),i).rgb-.75*(1-i*.08),0);b+=s*.25*(i<4?.12:.11);}
    int id;float d=cell(u,id),in_=px(d);float hot=max(c.r,max(c.g,c.b))*(1-in_);if(in_>0)c=lerp(c,tube(u,pic(id,u,0)),in_);
    c+=b;float2 v=float2((q.x-.5)*hw/.88889,q.y-.5);c*=1-.95*max(dot(v,v)-.08,0);c=film(c)+(h21(sp.xy)-.5)/255;
    float4 t=tT.SampleLevel(S,q,0);uint row=min(uint(q.y*254),253u);return float4((c*(1-t.a)+t.rgb)*light*((rows[row>>7][(row>>5)&3]>>(row&31))&1),1-sm(1.2,2.6,hot)*(1-t.a));}
// ---- the letters: brushed steel standing off the wall
float ink(float2 q,int b){return any(q<0)||q.x>=400||q.y>=22?0:tP.SampleLevel(S,(q*8+float2(0,LETTERS+176*b))/SHEET,0).r;}
float soft(float2 q,int b,float r){float s=ink(q,b)*2;[unroll]for(int i=0;i<8;++i)s+=ink(q+r*(i&1?.6:1)*float2(cos(i*.7854),sin(i*.7854)),b);return s*.1;}
float sharp(float2 q,int b){float w=clamp(254/res.y*.55,.10,.4);return sm(.62-w,.62+w,soft(q,b,.30));}   // the light of the arcade's letter: under it, its shadow
static const float2 PX=float2(.0033292,.0039370);   // an arcade pixel
float4 steel_(float2 p,int b,float top){float2 q=p/PX+float2(200,-top);if(any(q<-4)||q.x>404||q.y>27)return 0;float2 one=1/(Z*PX);   // one: a unit here in the band's pixels
    float a=sharp(q,b),s1=0,s2=0;[loop]for(int i=0;i<16;++i){float r=sqrt((i+.5)/16.),t=i*2.39996;float2 d=float2(cos(t),sin(t))*r;s1+=sm(.4,.8,ink(q-(float2(9,12)-d*11)*one,b));s2+=sm(.4,.8,ink(q-(float2(4,3)-d*4)*one,b));}
    float sh=1-(1-.75*sat(s1/16*1.2))*(1-.6*s2/16);
    float2 g=0;[unroll]for(int j=0;j<8;++j){float2 d=float2(cos(j*.7854),sin(j*.7854));g+=d*(sm(.4,.8,ink(q+d*2.2*one,b))+sm(.4,.8,ink(q+d*4.5*one,b))+sm(.4,.8,ink(q+d*7*one,b)));}
    float2 u=U(p);float br=fbm(u/float2(160,2.2)+5,3)-.5,br2=fbm((u+float2(0,1))/float2(160,2.2)+5,3)-.5;float3 n=normalize(float3(g*-.105-float2(0,(br2-br)*.26),1));
    float y=(p.y/PX.y-top-(b?7:3))/(b?9:16);float3 c=float3(.62,.65,.67)*(.30+.85*env(n,u.x+1280))+float3(.95,.97,1)*pow(sat(dot(n,HALF)),30)*.55;c*=1.12-.50*sm(.2,.95,y);
    return float4(film(c)*a,max(a,sh));}
float4 number(float2 p,int s){float2 u=U(p),c=mid(s)+(s?float2(CH.x-37,CH.y-38):float2(34-CH.x,CH.y-38)),q=(u-c)/float2(3.3,3.65)+float2(16,11);if(any(q<0)||q.x>=32||q.y>=22)return 0;q.x+=32*s;
    float w=clamp(480/res.y*.35,.12,.4),a=sm(.5-w,.5+w,soft(q,2,.5)),d=0,g=0;[loop]for(int i=0;i<16;++i){float r=sqrt((i+.5)/16.),t=i*2.39996;float2 o=float2(cos(t),sin(t))*r;d+=ink(clamp(q+o*2.6,float2(32*s,0),float2(32*s+31.9,21.9)),2);g+=ink(clamp(q+o*6,float2(32*s,0),float2(32*s+31.9,21.9)),2);}
    float3 k=s?C2:C1;d=.8*sat(d/16*1.6);float3 glow=pow(k*g/16*.35,1/2.2)*.6*d;return float4(film(k*1.1+.10)*a+glow*(1-a),max(a,d));}
float4 Text(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy);float4 o=steel_(p,0,8);float4 z=steel_(p,1,229);o=o*(1-z.a)+z;
    [unroll]for(int s=0;s<2;++s)if(choosing(s)){float4 n=number(p,s);o=o*(1-n.a)+n;}return o;}
)HLSL";
}  // namespace mk5select
