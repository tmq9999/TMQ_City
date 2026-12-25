#include "Valley.h"
#include "Architecture.h"
#include "Transport.h"
#include "TreeBranch.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace TMQ
{
namespace valley
{
struct Random
{
    unsigned s=355373;
    double next(){s=1664525u*s+1013904223u;return double(s>>8)/16777216.;}
    double range(double a,double b){return a+(b-a)*next();}
};
double river(double y)
{
    const double d=y-20;
    return 55+17*std::sin(d/55)+8*std::sin(d/23)+7*(1-std::cos(d/46));
}
double width(double y){return 24+3*std::cos((y-20)/35);}
Color mix(Color a,Color b,double amount)
{
    Color c=0;
    for(int s=0;s<=16;s+=8)
        c|=unsigned(((a>>s)&255)*(1-amount)+((b>>s)&255)*amount)<<s;
    return c;
}
// Continuous, seeded vegetation bands keep separate district builds seamless.
double field(double x,double y)
{
    const int i=int(std::floor(x)),j=int(std::floor(y));
    const auto sample=[](int a,int b){
        unsigned s=unsigned(a)*0x9e3779b9u+unsigned(b)*0xc2b2ae3du+0x4c7a56b3u;
        s=(s^(s>>15))*0x7feb352du;
        s=(s^(s>>16))*0x846ca68bu;
        return ((s^(s>>16))&65535)/65535.;
    };
    const double a=x-i,b=y-j,u=a*a*(3-2*a),v=b*b*(3-2*b);
    return (sample(i,j)*(1-u)+sample(i+1,j)*u)*(1-v)
         + (sample(i,j+1)*(1-u)+sample(i+1,j+1)*u)*v;
}
double smooth(double a,double b,double v)
{
    const double t=std::clamp((v-a)/(b-a),0.,1.);
    return t*t*(3.-2.*t);
}
// Vary the water line without moving the logical centre of any playable
// tile. Both the bank tessellator and all riparian growth use this surface.
double shoreLine(double y,double side)
{
    return -.85+.82*(field(y*.26,side*17.3)-.5)+.25*(field(y*1.08,side*7.7)-.5);
}
double shoreFloor(double x,double y)
{
    const double side=x<river(y)?-1.:1.;
    const double edge=shoreLine(y,side);
    const double bias=std::abs(x-river(y))-width(y);
    const double u=std::clamp((bias-edge)/(1.39-edge),0.,1.);
    const double relief=(field(x*1.47,y*1.19)-.5)*.124+(field(x*.59,y*.43)-.5)*.195;
    return -1.16+1.16*(.51*u+.49*u*u*(3.-2.*u))+relief*(4.*u*(1.-u));
}
double height(double x,double y)
{
    // A perfectly level buildable area blends into the foothills. Rounded
    // corners avoid the diagonal folds produced by a square distance field.
    const double u=std::max(0.,std::abs(x)-235.);
    const double v=std::max(0.,std::abs(y)-235.);
    const double d=std::sqrt(u*u+v*v);
    if(d<=0.)return 0.;
    const double warp=field(x*.0031+21.,y*.0031+5.)-.5;
    const double along=.8*x+.6*y+warp*127.,across=.8*y-.6*x;
    const double hills=field(along/154.,across/123.+7.);
    const double ridge=field(along/328.+19.,across/244.);
    const double low=field(across/68.,along/85.+31.);
    const double rough=field(x/35.+7.,y/46.);
    const double foothills=smooth(0.,136.,d)*(9.+23.*hills+9.*low+2.5*rough);
    const double saddle=1.-.66*smooth(130.,291.,d+warp*85.);
    const double highlands=smooth(145.,502.,d+warp*157.)*(24.+53.*ridge+20.*hills+6.*low);
    const double horizon=smooth(467.,1010.,d+warp*200.)*(15.+30.*ridge+9.*hills);
    // Keep the narrow watercourse flat but make distant tributary slopes
    // respond to its broad meanders, independent of the shoreline ripples.
    const double farBank=55.+17.*std::sin((y-20.)/55.)+7.*(1.-std::cos((y-20.)/46.));
    const double clearance=std::abs(x-farBank);
    return (foothills*saddle+highlands+horizon)*smooth(37.,182.,clearance);
}
Color grass(double x,double y,double h)
{
    const double f=.53*field(x*.018,y*.018)+.32*field(x*.044+8.,y*.059)+.15*field(x*.125,y*.118);
    const double wet=std::clamp((width(y)+25.-std::abs(x-river(y)))/23.,0.,1.);
    const Color meadow=mix(mix(0x526e3b,0xa0a95d,f),0x536e40,wet*.42);
    const double elevation=smooth(.1,33.,h);
    const Color forest=mix(0x3d6246,0x71804e,.72*field(x*.01+3.,y*.01)+.28*f);
    return mix(mix(meadow,forest,elevation),0x647b74,.67*smooth(46.,119.,h));
}
using Index=std::map<std::pair<int,int>,std::string>;

// Block faces are recessed between vertical piers. Keep everything within
// the existing foundation so the construction and navigation grids agree.
void bankFoundation(Geometry& g,int x,int z)
{
    const double cx=x*10.,cy=z*10.;
    bool touchesSlope=false;
    for(double y:{cy-5.,cy,cy+5.})
        if(std::abs(cx-river(y))-width(y)<6.5)touchesSlope=true;
    if(!touchesSlope)return;
    const Vec c{cx,cy,0.};
    g.quad({cx-4.92,cy-4.92,.008},{cx+4.92,cy-4.92,.008},
           {cx+4.92,cy+4.92,.008},{cx-4.92,cy+4.92,.008},grass(cx,cy,0));
    for(int i=0;i<4;++i){
        const double nx=i==0?1.:i==2?-1.:0.,ny=i==1?1.:i==3?-1.:0.;
        auto pos=[&](double u,double depth,double h){return Vec{c.x+nx*depth-ny*u,c.y+ny*depth+nx*u,h};};
        auto panel=[&](double u,double depth,double z0,double w,double thick,double h,Color col){
            g.box(pos(u,depth,z0+h*.5),{w,thick,h},col,90.*(i+1));
        };
        // Battered seawall, mineral tide line and individual precast cap stones.
        g.quad(pos(-4.92,4.92,.008),pos(-4.92,4.98,-1.34),pos(4.92,4.98,-1.34),pos(4.92,4.92,.008),QuayTag|0x8d8c80);
        for(int k=0;k<8;++k){
            const double u=-4.375+1.25*k;
            panel(u,4.875,-.146,1.238,.236,.157,QuayTag|(k%3==0?0xafaca2:0xbdbbb2));
            if(k%2==0)panel(u-.54,4.93,-1.28,.139,.124,1.137,QuayTag|0x8b887f);
            panel(u,4.954,-.446,.098,.053,.082,0x333a37);
        }
        panel(4.93,4.93,-1.29,.135,.136,1.143,QuayTag|0x8a897e);
    }
}

constexpr double Tau=6.283185307179586;

// Each crown lobe has its own tilt, winding, width, leaf colour and shaded underside.
void foliage(Geometry& g,Vec p,double rx,double ry,double rz,Color base,Random& rng,int sides=5)
{
    Vec low[7],high[7];
    const double angle=rng.range(0,Tau);
    const Vec top{p.x+rx*rng.range(-.22,.22),p.y+ry*rng.range(-.22,.22),p.z+rz};
    const Vec bottom{p.x,p.y,p.z-rz*.85};
    const Color dark=mix(base,0x162e20,.32),lit=mix(base,0xb5c37a,rng.range(.08,.23));
    for(int i=0;i<sides;++i){
        const double a=angle+Tau*(i+rng.range(-.097,.097))/sides;
        const double r=rng.range(.82,1.18),t=rng.range(.71,1.04);
        low[i]={p.x+std::cos(a)*rx*r,p.y+std::sin(a)*ry*r,p.z-rz*rng.range(.13,.54)};
        high[i]={p.x+std::cos(a+.34)*rx*t,p.y+std::sin(a+.34)*ry*t,p.z+rz*rng.range(.21,.73)};
    }
    for(int i=0;i<sides;++i){
        const int j=(i+1)%sides;
        g.triangle(bottom,low[j],low[i],dark);
        g.triangle(low[i],low[j],high[i],mix(dark,base,rng.range(.44,1.)));
        g.triangle(high[i],low[j],high[j],mix(base,lit,rng.range(.03,.56)));
        g.triangle(high[i],high[j],top,mix(base,lit,rng.range(.44,1.)));
    }
}

// Needled boughs grow in irregular whorls. A small, shaded core supplies
// depth beneath the masked twigs without a stack of solid conical skirts.
void fir(Geometry& g,double x,double y,double z,double h,Random& rng,int quality)
{
    const Color spruce=mix(0x1d3c30,0x465e36,rng.next());
    const double leanX=rng.range(-.054,.054)*h,leanY=rng.range(-.04,.04)*h;
    const double radius=h*rng.range(.152,.23),phase=rng.range(0,Tau);
    const int lobes=quality==2?8:5;
    Random twig{rng.s^0x36156ce9u};
    for(int i=0;i<lobes;++i){
        const double t=(i+twig.range(.06,.44))/lobes;
        const double a=phase+2.39996323*i;
        const double extent=radius*(1.-.61*t);
        const Vec center{x+leanX*t+std::cos(a)*extent*.21,
                         y+leanY*t+std::sin(a)*extent*.21,z+h*(.345+.608*t)};
        const Color pine=mix(spruce,0x759252,.04+.21*t);
        foliage(g,center,extent*.285,extent*rng.range(.245,.315),h*(.066-.013*t),
                mix(pine,0x11271d,.52),rng,4);
        const int boughs=quality==2?13:8;
        for(int j=0;j<boughs;++j){
            const double angle=a+Tau*(j+twig.range(-.3,.3))/boughs;
            const double pitch=twig.range(-.49,.27)+.85*t;
            const double co=std::cos(angle),si=std::sin(angle);
            const double rise=std::sin(pitch),run=std::cos(pitch);
            const double l=extent*twig.range(.74,1.28)+.011*h;
            const double roll=twig.range(-.89,.89);
            const double w=l*twig.range(.279,.353);
            const double flat=w*std::cos(roll),tilt=w*std::sin(roll);
            const double offset=extent*twig.range(.03,.39);
            const Vec root{center.x+offset*co,center.y+offset*si,center.z+twig.range(-.038,.028)*h};
            const Vec tip{root.x+co*run*l,root.y+si*run*l,root.z+l*rise};
            const Vec halfWidth{-si*flat-co*rise*tilt,co*flat-si*rise*tilt,run*tilt};
            const Color tone=mix(0xb1c1ac,0xfaffea,twig.range(.18,.88));
            g.sprigs.push_back({root,tip,halfWidth,0x08000000u|tone});
            if(quality==2 && j%5==1 && i<6){
                const Vec join{x+leanX*t*.55,y+leanY*t*.55,center.z+.015*h};
                const Vec elbow{root.x+co*l*.21,root.y+si*l*.21,root.z-.025*h};
                tree_detail::Branch(g,join,elbow,tree_detail::Along(root,tip,.68),
                                    .0065*h,.0016*h,0x544235,3);
            }
        }
    }
}

// The distant canopy is composed entirely of intersecting masked branch
// sprays. Their varying pitches also keep the canopy visible from above.
void distantTree(Geometry& g,double x,double y,double floor,double h,Random& rng)
{
    const double a=rng.range(0,Tau);
    const double family=rng.next();
    const bool spruce=family<.29,wide=family>.75;
    const double r=h*(spruce?rng.range(.115,.201):wide?rng.range(.33,.49):rng.range(.21,.345));
    const Color bark=0x40000000u|0x494638;
    const double lean=rng.range(-.114,.114)*h;
    const Vec fork{x+lean*.48,y-lean*.21,floor+.55*h};
    Vec trunk[3];
    for(int i=0;i<3;++i)trunk[i]={x+.023*h*std::cos(a+i*Tau/3.),y+.023*h*std::sin(a+i*Tau/3.),floor-.54};
    for(int i=0;i<3;++i)g.triangle(trunk[i],trunk[(i+1)%3],fork,bark);
    const int count=(h>7.5?6:4)+int(rng.next()*3);
    const Color tint=spruce?mix(0x768f89,0xc3d8b3,rng.next()):mix(0x8fafa1,0xf4e7ad,rng.next());
    const double bias=rng.range(-.17,.185);
    for(int i=0;i<count;++i){
        const double angle=a+2.39996323*i+rng.range(-.41,.41);
        const double u=std::cos(angle),v=std::sin(angle);
        const bool central=i<2;
        const double elevation=central?(spruce?.64:.573):rng.range(.38,.62)+bias*u*.59;
        const double rise=central?rng.range(.68,.863):rng.range(.27,.539);
        const double offset=central?r*.04:r*rng.range(.17,.68);
        const double run=central?r*.13:r*rng.range(.3,1.03);
        const Vec root{x+lean*.34+u*offset,y+v*offset,floor+h*(elevation-.5*rise)};
        const double yaw=angle+rng.range(-.37,.37);
        const Vec tip{root.x+std::cos(yaw)*run,root.y+std::sin(yaw)*run,root.z+rise*h};
        const double w=r*(central?(spruce?.617:.81):rng.range(.37,.75));
        const double roll=rng.range(-.69,.69), pitch=std::atan2(rise*h,run);
        const double across=w*std::cos(roll),tilt=w*std::sin(roll);
        const Vec halfWidth{-std::sin(yaw)*across-std::cos(yaw)*std::sin(pitch)*tilt,
            std::cos(yaw)*across-std::sin(yaw)*std::sin(pitch)*tilt,std::cos(pitch)*tilt};
        g.sprigs.push_back({root,tip,halfWidth,0x10000000u|mix(tint,0xf4f9de,rng.range(.02,.25))});
    }
}
// A scanned branch follows the long axis of each quad. Its width vector
// rotates about the stem so an aerial camera sees irregular overlapping leaves
// instead of a row of equally spaced, edge-on planes.
void leafSprays(Geometry& g,Vec center,Vec radius,double outward,bool upper,int quality,Random& rng)
{
    if(!quality)return;
    const int count=quality==2?(upper?25:17+int(rng.next()*4)):10;
    const double phase=rng.range(0,Tau);
    const double span=(radius.x+radius.y+radius.z)/3.;
    const Color tint=mix(0x98b19b,0xfaf3ce,rng.range(.12,.95));
    for(int i=0;i<count;++i){
        const double a=phase+i*2.39996323+rng.range(-.24,.24);
        const double bearing=upper?a:outward+std::sin(a)*1.92;
        const double dx=std::cos(bearing),dy=std::sin(bearing);
        const double angle=upper?rng.range(.05,1.44):rng.range(-.53,1.19);
        const double radial=rng.range(.035,.61)*std::cos(angle);
        const Vec root{center.x+dx*radius.x*radial,center.y+dy*radius.y*radial,
                       center.z+radius.z*(.29*std::sin(angle)+rng.range(-.26,.19))};
        const double length=span*rng.range(.69,1.19);
        const double yaw=bearing+rng.range(-.48,.48);
        const double u=std::cos(yaw),v=std::sin(yaw),s=std::sin(angle),c=std::cos(angle);
        const Vec tip{root.x+u*c*length,root.y+v*c*length,root.z+s*length};
        const double roll=rng.range(-1.49,1.49),widthScale=length*rng.range(.206,.265);
        const double across=std::cos(roll)*widthScale,tilt=std::sin(roll)*widthScale;
        const Vec halfWidth{-v*across-u*s*tilt,u*across-v*s*tilt,c*tilt};
        g.sprigs.push_back({root,tip,halfWidth,mix(tint,0xffffff,rng.range(.01,.54))});
    }
}

void tree(Geometry& g,double x,double y,double z,double h,Random& rng,bool pine)
{
    const double distance=std::max(std::abs(x),std::abs(y));
    const int quality=distance<138.?2:distance<237.?1:0;
    const Color bark=mix(0x47372a,0x796448,rng.next());
    Random wood{rng.s^0xf21e2a3u};
    const double radiusBase=h*rng.range(.019,.032);
    const double lean=wood.range(-.067,.067)*h, bend=wood.range(-.045,.045)*h;
    const Vec root{x,y,z-.019*h}, heel{x+lean*.26,y-bend*.17,z+h*.15};
    const Vec split{x+lean*.52,y+bend*.6,z+.39*h};
    tree_detail::Branch(g,root,heel,split,radiusBase*1.15,radiusBase*.59,bark,quality==2?7:5);
    if(quality==2&&h>3.8){
        for(int i=0;i<3;++i){
            const double a=Tau*i/3.+wood.range(-.44,.44);
            const double dx=std::cos(a)*radiusBase,dy=std::sin(a)*radiusBase;
            const Vec toe{x+dx*2.8,y+dy*2.8,z-.023*h};
            const Vec swell{x+dx*1.33,y+dy*1.33,z+.017*h};
            tree_detail::Branch(g,toe,swell,tree_detail::Along(root,heel,.61),
                                radiusBase*.146,radiusBase*.46,bark,3);
        }
    }
    if(pine){
        tree_detail::Branch(g,split,{x+lean*.24,y+bend*.37,z+h*.663},{x,y,z+h*.962},
                            radiusBase*.62,h*.0018,bark,quality==2?5:4);
        fir(g,x,y,z,h,rng,quality);
        return;
    }

    constexpr Color leaves[]={0x244c30,0x366133,0x405e2c,0x426f43,0x59783b,0x597335,0x476332,0x325739};
    const Color base=mix(leaves[unsigned(rng.next()*8.)],0x94a959,rng.range(.02,.18));
    const double form=wood.next();
    const double spread=h*rng.range(.273,.442)*(form<.18?.77:form>.86?1.12:1.);
    const double depth=spread*rng.range(.74,1.21);
    const double phase=rng.range(0,Tau),tilt=rng.range(-.1,.1);
    const int lobes=quality==2?6+int(rng.next()*3):quality==1?4:2;
    const double crownHeight=rng.range(.57,.756);
    // The scan distribution is independent of the stream that places trees,
    // so adjustments to card density leave the rest of the woodland intact.
    Random sprays{rng.s^0x8da6b343u};
    const double inner=quality==2?.261:.308;
    const Vec crown{x+tilt*h,y+bend,z+h*(crownHeight+.12)};
    const Vec upper{spread*.635,depth*.64,h*.227};
    const Vec elbow{x+tilt*h*.41+lean*.55,y+bend*.74,z+h*(crownHeight-.047)};
    tree_detail::Branch(g,split,elbow,crown,radiusBase*.61,h*.0035,bark,quality==2?5:4);
    foliage(g,crown,upper.x*inner,upper.y*inner,upper.z*inner,mix(base,0x162d1b,.51),rng,5);
    leafSprays(g,crown,upper,phase,true,quality,sprays);
    for(int k=0;k<lobes;++k){
        const double a=phase+2.39996323*k+rng.range(-.23,.23);
        const double horizontal=rng.range(.42,.79);
        const double dx=spread*std::cos(a)*horizontal,dy=depth*std::sin(a)*horizontal;
        const double altitude=crownHeight+rng.range(-.151,.125);
        const Vec tip{x+dx+tilt*h*.5,y+dy,z+h*altitude};
        const double fork=std::min(altitude-.115,k<3?rng.range(.231,.379):wood.range(.367,.51));
        const Vec join=fork<.39?tree_detail::Along(heel,split,(fork-.15)/.24):
            tree_detail::Along(split,elbow,std::clamp((fork-.39)/(crownHeight-.437),0.,1.));
        const double twist=wood.range(-.244,.244);
        const Vec knuckle{x+dx*.52-dy*twist+tilt*h*.31,
                          y+dy*.52+dx*twist+bend*.4,join.z+(tip.z-join.z)*wood.range(.31,.68)};
        tree_detail::Branch(g,join,knuckle,tip,h*(k<3?.012:.008),h*.0022,bark,quality==2?5:3);
        if(quality==2&&k%2==0){
            const double sign=wood.next()>.5?1.:-1.;
            const Vec lateral{tip.x-dy*.37*sign,tip.y+dx*.37*sign,tip.z+h*wood.range(-.098,.079)};
            Vec branch=tree_detail::Along(knuckle,lateral,.51);
            branch.z-=.026*h;
            tree_detail::Branch(g,knuckle,branch,lateral,h*.0057,h*.0014,bark,3);
            leafSprays(g,lateral,{spread*.208,depth*.198,h*.096},a+sign*.81,false,1,sprays);
        }
        const Color col=mix(mix(base,0x273e26,rng.range(0,.21)),0x98ac60,std::max(0.,(altitude-.52)*.54));
        const double r=rng.range(.41,.63);
        const Vec radius{spread*r,depth*r*rng.range(.82,1.16),h*rng.range(.157,.256)};
        foliage(g,tip,radius.x*inner,radius.y*inner,radius.z*inner,mix(col,0x162d1b,.51),rng,4);
        leafSprays(g,tip,radius,a,false,quality,sprays);
    }
}

// A common longitudinal stream determines the clumps on either side of the
// water. Tiles claim roots only. Blade tips may overlap the next tile, so no
// rectangular margin appears when the landscape is rebuilt in chunks.
void riverPlants(Geometry& g,int x,int z)
{
    const double cx=10.*x,cy=10.*z;
    if(std::abs(std::abs(cx-river(cy))-width(cy))>14.)return;
    const double side=cx<river(cy)?-1.:1.;
    Random placement{unsigned(z+37)*88493u^(side>0?0xab7269u:0xf1235u)};
    const bool highDetail=std::abs(cy)<126.;
    // Fine sedge softens the transition between the gravel bed and the
    // meadow. Anchor roots in world space, then let each free tile own them.
    if(highDetail) {
        Random tufts{placement.s^0x495ac34fu};
        for(int k=0;k<156;++k) {
            const double py=cy+tufts.range(-5.,5.);
            const double offset=tufts.range(.41,2.48);
            const double px=river(py)+side*(width(py)+offset);
            Random blades{tufts.s^0xc310ba51u};
            if(px<cx-5.||px>=cx+5.)continue;
            const double patch=.74*field(py*.91,px*.76)+.26*field(px*2.,py*2.);
            if(patch<.21||blades.next()>std::min(.97,.5+patch))continue;
            const double len=blades.range(.088,.337)*(.73+.56*patch);
            const Color hue=mix(0x59652d,0xadad58,blades.next());
            for(int j=0;j<7;++j) {
                const double a=blades.next()*Tau,u=std::cos(a),v=std::sin(a);
                const double x0=px+u*blades.range(.017,.132),y0=py+v*blades.range(.017,.132);
                const double z0=shoreFloor(x0,y0)-.049;
                const double length=len*blades.range(.64,1.14),bend=length*blades.range(.16,.74);
                const double w=blades.range(.008,.019);
                g.triangle({x0-v*w,y0+u*w,z0},{x0+v*w,y0-u*w,z0},
                           {x0+bend*u,y0+bend*v+.051,z0+length},mix(hue,0x25311e,blades.range(.05,.48)));
            }
        }
    }
    for(int k=0;k<(highDetail?74:48);++k){
        const double py=cy+placement.range(-5.,5.);
        const double bias=placement.range(-1.21,3.97);
        const double px=river(py)+side*(width(py)+bias);
        const unsigned seed=placement.s;
        if(px<cx-5.||px>=cx+5.)continue;
        Random rng{seed^0x675df21u};
        const double moisture=.61*field(px*.126+2.,py*.126)+.39*field(px*.39,py*.41);
        if(moisture<.264 || rng.next()>smooth(.18,.56,moisture))continue;
        const double floor=shoreFloor(px,py);
        if(floor<-1.27)continue;

        if(bias>1.17 && rng.next()<.32){
            const double r=rng.range(.31,.87);
            const Color leaf=mix(0x28432e,0x768a42,rng.next());
            const Vec center{px,py,floor+r*.39};
            foliage(g,center,r*.24,r*.25,r*.24,mix(leaf,0x1f3026,.52),rng,4);
            const double phase=rng.range(0,Tau);
            leafSprays(g,center,{r*.76,r*.81,r*.56},phase,true,highDetail?2:1,rng);
            if(highDetail && rng.next()<.48){
                const Color blossom=rng.next()<.57?0xe7d998:0xcda2ac;
                for(int bud=0;bud<6;++bud){
                    const double a=phase+bud*2.39996323;
                    const double dx=std::cos(a)*r*rng.range(.26,.59);
                    const double dy=std::sin(a)*r*rng.range(.26,.59);
                    const Vec flower{px+dx,py+dy,floor+r*rng.range(.68,.99)};
                    const Vec stalk{px+dx*.68,py+dy*.68,center.z};
                    const double size=rng.range(.021,.051);
                    g.triangle({stalk.x-.009,stalk.y,stalk.z},{stalk.x+.009,stalk.y,stalk.z},flower,leaf);
                    for(int petal=0;petal<5;++petal){
                        const double angle=a+petal*Tau/5.,u=size*std::cos(angle),v=size*std::sin(angle);
                        g.triangle(flower,{flower.x+u+.44*v,flower.y+v-.44*u,flower.z+size*.62},
                            {flower.x+u-.44*v,flower.y+v+.44*u,flower.z+size*.66},blossom);
                    }
                }
            }
            continue;
        }

        const double scale=rng.range(.33,.86)*(bias<.83?1.17:.72);
        const int blades=highDetail?10+int(rng.next()*5):6;
        const double phase=rng.range(0,Tau);
        const Color tint=mix(0x536032,0x909541,rng.next());
        const bool rush=highDetail&&bias<.95&&rng.next()<.37;
        for(int i=0;i<blades;++i){
            const double a=phase+2.39996323*i+rng.range(-.18,.18);
            const double u=std::cos(a),v=std::sin(a);
            const double radius=rng.range(.009,.174);
            const double sx=px+u*radius,sy=py+v*radius;
            const double root=shoreFloor(sx,sy)-.115;
            const double length=scale*rng.range(.71,1.36);
            const double curve=length*rng.range(.18,.69);
            const double widthBlade=rng.range(.009,.023);
            const double dx=-v*widthBlade,dy=u*widthBlade;
            const double wind=.17*length;
            const Vec bend{sx+u*curve*.24,sy+v*curve*.24+.21*wind,root+.61*length};
            const Vec tip{sx+u*curve,sy+v*curve+wind,root+length-.34*curve};
            const Color leaf=mix(tint,0xb9ab64,rng.range(.02,.34));
            g.quad({sx-dx,sy-dy,root},{sx+dx,sy+dy,root},
                   {bend.x+.68*dx,bend.y+.68*dy,bend.z},
                   {bend.x-.68*dx,bend.y-.68*dy,bend.z},mix(leaf,0x283728,.42));
            g.triangle({bend.x-.68*dx,bend.y-.68*dy,bend.z},
                       {bend.x+.68*dx,bend.y+.68*dy,bend.z},tip,leaf);
            if(rush && i<2){
                const Vec stem{sx+u*curve*.19,sy+wind*.47,root+length*1.12};
                g.quad({sx-.008,sy,root},{sx+.008,sy,root},
                       {stem.x+.005,stem.y,stem.z},{stem.x-.005,stem.y,stem.z},tint);
                g.cylinder(stem,.014,.144,0x89613f,4,.01);
            }
        }
    }
}
}
double RiverCenter(double y){return valley::river(y);}
Vec ShoreNormal(double x,double y)
{
    constexpr double step=.117;
    const double a=valley::shoreFloor(x-step,y)-valley::shoreFloor(x+step,y);
    const double b=valley::shoreFloor(x,y-step)-valley::shoreFloor(x,y+step);
    const double length=std::sqrt(a*a+b*b+4.*step*step);
    return {a/length,b/length,2.*step/length};
}
Vec RidgeNormal(double x,double y)
{
    constexpr double step=2.5;
    const double a=valley::height(x-step,y)-valley::height(x+step,y);
    const double b=valley::height(x,y-step)-valley::height(x,y+step);
    const double length=std::sqrt(a*a+b*b+4.*step*step);
    return {a/length,b/length,2.*step/length};
}
std::string Ground(int x,int z)
{
    if(x < -MapRadius || x > MapRadius || z < -MapRadius || z > MapRadius)return "blocked";
    double y=z*10.;
    return std::abs(x*10.-valley::river(y))<valley::width(y)?"water":"land";
}
std::vector<Building> InitialTown(bool frontier)
{
    std::vector<Building> out;
    std::set<std::pair<int,int>> used;
    auto put=[&](int x,int y,const std::string& type,int level=1){
        if(used.emplace(x,y).second) out.push_back({x,y,type,level});
    };
    auto road=[&](int x,int y){put(x,y,Ground(x,y)=="water"?"bridge":"road");};
    if(frontier){
        for(int x=-4;x<=1;++x)road(x,0);
        put(-2,-1,"hall");put(-3,1,"house");put(-1,1,"house");
        put(-4,-1,"farm");put(0,-1,"shop");
        return out;
    }
    for(int x=-9;x<=12;++x)road(x,2);
    for(int x=-7;x<=1;++x)road(x,-1);
    for(int x=-6;x<=0;++x)road(x,-4);
    for(int y=-5;y<=5;++y)road(-6,y);
    for(int y=-4;y<=5;++y)road(-3,y);
    for(int y=-4;y<=4;++y)road(0,y);
    for(int x=-6;x<=-1;++x)road(x,5);
    for(int y=-1;y<=4;++y)road(10,y);
    put(-1,0,"hall"); put(-2,0,"park"); put(-4,-2,"park");
    put(-1,-2,"shop",3); put(-2,-2,"shop",2); put(-4,-3,"shop",2);
    put(-2,1,"shop");put(-4,1,"shop");put(-5,1,"shop");put(1,1,"shop");
    put(-5,0,"clinic");put(-5,-2,"school");put(1,0,"water");
    put(-7,-3,"power");put(-7,-2,"factory");put(-8,-1,"factory");put(-7,0,"factory");
    put(-8,1,"farm");put(-9,1,"farm");put(-8,3,"farm");put(-7,3,"farm");
    for(auto [x,y]:std::vector<std::pair<int,int>>{{-1,-3},{-2,-3},{-4,0},{-5,-3},{-1,1},{-4,3}})
        put(x,y,"house",2);
    for(auto [x,y]:std::vector<std::pair<int,int>>{{-2,3},{-1,3},{-1,4},{-2,4},{-4,4},{-5,4},{-5,3},{-7,1},{-7,4},{1,3},{1,4},{-2,-5},{-3,-5},{-4,-5},{-5,-5},{9,1},{9,0},{11,1},{11,3},{9,3}})
        put(x,y,"house");
    return out;
}
void AddLandscape(Geometry& g)
{
    using namespace valley;
    Random rng;
    // The outer ridges and alluvial plain are continuous strips sharing their bank vertices.
    std::vector<double> ys;
    for(int y=-1600;y<-800;y+=25)ys.push_back(y);
    for(int y=-800;y<-400;y+=10)ys.push_back(y);
    for(int y=-400;y<400;y+=5)ys.push_back(y);
    for(int y=400;y<800;y+=10)ys.push_back(y);
    for(int y=800;y<=1600;y+=25)ys.push_back(y);
    std::vector<Vec> prev;
    for(double y:ys){
        std::vector<Vec> row;
        const double l=river(y)-width(y),r=river(y)+width(y);
        auto point=[&](double x){row.push_back({x,y,height(x,y)});};
        for(int x=-1600;x<-800;x+=25)point(x);
        for(int x=-800;x<=-320;x+=10)point(x);
        for(int k=1;k<42;++k)point(-320+(320+l-1.39)*k/42.);
        row.push_back({l-1.39,y,0});
        const int gap=int(row.size())-1;
        row.push_back({r+1.39,y,0});
        for(int k=1;k<32;++k)point(r+1.39+(318.61-r)*k/32.);
        for(int x=320;x<800;x+=10)point(x);
        for(int x=800;x<=1600;x+=25)point(x);
        if(!prev.empty())for(int i=0;i+1<int(row.size());++i){
            if(i==gap){
                // Subdivide only the narrow eroded strip. Its outer edge
                // follows the meadow while the inner edge is shared by water.
                const int steps=std::abs(y)<301.?12:std::abs(y)<500.?4:1;
                constexpr int bands=7;
                Vec strip[2][2*bands+2];
                for(int j=0;j<=steps;++j){
                    const double f=double(j)/steps,v=prev[i].y+(y-prev[i].y)*f;
                    Vec* current=strip[j&1];
                    for(int side:{-1,1}){
                        const int outside=side<0?i:i+1;
                        const double outer=prev[outside].x+(row[outside].x-prev[outside].x)*f;
                        const double inner=river(v)+side*(width(v)+shoreLine(v,side));
                        for(int k=0;k<=bands;++k){
                            const double x=outer+(inner-outer)*k/bands;
                            const double z=k==0?0.:k==bands?-1.16:shoreFloor(x,v);
                            current[side<0?k:2*bands+1-k]={x,v,z};
                        }
                    }
                    if(!j)continue;
                    const Vec* last=strip[(j-1)&1];
                    for(int k=0;k<=2*bands;++k)
                        g.quad(last[k],last[k+1],current[k+1],current[k],
                               k==bands?0x306263u:ShoreTag|0x827861u);
                }
                continue;
            }
            const Vec p=row[i];
            Color c=grass(p.x,y,p.z);
            const double mx=(prev[i].x+row[i+1].x)*.5,my=(prev[i].y+row[i+1].y)*.5;
            if(std::max(std::abs(mx),std::abs(my))>MapRadius*10.+5.)c|=0x04000000u;
            g.quad(prev[i],prev[i+1],row[i+1],row[i],c);
        }
        prev.swap(row);
    }
    // Broken shelves of rounded stones alternate with exposed silt.
    for(int i=0;i<620;++i){
        const double cy=rng.range(-260.,260.),side=rng.next()>.5?1.:-1.;
        const double density=field(cy*.14,side*13.5);
        if(density<.3)continue;
        const double size=rng.range(.12,.43)*(.75+.55*density);
        const double bias=rng.range(-1.19,.57);
        const int n=2+int(rng.next()*6.);
        for(int j=0;j<n;++j){
            const double y=cy+rng.range(-1.13,1.13);
            const double x=river(y)+side*(width(y)+bias+rng.range(-.45,.45));
            const double rx=size*(j==0?1.:rng.range(.17,.78)),ry=rx*rng.range(.56,1.34);
            const double base=shoreFloor(x,y)-rx*.164,rz=rx*rng.range(.39,.88);
            const double phase=rng.next()*Tau;
            const int segments=rx>.22?9:6;
            const Color colour=RiprapTag|mix(0x494942,0x918774,rng.next());
            Vec low[9],rim[9],top[9];
            for(int k=0;k<segments;++k){
                const double a=phase+Tau*(k+rng.range(-.13,.13))/segments;
                const double u=std::cos(a)*rx,v=std::sin(a)*ry;
                const double s=rng.range(.71,1.13);
                low[k]={x+u*s*.77,y+v*s*.77,base-rz*.86};
                rim[k]={x+u*s,y+v*s,base+rz*rng.range(-.13,.29)};
                top[k]={x+u*s*.7+rx*.09,y+v*s*.69,base+rz*rng.range(.48,.79)};
            }
            for(int k=0;k<segments;++k){
                const int next=(k+1)%segments;
                g.quad(low[k],low[next],rim[next],rim[k],colour);
                g.quad(rim[k],rim[next],top[next],top[k],colour);
                g.triangle(top[k],top[next],{x+.1*rx,y-.12*ry,base+.91*rz},colour);
                g.triangle(low[next],low[k],{x,y,base-rz*.97},colour);
            }
        }
    }
    Random forest{0xa63bb521u};
    for(int i=0;i<2180;++i){
        const double cx=forest.range(-759.,759.),cy=forest.range(-759.,759.);
        if(std::max(std::abs(cx),std::abs(cy))<212.)continue;
        const double wet=.53*field(cx*.008,cy*.009)+.29*field(cx*.026+3.,cy*.025)
            +.18*field(cx*.091,cy*.087);
        if(wet<.286)continue;
        const double density=smooth(.26,.76,wet);
        const double phi=forest.range(0,Tau),co=std::cos(phi),si=std::sin(phi);
        const double depth=forest.range(7.4,18.),span=forest.range(16.,41.);
        const double canopy=forest.range(3.8,8.4)+1.7*density;
        const int count=int(3.+density*forest.range(13.,31.));
        for(int j=0;j<count;++j){
            const double a=forest.range(0,Tau),radius=std::sqrt(forest.next());
            const double u=span*radius*std::cos(a),v=depth*radius*std::sin(a)+.006*u*u;
            const double x=cx+u*co-v*si,y=cy+u*si+v*co;
            if(std::max(std::abs(x),std::abs(y))<237.||std::abs(x-river(y))<width(y)+3.)continue;
            const double floor=height(x,y);
            const double tall=canopy*forest.range(.62,1.39)*(1.-.26*radius*radius);
            distantTree(g,x,y,floor-.31,tall,forest);
        }
    }
}
void AddWoods(Geometry& g,const std::vector<Building>& buildings)
{
    AddWoodlot(g,buildings,-MapRadius,-MapRadius,MapRadius,MapRadius);
}
void AddWoodlot(Geometry& g,const std::vector<Building>& buildings,int minX,int minZ,int maxX,int maxZ)
{
    using namespace valley;
    minX=std::max(minX,-MapRadius); minZ=std::max(minZ,-MapRadius);
    maxX=std::min(maxX,MapRadius); maxZ=std::min(maxZ,MapRadius);
    if(minX>maxX||minZ>maxZ)return;
    constexpr int side=2*MapRadius+1;
    bool occupied[side][side]={};
    for(const auto& b:buildings)
        if(b.x>=minX&&b.x<=maxX&&b.z>=minZ&&b.z<=maxZ)
            occupied[b.x+MapRadius][b.z+MapRadius]=true;
    for(int x=minX;x<=maxX;++x)for(int z=minZ;z<=maxZ;++z){
        if(occupied[x+MapRadius][z+MapRadius])continue;
        riverPlants(g,x,z);
        Random rng{unsigned((x+43)*7321+(z+43)*753241)};
        const double cover=.47*field(x*.24+1.,z*.26)+.35*field(x*.56,z*.45)+.18*field(x*1.3,z*1.17);
        const double richness=std::clamp((cover-.26)*2.2,0.,1.);
        const double presence=std::max(.024,richness*richness);
        const int n=int(5.15*presence+rng.next());
        for(int i=0;i<n;++i){
            const double px=x*10+rng.range(-4.1,4.1),py=z*10+rng.range(-4.1,4.1);
            if(std::abs(px-river(py))<width(py)+1.6)continue;
            const double h=rng.range(2.12,6.47)+richness*1.35;
            const bool pine=rng.next()<.08+.47*field(px*.035+4.,py*.034);
            tree(g,px,py,0,h,rng,pine);
            if(rng.next()<.36){
                const double r=rng.range(.31,.93),a=rng.range(0,Tau);
                const Vec bush{px+std::cos(a)*.91,py+std::sin(a)*.91,.38*r};
                foliage(g,bush,r*.37,.35*r,.34*r,mix(0x1f3625,0x465233,rng.next()),rng,4);
                Random fronds{rng.s^0x17845u};
                leafSprays(g,bush,{r*.87,r*.88,r*.68},a,true,2,fronds);
            }
        }
    }
}
void AddDistrict(Geometry& g,const std::vector<Building>& buildings,int minX,int minZ,int maxX,int maxZ)
{
    valley::Index lots;
    for(const auto& b:buildings)lots[{b.x,b.z}]=b.type;
    auto lookup=[&](int x,int z)->std::string{
        auto i=lots.find({x,z});
        if(i!=lots.end())return i->second;
        return Ground(x,z)=="water"?"river":"";
    };
    auto isStreet=[&](int x,int z){std::string t=lookup(x,z);return t=="road"||t=="bridge";};
    for(const auto& b:buildings){
        int x=b.x,z=b.z;
        if(x<minX||x>maxX||z<minZ||z>maxZ)continue;
        if(b.type!="bridge"&&Ground(x,z)=="land")valley::bankFoundation(g,x,z);
        if(isStreet(x,z)){AddRoad(g,x,z,lookup);continue;}
        double yaw=isStreet(x,z+1)?0:isStreet(x+1,z)?-90:isStreet(x-1,z)?90:isStreet(x,z-1)?180:0;
        Geometry model;
        AddBuilding(model,b.type,b.level,(x+32)*15731+(z+32)*4391);
        g.append(model,{x*10.,z*10.,0.},yaw);
    }
}
void AddTown(Geometry& g,const std::vector<Building>& buildings)
{
    AddDistrict(g,buildings,-MapRadius,-MapRadius,MapRadius,MapRadius);
}
}
