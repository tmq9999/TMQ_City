#include "Architecture.h"
#include "Geometry.h"
#include "TreeBranch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace TMQ {
namespace architecture {

constexpr Color Cream = 0xddd8c9, White = 0xe9eae6, Stone = 0xa5a59d, Slate = 0x394853;
constexpr Color Glass = 0x2d4857, Iron = 0x39464b, Concrete = 0xbabcb6, Wood = 0x835843;
constexpr Color Copper = 0x366563, Shrub = 0x426540, Red = 0xad453b;
constexpr Color GlazingTag=0x01000000u, CeilingLight=0x02000000u|0xffefd2u;
constexpr Color Masonry=0x10000000u, RoofTile=0x20000000u;

Color blend(Color a,Color b,double t) {
    Color out=0;
    for(int shift:{0,8,16}) {
        const double v=double((a>>shift)&255),u=double((b>>shift)&255);
        out|=static_cast<Color>(std::clamp(v+(u-v)*t,0.,255.))<<shift;
    }
    return out;
}

// All dimensions in metres. Boxes and cylinders below use bottom elevation.
struct Lot {
    Geometry& g;
    int level;
    std::uint32_t state;

    std::uint32_t random() {
        state += 0x9e3779b9u;
        auto h = state;
        h = (h ^ (h >> 16)) * 0x21f0aaadu;
        h = (h ^ (h >> 15)) * 0x735a2d97u;
        return h ^ (h >> 15);
    }
    double range(double a, double b) { return a + (b-a) * (random() / 4294967296.0); }
    Color pick(std::initializer_list<Color> palette) {
        return palette.begin()[random() % palette.size()];
    }
    Color leaf() { return pick({0x365d40,0x476f46,0x6e874e,0x305443,0x798d48,0x476842,0x55764b}); }
    Color lawn() { return pick({0x758858,0x83945f,0x728958,0x86975e,0x72915c}); }
    Color wall() { return pick({0xcac8be,0xd3c0a8,0x9eafb2,0xb19b8b,0xbdbdb6,0xd2cec2,0x899b98,0xb9af99}); }
    Color tile() { return pick({0x75473c,0x8e5642,0x6d4239,0x394650,0x6e564b,0x96604c,0x445456,0x684940}); }
    Color pane() { return pick({0x263b46,0x436573,0x738b92,0x293d44,0x415f6a,0x546d74}); }
    void box(double x,double y,double z,double w,double d,double h,Color col,double yaw=0) {
        g.box({x,y,z+h*.5},{w,d,h},col,yaw);
    }
    void cyl(double x,double y,double z,double r,double h,Color col,int n=10,double top=-1) {
        g.cylinder({x,y,z+h*.5},r,h,col,n,top);
    }
    // The small opaque inner crown gives depth and shade. Textured leaf
    // sprays form the silhouette and let light through the outer foliage.
    void crown(double x,double y,double z,double spread,double rise,Color foliageColor,int sprays=10) {
        const Color col=blend(foliageColor,0x13291e,.58);
        const double radius=spread*.205,height=rise*.208;
        const double theta=range(0,6.28);
        Vec a[7],b[7];
        for(int i=0;i<7;++i) {
            const double ang=theta+i*.897597901;
            const double r=radius*range(.68,1.),s=radius*range(.54,.93);
            a[i]={x+std::cos(ang)*r,y+std::sin(ang)*r,z-height*range(.02,.47)};
            b[i]={x+std::cos(ang+.39)*s,y+std::sin(ang+.39)*s,z+height*range(.26,.72)};
        }
        const Vec base{x,y,z-height*.85},tip{x+radius*.24*std::sin(theta),y+radius*.18*std::cos(theta),z+height};
        for(int i=0;i<7;++i) {
            const int j=(i+1)%7;
            g.triangle(base,a[j],a[i],blend(col,0x182f2b,.34));
            g.triangle(a[i],a[j],b[i],blend(col,0x1f4039,range(.03,.27)));
            g.triangle(b[i],a[j],b[j],blend(col,0x445a39,range(.01,.17)));
            g.triangle(b[i],b[j],tip,blend(col,0x475f36,range(.08,.22)));
        }
        // Isolate spray placement from the stream controlling facades and
        // furnishings so changing leaf density never changes the building.
        const auto restore=state;
        const Color tint=blend(blend(0xa3b799,0xf3f1d7,range(.13,.9)),foliageColor,.12);
        sprays+=sprays>=11?sprays*5/4:4;
        for(int i=0;i<sprays;++i) {
            const double a0=theta+i*2.39996323+range(-.23,.23);
            const double elevation=range(-.71,1.31);
            const double u=std::cos(a0),v=std::sin(a0);
            const double k=range(.055,.49);
            const Vec root{x+spread*u*k,y+spread*v*k,z+rise*range(-.31,.276)};
            const double dx=std::cos(elevation)*spread*range(.51,.88);
            const double dz=std::sin(elevation)*rise*range(.6,.955);
            const double len=std::hypot(dx,dz);
            const double yaw=a0+range(-.54,.54),c=std::cos(yaw),s=std::sin(yaw);
            const double roll=range(-1.47,1.47),width=len*range(.216,.272);
            const double arc=std::cos(roll)*width,bank=std::sin(roll)*width;
            const Vec half{-s*arc-c*(dz/len)*bank,c*arc-s*(dz/len)*bank,dx/len*bank};
            // Shorten sprays near adjoining lots or the bottom of a planter.
            // Uniform scaling preserves the plane normal and leaf UV aspect.
            double scale=1.;
            for(double sign:{-1.,1.}) {
                const double xEnd=c*dx+sign*half.x,yEnd=s*dx+sign*half.y;
                if(std::abs(xEnd)>.001) scale=std::min(scale,(4.935-std::copysign(1.,xEnd)*root.x)/std::abs(xEnd));
                if(std::abs(yEnd)>.001) scale=std::min(scale,(4.935-std::copysign(1.,yEnd)*root.y)/std::abs(yEnd));
                const double low=std::min(dz,0.)+sign*half.z;
                if(low<-.001) scale=std::min(scale,(root.z-.09)/-low);
            }
            if(scale<.24) continue;
            const Vec end{root.x+c*dx*scale,root.y+s*dx*scale,root.z+dz*scale};
            const Vec scaled{half.x*scale,half.y*scale,half.z*scale};
            g.sprigs.push_back({root,end,scaled,blend(tint,0xfffdf1,range(.06,.48))});
        }
        state=restore;
    }
    void tree(double x,double y,double h=2.6,bool slim=false) {
        const double r=std::min({h*(slim?.188:.39),4.88-std::abs(x),4.88-std::abs(y)});
        const Color color=leaf(),bark=pick({0x504236,0x493b32,0x5d4c3a});
        const double phi=range(0,6.28);
        const int branches=slim?5:7;
        const double lean=range(-.13,.13)*r;
        const Vec base{x,y,.054}, split{x+lean*.34,y-.042*r*std::cos(phi),h*.414};
        const Vec leader{x+lean,y,h*.813};
        const Vec heel{x-lean*.112,y+.025*r*std::sin(phi),h*.19};
        const Vec elbow{x+lean*.84,y+.04*r*std::sin(phi),h*.618};
        tree_detail::Branch(g,base,heel,split,h*.03,h*.015,bark,7);
        tree_detail::Branch(g,split,elbow,leader,h*.0155,h*.0037,bark,5);
        crown(x+lean,y,h*.77,r*.814,h*(slim?.31:.296),color,22);
        for(int i=0;i<branches;++i) {
            const double a=phi+2.39996323*i+range(-.19,.19);
            const double k=range(.36,.589),dx=r*std::cos(a)*k,dy=r*std::sin(a)*k;
            const double z=h*(.497+.307*i/branches+range(-.065,.067));
            const double start=std::clamp(z/h-.251,.266,.54);
            const Vec root=start<.414?tree_detail::Along(heel,split,(start-.19)/.224)
                                      :tree_detail::Along(split,elbow,(start-.414)/.204);
            const double twist=.14*std::sin(2.73*i+phi);
            const Vec fork{x+dx*.49-dy*twist,y+dy*.49+dx*twist,z-h*.109};
            const Vec tip{x+dx,y+dy,z+.036};
            tree_detail::Branch(g,root,fork,tip,h*(i<3?.011:.009),h*.0026,bark,5);
            if(i%2==0){
                const Vec off{x+dx*.77-dy*.39,y+dy*.77+dx*.39,z-h*.017};
                const Vec knuckle{x+dx*.605-dy*.265,y+dy*.605+dx*.265,z-h*.065};
                tree_detail::Branch(g,fork,knuckle,off,h*.005,h*.0015,bark,3);
            }
            crown(x+dx,y+dy,z,r*(1.-k),h*(slim?.215:range(.16,.243)),
                  blend(color,leaf(),.4),slim?11:14);
        }
    }
    void ground(Color col,bool sidewalk=true) {
        box(0,0,-.042,9.89,9.89,.118,col);
        if(sidewalk) {
            box(0,4.49,.076,9.89,.88,.035,Concrete);
            box(0,4.876,.078,9.89,.11,.053,0xd5d5ce);
            for(int i=-4;i<=4;++i) {
                const double x=i*1.05;
                g.quad({x,4.07,.116},{x+.027,4.07,.116},{x+.027,4.82,.116},{x,4.82,.116},0x828783);
            }
        }
    }
    // A coordinate frame for shallow window reveals and doors. The normal
    // points outwards, allowing one facade design to wrap around all sides.
    struct Facade {
        Geometry& g;
        double x,y,nx,ny,length;
        Vec pt(double u,double z,double t) const {
            return {x+nx*t+ny*u,y+ny*t-nx*u,z};
        }
        void rect(double u,double z,double w,double h,Color col,double t=.02) const {
            g.quad(pt(u-w/2,z,t),pt(u-w/2,z+h,t),pt(u+w/2,z+h,t),pt(u+w/2,z,t),col);
        }
        void block(double u,double z,double w,double h,double depth,Color col,double t=0) const {
            g.box(pt(u,z+h/2,t),nx!=0?Vec{depth,w,h}:Vec{w,depth,h},col);
        }
    };
    Facade side(double x,double y,double w,double d,int dir) {
        const double nx=dir==1?1:(dir==3?-1:0),ny=dir==0?1:(dir==2?-1:0);
        return {g,x+nx*w/2,y+ny*d/2,nx,ny,nx!=0?d:w};
    }
    enum class Style { Simple, Villa, Classic, Office, Apartment };
    void panes(double x,double y,double z,double w,double d,int rows,double step,
               int cols=0,Style style=Style::Simple) {
        // Match all the shutters on a building without advancing the seed
        // that also chooses the roof, shop awning and neighbouring trees.
        const Color shutter=(state&4u)?0x475d55:0x495961;
        const bool louvres=style==Style::Villa && (state&3u)!=0;
        for(int dir=0;dir<4;++dir) {
            const auto f=side(x,y,w,d,dir);
            const int count=(cols && !(dir%2))?cols:std::max(2,int(std::round(f.length/1.38)));
            const double bay=f.length/count, width=bay*(style==Style::Office?.76:.54);
            const double height=step*(style==Style::Office?.67:.54);
            for(int i=0;i<rows;++i) {
                const double base=z+step*i+step*.23;
                for(int j=0;j<count;++j) {
                    const double u=(j+.5-count/2.)*bay;
                    const Color glass=pane();
                    const unsigned blind=random()%8;
                    if(!dir && !i && u==0. && (style==Style::Classic || (style==Style::Villa && cols==3))) continue;
                    f.rect(u,base-.055,width+.105,height+.11,0x646e6d,.012);
                    f.rect(u,base,width,height,blend(glass,0x1c2426,.63),.026);
                    if(blind==0) f.rect(u,base+height*.44,width,height*.56,0xb2aba0,.032);
                    else if(blind<4) {
                        const Color cloth=blind==1?0x7c6d61:0x7b8384;
                        for(int s:{-1,1}) {
                            f.rect(u+width*s*.39,base,width*.22,height,cloth,.032);
                            f.rect(u+width*s*.33,base,width*.024,height,0x4a5155,.034);
                        }
                    }
                    f.rect(u,base,width,height,GlazingTag|glass,.041);
                    if(style==Style::Villa || style==Style::Classic) {
                        const Color trim=style==Style::Classic?Cream:0xc9c6b8;
                        f.rect(u,base,.034,height,trim,.046);
                        f.rect(u,base+height*.681,width,.035,trim,.048);
                        f.block(u,base-.065,width+.19,.069,.172,trim,.06);
                        for(int s:{-1,1}) {
                            const double edge=u+s*width*.5,outer=edge+s*.059;
                            f.rect(edge+s*.0295,base,.059,height,trim,.093);
                            const double inner=s>0?.021:.093,back=s>0?.093:.021;
                            g.quad(f.pt(edge,base,inner),f.pt(edge,base+height,inner),
                                   f.pt(edge,base+height,back),f.pt(edge,base,back),0x827f76);
                            g.quad(f.pt(outer,base,back),f.pt(outer,base+height,back),
                                   f.pt(outer,base+height,inner),f.pt(outer,base,inner),0xaca798);
                            if(louvres && dir!=2 && bay>1.19) {
                                const double span=(bay-width)*.5-.129,mid=outer+s*(.021+span*.5);
                                f.block(mid,base,span,height,.047,shutter,.034);
                                f.rect(mid,base+.054,span-.05,height-.108,0x283735,.059);
                                for(int k=0;k<8;++k)
                                    f.rect(mid,base+.064+k*(height-.128)/8,span-.054,(height-.128)*.084,
                                           blend(shutter,0xc8beac,.12),.063);
                            }
                        }
                        if(style==Style::Classic) {
                            f.block(u,base+height,width+.2,.092,.178,Cream,.06);
                            f.block(u,base+height+.087,width+.253,.043,.202,0xb5aa94,.078);
                            f.rect(u,base-.105,width+.081,.041,0x8b8375,.026);
                            // The broader side bays have a carved spandrel between floors.
                            if(dir%2 && i>0) {
                                f.block(u,base-.358,width+.07,.237,.044,0xb2a68c,.026);
                                f.rect(u,base-.322,width-.018,.161,0xd3c7ab,.051);
                            }
                        } else {
                            f.rect(u,base+height,width+.112,.055,0xc4c1b6,.093);
                            g.quad(f.pt(u-width*.5,base+height,.023),f.pt(u-width*.5,base+height,.093),
                                   f.pt(u+width*.5,base+height,.093),f.pt(u+width*.5,base+height,.023),0x827e74);
                        }
                    } else if(style==Style::Apartment) {
                        // Short projecting reveals cast shadows on the pane.
                        const double a=u-width*.5,b=u+width*.5;
                        for(double k:{a,b})
                            g.quad(f.pt(k,base,.034),f.pt(k,base+height,.034),
                                   f.pt(k,base+height,.112),f.pt(k,base,.112),0x9ca29f);
                        f.rect(u,base,.032,height,0x9fa7a5,.053);
                        f.rect(u,base+height*.66,width,.029,0x7c888a,.051);
                        f.block(u,base-.063,width+.13,.065,.167,0xc7c6b9,.052);
                    }
                }
            }
        }
    }
    void roof(double x,double y,double z,double w,double d,double h,Color col,
              double hip=.7,Color gable=Cream,bool turn=false,bool tiled=true) {
        const Color tag=tiled?RoofTile:0u;
        box(x,y,z-.122,w,d,.11,0x4b433e);
        if(turn) std::swap(w,d);
        const auto p=[=](double a,double b,double c) {
            return turn?Vec{x+b,y-a,z+c}:Vec{x+a,y+b,z+c};
        };
        const double inset=std::min(hip,w*.49);
        const Vec a=p(-w/2,d/2,0), b=p(w/2,d/2,0), c=p(w/2,-d/2,0), e=p(-w/2,-d/2,0);
        const Vec l=p(-w/2+inset,0,h), r=p(w/2-inset,0,h);
        // Courses replace the old flat roof face. One narrow dark reveal at
        // each overlap makes clay tile and slate read at a distance.
        const int rows=std::clamp(int(std::ceil(std::hypot(d*.5,h)/.34)),3,11);
        const auto edge=[&](int s,double t,int end,double lift) {
            return p(end*(w/2-inset*t),s*(d*.5)*(1.-t),h*t+lift);
        };
        const Color seam=blend(col,0x211d1d,.22),cap=blend(col,0xbaa894,.14);
        for(int s:{-1,1}) {
            const auto gutterA=p(-w*.499,s*d*.5,-.027),gutterB=p(w*.499,s*d*.5,-.027);
            g.beam(gutterA,gutterB,.068,0x4e5353);
            if(w>3.5) g.beam(p(-w*.494,s*d*.495,-.105),p(w*.494,s*d*.495,-.105),.037,0x8d8980);
            for(int i=0;i<rows;++i) {
                const double t=double(i)/rows,u=double(i+1)/rows,v=t+.079/rows;
                const Color course=blend(col,i%2?0xbfac93:0x322e29,range(.02,.067));
                g.quad(edge(s,t,-s,0),edge(s,v,-s,.008),edge(s,v,s,.008),edge(s,t,s,0),tag|seam);
                g.quad(edge(s,v,-s,.008),edge(s,u,-s,0),edge(s,u,s,0),edge(s,v,s,.008),tag|course);
            }
        }
        g.triangle(b,r,c,hip>0?(tag|blend(col,0x413737,.1)):gable);
        g.triangle(e,l,a,hip>0?(tag|blend(col,0x413737,.1)):gable);
        for(int s:{-1,1}) for(int end:{-1,1})
            g.beam(edge(s,0,end,.023),edge(s,1,end,.023),hip>0?.083:.061,hip>0?cap:0x675e53);
        const double ridge=w-2*inset+.07;
        box(x,y,z+h-.022,turn?.139:ridge,turn?ridge:.139,.115,cap);
    }
    void drain(double x,double y,double z,double offset=.15) {
        const Color alloy=0x5d6463;
        cyl(x,y,.179,.042,z-.463,alloy,6);
        g.beam({x,y,z-.284},{x,y+offset,z-.062},.078,alloy);
        g.beam({x,y,.21},{x,y+offset,.142},.079,alloy);
        for(double t:{.27,.77}) box(x,y,z*t,.113,.096,.041,0x878b84);
    }
    void planter(double x,double y,double z,double w,double depth,int n) {
        box(x,y,z,w,depth,.237,0x898b80);
        box(x,y,z+.236,w-.055,depth-.055,.035,0x574739);
        for(int i=0;i<n;++i) {
            const double pos=x+w*((i+.5)/n-.5);
            crown(pos,y,z+.357,std::min(depth*.79,w/n*.86),range(.217,.407),leaf(),12);
        }
    }
    void terrace(double x,double y,double z,double w,double d) {
        box(x,y,z,w+.15,d+.15,.115,0xc4c7c2);
        box(x,y,z+.115,w-.18,d-.18,.048,0x777e80);
        for(int i=0;i<4;++i) {
            const double left=x-w*.5+.17+(w-.34)*i*.25,right=left+(w-.34)*.25-.028;
            const double b=y-d*.5+.17,t=y+d*.5-.17;
            g.quad({left,b,z+.168},{right,b,z+.168},{right,t,z+.168},{left,t,z+.168},
                   pick({0x92999a,0x959a98,0x8d9595,0x9a9e9c}));
        }
        for(int s:{-1,1}) {
            box(x,y+s*(d/2-.032),z+.115,w+.12,.14,.15,Concrete);
            box(x+s*(w/2-.032),y,z+.115,.14,d-.15,.15,Concrete);
        }
    }
    void solar(double x,double y,double z,int n) {
        for(int i=0;i<n;++i) {
            const double a=x+(i-n*.5)*.77,b=a+.735;
            g.quad({a,y-.61,z+.35},{b,y-.61,z+.35},{b,y+.61,z+.04},{a,y+.61,z+.04},0xabb7bc);
            for(int j=0;j<3;++j) {
                const double v=j*.394-.58,t=v+.355;
                auto cell=[&](double u,double k){return Vec{u,y+k,z+.212-.254*k};};
                g.quad(cell(a+.032,v),cell(b-.032,v),cell(b-.032,t),cell(a+.032,t),
                       pick({0x304a60,0x304358,0x253f52}));
            }
            box((a+b)*.5,y-.51,z,.06,.075,.31,Iron);
        }
    }
    void hvac(double x,double y,double z,double w=1.1) {
        box(x,y,z,w,.73,.4,0xd1d1c9);
        box(x,y+.371,z+.095,w*.82,.025,.204,0x687478);
        cyl(x,y,z+.401,.24,.025,Slate,8);
        cyl(x,y,z+.428,.08,.019,Concrete,6);
    }
    void flagPole(const FlagMast& mast) {
        const auto [x,y,z]=mast.base;
        const double h=mast.height,top=z+h-MastTopClearance;
        cyl(x,y,z,.045,h,0x979c99,10,.024);
        cyl(x,y,z,.082,.147,0x657278,10,.061);
        cyl(x,y,z+h-.047,.041,.065,0xad915b,10);
        g.sphere({x,y,z+h+.042},{.048,.048,.05},0xc4a465,10);
        for(double attachment:{top,top-mast.width*2./3.})
            cyl(x,y,attachment-.02,.043,.04,0xb7b3a1,10);
    }
    void house();
    void apartment();
    void office(double w,double d,double y,int floors);
    void interior(double cx,double cy,double bottom,double height,double w,double d,int floor);
    void shop();
    void hall();
    void park();
    void farm();
    void industry(bool military);
    void power();
    void water();
    void clarifier(double cy,double angle,Color liquid);
    void waterTower();
    void pumpHouse();
    void handwheel(double x,double y,double z);
    void services(bool clinic,bool lab);
    void base(bool air);
};

void Lot::house() {
    if(level>1) { apartment(); return; }
    ground(lawn());
    const double x=range(-.83,-.15), y=range(-1.25,-.5);
    const double w=range(4.4,5.45), d=range(3.5,4.5);
    const int floors=random()%3==0?1:2;
    const double step=1.68, h=floors*step, top=.26+h, front=y+d/2;
    const Color plaster=wall(), tiles=tile();
    const Color masonry=pick({0x9e7767,0xa38777,0x806256,0x967566})|Masonry;
    const bool halfBrick=random()%3!=0;
    box(x,y,.08,w+.21,d+.21,.25,Stone);
    const double lower=halfBrick?step:.49;
    box(x,y,.27,w,d,lower,masonry);
    if(h>lower) box(x,y,.27+lower,w,d,h-lower,plaster);
    box(x,y,.26+lower,w+.081,d+.081,.073,0xcac1b0);
    panes(x,y,.27,w,d,floors,step,3,Style::Villa);
    if(floors>1) box(x,y,.27+step,w+.09,d+.09,.09,Cream);
    drain(x-w/2+.118,front+.075,top);
    drain(x+w/2-.118,y-d/2-.067,top,-.15);
    const auto rear=side(x,y,w,d,2);
    if(random()%3) {
        rear.block(-w*.29,top-.73,.787,.418,.318,0xb0b1a9,.181);
        for(int j=0;j<4;++j) rear.rect(-w*.29,top-.665+j*.075,.653,.033,0x687070,.348);
        rear.block(-w*.29+.388,.34,.053,top-.899,.056,Concrete,.12);
    }
    const bool turn=(random()%4)==0;
    const double pitch=range(.98,1.76),hip=random()%3==0?0:range(.65,1.52);
    roof(x,y,top,w+.47,d+.47,pitch,tiles,hip,plaster,turn);
    if(random()%5!=0) {
        box(x-1.24,y-.6,top-.04,.41,.49,pitch+.39,masonry);
        box(x-1.24,y-.6,top+pitch+.21,.46,.537,.071,0x684c3e);
        box(x-1.24,y-.6,top+pitch+.35,.524,.594,.093,Stone);
        for(int t:{-1,1}) {
            cyl(x-1.24,y-.6+t*.129,top+pitch+.44,.096,.15,0x714b3e,8,.084);
            cyl(x-1.24,y-.6+t*.129,top+pitch+.587,.074,.018,0x24292a,8);
        }
    }
    if(!turn && random()%2==0) {
        const double u=x+range(-.6,.67);
        box(u,y+d*.28,top+.13,1.34,1.19,pitch*.65,plaster);
        box(u,y+d*.28+.61,top+pitch*.33,.79,.052,pitch*.36,Glass);
        roof(u,y+d*.28,top+.11+pitch*.65,1.61,1.47,.47,tiles,0,plaster,true);
    }
    // Recessed doorway, sheltered stoop and an offset garage or conservatory.
    box(x,front,.22,1.1,.145,1.46,White);
    box(x,front+.09,.26,.83,.056,1.32,Wood);
    box(x,front+.13,.83,.56,.025,.58,Glass);
    box(x,front+.15,.892,.036,.028,.524,0x6c5748);
    box(x+.306,front+.15,.757,.064,.043,.096,0xa89872);
    box(x+.616,front+.119,1.265,.125,.104,.219,Iron);
    box(x+.616,front+.176,1.292,.083,.022,.158,CeilingLight);
    box(x,front+.49,.101,1.63,1.05,.168,Concrete);
    box(x,front+1.106,.107,1.769,.246,.085,0xa19e93);
    box(x,front+.447,.273,.84,.392,.025,0x614f3c);
    if(random()%3) roof(x,front+.47,1.77,1.88,1.29,.43,tiles,0,plaster,true);
    else box(x,front+.47,1.72,1.72,1.16,.131,tiles);
    for(int s:{-1,1}) box(x+s*.69,front+.88,.264,.1,.1,1.46,White);
    box(x,(4.05+front)/2,.078,1.2,4.07-front,.035,0xaaa99d);
    for(double p=front+1.31;p<4.;p+=.472)
        box(x,p,.114,1.186,.019,.012,0x706d64);
    const double garageX=3.17,garageY=y+.35;
    if(random()%4!=0) {
        box(garageX,garageY,.08,2.45,3.27,1.65,halfBrick?masonry:plaster);
        roof(garageX,garageY,1.78,2.68,3.53,.68,tiles,0,plaster,true);
        box(garageX,garageY+1.647,.12,1.98,.07,1.41,0x929e9d);
        for(int i=0;i<5;++i) box(garageX,garageY+1.687,.28+i*.236,1.92,.027,.026,0x657073);
        for(int i=-1;i<=1;++i) box(garageX+i*.565,garageY+1.712,1.256,.447,.024,.146,Glass);
        box(garageX,(4.06+garageY+1.63)/2,.079,2.35,4.06-garageY-1.63,.028,Stone);
    } else {
        box(3,-1,.083,2.36,4.5,.11,Cream);
        box(3,-1,.2,2.04,4.16,.035,0x48acb7);
        cyl(3,1.82,.1,.035,1.32,Wood,6);
        cyl(3,1.82,1.42,.72,.32,pick({Cream,0xe6ae4d,0x60959c}),8,.05);
    }
    for(int s:{-1,1}) {
        box(s*4.79,-.49,.08,.15,8.48,.48,masonry);
        box(s*4.79,-.49,.56,.194,8.48,.053,0xb1aa9c);
        for(int j=0;j<4;++j) box(s*4.79,-4.67+j*2.774,.08,.231,.236,.632,masonry);
    }
    box(0,-4.74,.08,9.58,.16,.52,masonry);
    box(x-.9,3.59,.096,.068,.071,.596,Iron);
    box(x-.9,3.59,.692,.263,.249,.169,pick({0x794638,0x405553,0x535d62}));
    box(x-.9,3.722,.781,.173,.016,.026,0x252d2e);
    if(random()%2) planter(x-1.55,front+.348,.084,1.19,.51,3);
    box(-3.31,3.68,.08,2.72,.32,.48,Shrub);
    for(int i=0;i<5;++i) crown(-4.32+i*.52,3.66,.47,.34,range(.21,.39),leaf());
    if(random()%2==0) {
        box(.91,3.54,.08,1.17,.68,.19,0x9f8067);
        for(int i=0;i<3;++i) crown(.56+i*.36,3.52,.47,.28,.33,leaf());
    }
    tree(-3.72,2.36,range(2.15,3.54));
    tree(3.63,-3.7,range(2.35,3.78));
    if(random()%2) tree(-3.97,-2.7,range(2.5,3.85),true);
}

void Lot::apartment() {
    ground(lawn());
    const int floors=(level==2?3:7)+int(random()%(level==2?3:5));
    const double step=1.68, w=range(5.5,6.85),d=range(4.55,5.49),y=-.68;
    const double front=y+d*.5, top=.24+floors*step;
    const Color plaster=wall(),detail=pick({0x826457,0x798c92,0x55686b,0x955e48,0xa69580});
    const bool projectingCore=random()%2==0;
    box(0,y,.081,w+.38,d+.38,.255,Stone);
    box(0,y,.24,w,d,floors*step,projectingCore?plaster:(Masonry|plaster));
    panes(0,y,.24,w,d,floors,step,5,Style::Apartment);
    const Color rails=pick({0x475b5f,0x495355,0x4d5659});
    for(int s:{-1,1}) {
        const double x=s*w*.33;
        box(s*(w/2-.15),y,.24,.33,d+.13,floors*step,detail);
        for(int i=1;i<floors;++i) {
            const double v=.24+step*i;
            box(x,front+.295,v,1.96,.72,.103,0xb4b3a9);
            box(x,front+.646,v+.101,1.94,.045,.101,0xd5d5cc);
            box(x,front+.627,v+.599,1.94,.046,.049,rails);
            for(int j=-3;j<=3;++j) {
                const double u=x+j*.312;
                // Narrow metal pickets are drawn as two-plane strips.
                g.quad({u-.017,front+.622,v+.199},{u-.017,front+.622,v+.611},
                       {u+.017,front+.622,v+.611},{u+.017,front+.622,v+.199},rails);
                if(j%3==0) box(u,front+.622,v+.199,.036,.049,.411,rails);
            }
            for(int t:{-1,1}) box(x+t*.934,front+.323,v+.6,.042,.623,.046,rails);
            if((i+s)%4==0) {
                const double xx=s*(w*.5+.154),zz=v+.735;
                box(xx,y-.5,zz,.299,.62,.354,0xb8b9b1);
                for(int t=0;t<4;++t) box(xx+s*.152,y-.5,zz+.062+t*.071,.013,.51,.024,0x69797b);
                g.beam({xx,y-.245,zz},{xx,y+.057,zz-.152},.04,0x858f8d);
            }
            if((i+s)%3==0) {
                box(x+.39,front+.629,v+.572,.77,.219,.151,0x805e4c);
                for(int j=-1;j<=1;++j) crown(x+.39+j*.222,front+.63,v+.782,.189,.208,Shrub,9);
            }
        }
        box(s*2.66,3.69,.081,1.93,.525,.211,0x9c9e93);
        for(int j=0;j<4;++j) crown(s*(2.01+j*.435),3.681,.411,.304,.34,leaf(),11);
        tree(s*3.83,2.9,range(2.3,3.88));
        tree(s*3.92,-2.9,range(2.4,4.15),true);
    }
    if(projectingCore) {
        box(0,front+.074,.24,1.51,.29,top+.18,detail);
        box(0,front+.22,1.92,.91,.06,top-1.74,Glass);
        for(int i=1;i<floors;++i) box(0,front+.26,.23+i*step,1.46,.09,.145,Concrete);
    }
    box(0,front+.06,.14,1.45,.16,1.54,Glass);
    box(0,front+.41,1.71,2.1,1.11,.17,detail);
    box(0,(4.05+front)/2,.078,2.29,4.07-front,.08,Concrete);
    if(level==2 && random()%3==0) roof(0,y,top,w+.4,d+.4,1.39,tile(),1.36);
    else {
        terrace(0,y,top,w,d);
        box(-w*.26,y-.55,top+.16,1.86,2.15,.96,detail);
        box(-w*.26,y-.55,top+1.12,1.95,2.26,.1,Concrete);
        hvac(1.18,y,top+.17);
        hvac(1.18,y-1.07,top+.17);
        if(random()%2) solar(.03,y+1.32,top+.17,5);
        else {
            cyl(-w*.26,y-.55,top+1.22,.55,1.04,0x738d94,12);
            for(double z:{.05,.86}) cyl(-w*.26,y-.55,top+1.22+z,.566,.08,0xb1bdb9,12);
            cyl(-w*.26,y-.55,top+2.26,.56,.21,0xa4adaf,12,.24);
        }
    }
}

// Furniture sits behind the physical curtain wall. The perimeter and the
// corners are kept clear, so light can pass through from the opposite facade.
void Lot::interior(double cx,double cy,double bottom,double height,double w,double d,int floor) {
    const Color oak=pick({0x946748,0xac865d,0x8b7158,0x9b785f});
    const Color fabric=pick({0x314553,0x53675f,0x55616c,0x605652});
    const double top=bottom+height;
    const auto chair=[&](double x,double y,int s) {
        box(x,y,bottom,.12,.13,.217,0x3b4348);
        box(x,y,bottom+.217,.332,.318,.06,fabric);
        box(x,y+s*.134,bottom+.27,.325,.054,.325,fabric);
    };
    const auto desk=[&](double x,double y,int s) {
        box(x,y,bottom+.375,1.08,.49,.046,0xd1cbbd);
        for(int sideSign:{-1,1}) box(x+sideSign*.447,y,bottom,.059,.42,.375,0x657072);
        box(x,y-s*.064,bottom+.42,.081,.081,.17,0x393f40);
        box(x,y-s*.064,bottom+.526,.364,.039,.201,0x263d4a);
        chair(x,y+s*.425,s);
    };
    // An offset central lift shaft, brushed metal doors and a linen-coloured
    // reveal. A compact riser leaves sight lines through both end bays.
    const double liftX=cx-.18,liftY=cy-.26;
    box(liftX,liftY,bottom,1.245,.89,height,floor==0?oak:0xa39888);
    box(liftX,liftY+.455,bottom,.758,.031,1.113,0x69767a);
    box(liftX,liftY+.477,bottom,.021,.018,1.113,0x2e373d);
    if(floor==0) {
        box(cx,cy+d*.227,bottom,1.78,.49,.51,oak);
        box(cx,cy+d*.227,bottom+.51,1.87,.533,.066,0xe5e2d6);
        box(cx-.36,cy+d*.227,bottom+.57,.337,.084,.186,Slate);
        for(int s:{-1,1}) {
            const double x=cx+s*(w*.5-.88);
            box(x,cy+.05,bottom,.62,1.49,.28,0x776f60);
            box(x+s*.27,cy+.05,bottom+.28,.12,1.49,.38,fabric);
            box(x,cy-1.21,bottom,.5,.5,.39,Stone);
            crown(x,cy-1.21,bottom+.88,.394,.556,leaf());
        }
    } else {
        const double frontY=cy+d*.5-.87, backY=cy-d*.5+.84;
        if(floor%3==0) {
            // Meeting room, six-seat table and an acoustic partition.
            box(cx+.12,frontY,bottom+.36,1.93,.62,.052,oak);
            for(int s:{-1,1}) {
                box(cx+.12+s*.72,frontY,bottom,.095,.51,.36,Slate);
                for(int j=-1;j<=1;++j) chair(cx+.12+j*.664,frontY+s*.514,s);
            }
            box(cx-1.22,frontY,bottom,.071,1.32,1.16,0xb1aa9a);
        } else {
            for(int s:{-1,1}) desk(cx+s*(w*.5-1.11),frontY,1);
            box(cx,frontY-.03,bottom,.079,.83,.812,0x939b99);
            if(floor%2) {
                box(cx+.52,frontY,bottom,.65,.396,.62,oak);
                box(cx+.52,frontY,bottom+.62,.71,.42,.052,0xc5c3b6);
            }
        }
        for(int s:{-1,1}) {
            const double x=cx+s*(w*.5-1.19);
            if((floor+s)%4==0) {
                box(x,backY,bottom,.98,.422,.718,0x858884);
                box(x,backY,bottom+.718,1.01,.44,.053,oak);
                crown(x,backY,bottom+.94,.201,.252,leaf());
            } else desk(x,backY,-1);
        }
    }
    // The underside of each fixture faces down into the room.
    for(int s:{-1,1}) {
        const double x=cx+s*w*.25;
        const double z=top-.057;
        const double lo=cy-d*.27,hi=cy+d*.27;
        g.quad({x-.046,lo,z},{x-.046,hi,z},{x+.046,hi,z},{x+.046,lo,z},CeilingLight);
    }
}

void Lot::office(double w,double d,double y,int floors) {
    // The eight corners run counterclockwise as seen from above. A wall
    // ordered bottom-left, bottom-right, top-right, top-left faces outward.
    struct Plate {
        double x,y,w,d,chamfer;
        std::array<Vec,8> corners(double z,double extra=0) const {
            const double l=x-w*.5-extra,r=x+w*.5+extra,b=y-d*.5-extra,f=y+d*.5+extra,c=chamfer;
            return {{{l+c,b,z},{r-c,b,z},{r,b+c,z},{r,f-c,z},
                     {r-c,f,z},{l+c,f,z},{l,f-c,z},{l,b+c,z}}};
        }
    };
    const int style=int(random()%3);
    const Color metal=pick({0x4c5e68,0x60717a,0x3d4b52,0x706e66});
    const Color fin=pick({0xc4c9c6,0xb2bcb8,0x8d989a,0xa8a398});
    const Color tint=pick({0x628e9e,0x6897a2,0x658998,0x7d9caa,0x628b93});
    const double step=level==3?1.795:1.72;
    const double base=.234, lobbyHeight=2.36, thickness=.114;
    const int lowerEnd=level==3?floors-5:floors-2;
    const int upperEnd=level==3?floors-2:floors;
    const double chamfer=range(.405,.723);
    const double shift=style==1?-.342:.342;
    const Plate podium{0,y,w,d,chamfer};
    const Plate middle{shift,y-.25,w-.97,d-.91,chamfer*.73};
    const Plate crownFloor{shift+.12,y-.449,w-1.58,d-1.44,.29};
    const auto shape=[&](int i)->const Plate& {
        if(i<lowerEnd) return podium;
        return i<upperEnd?middle:crownFloor;
    };
    const auto zAt=[&](int i) { return i==0?base:(base+lobbyHeight+(i-1)*step); };
    const auto slab=[&](const Plate& p,double z,double depth,Color edge,Color floorCol,double extra) {
        const auto bottom=p.corners(z-depth,extra),top=p.corners(z,extra);
        for(int i=0;i<8;++i) {
            const int j=(i+1)%8;
            g.quad(bottom[i],bottom[j],top[j],top[i],edge);
            g.triangle({p.x,p.y,z},top[i],top[j],floorCol);
            g.triangle({p.x,p.y,z-depth},bottom[j],bottom[i],0xc2c2b8);
        }
    };
    slab(podium,base,.155,0xb5b3a9,0xc6beb1,.149);
    // Vertical components are continuous over each setback, including the
    // column line inside the curtain wall. No opaque backing behind the panes.
    const auto section=[&](const Plate& p,int first,int end) {
        if(first==end) return;
        const double z0=zAt(first),z1=zAt(end)-thickness;
        const auto corners=p.corners(z0);
        for(int s:{-1,1}) for(int t:{-1,1}) {
            box(p.x+s*(p.w*.5-.573),p.y+t*(p.d*.5-.536),z0,.143,.143,z1-z0,0x949b99);
        }
        for(int i=0;i<8;++i) {
            const auto a=corners[i],b=corners[(i+1)%8];
            const double dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
            const double angle=std::atan2(dy,dx)*57.29577951308232;
            const int count=i%2?1:std::max(3,int(std::round(len/.755)));
            const double nx=dy/len,ny=-dx/len;
            const auto point=[&](double t,double z,double offset=0.) {
                return Vec{a.x+t*dx+offset*nx,a.y+t*dy+offset*ny,z};
            };
            for(int j=0;j<count;++j) {
                const double t=double(j)/count,u=double(j+1)/count;
                const bool blade=j>0 && (j+(style==2?1:0))%3==0;
                const auto pos=point(t,z0,blade?.07:.006);
                const double width=j==0?.067:(blade?.058:.038);
                box(pos.x,pos.y,z0,width,blade?.212:.074,z1-z0,blade?fin:metal,angle);
                // The diffuser is mounted on the outer face of its own metal
                // extrusion. Keep corners continuous over a run of floors.
                if(j==0 || blade) {
                    const double standoff=blade?.185:.052;
                    const auto strip=point(t,z0,standoff);
                    box(strip.x,strip.y,z0+.024,j==0?.045:.032,.017,z1-z0-.048,TowerFin,angle);
                }
                const double bias=range(.015,.105);
                for(int k=first;k<end;++k) {
                    const double low=zAt(k),high=zAt(k+1)-thickness;
                    const Color painted=blend(tint,0xbad6de,bias+.125*k/floors);
                    g.quad(point(t,low),point(u,low),point(u,high),point(t,high),GlazingTag|(painted&0xffff00u)|unsigned(200+floors));
                    if(k && random()%13==0) {
                        const double lowBlind=high-range(.31,.93);
                        const Color shade=pick({0xb6b2a1,0x9eaaa9,0xcbc6b5});
                        g.quad(point(t,lowBlind,-.099),point(u,lowBlind,-.099),
                               point(u,high,-.099),point(t,high,-.099),shade);
                    }
                }
            }
            if((i==2 || i==6) && (level==3 || style==2)) {
                // A paired full-height spine accents the short elevations.
                for(double t:{.29,.333}) {
                    const Vec q=point(t,z0,.096);
                    box(q.x,q.y,z0,.059,.253,z1-z0,fin,angle);
                }
            }
        }
    };
    section(podium,0,lowerEnd);
    section(middle,lowerEnd,upperEnd);
    section(crownFloor,upperEnd,floors);
    for(int i=0;i<floors;++i) {
        const Plate& p=shape(i);
        const double low=zAt(i),high=zAt(i+1);
        const bool ledge=i+1==lowerEnd||i+1==upperEnd||i+1==floors;
        const Color edge=ledge?fin:(style==2?0x869397:metal);
        slab(p,high,thickness,edge,ledge?0x999d98:pick({0x767670,0x82796d,0x6d777b}),ledge?.123:.042);
        interior(p.x,p.y,low,high-thickness-low,p.w,p.d,i);
        // Recessed coves illuminate the core behind the real furniture.
        // A separate continuous ribbon traces the exposed terrace fascias.
        const auto inner=p.corners(high-.205,-.615);
        const auto outer=p.corners(high-.057,ledge?.135:.052);
        for(int j=0;j<8;++j) {
            const int next=(j+1)%8;
            if(j%2==0) {
                const auto a=inner[j],b=inner[next];
                g.quad({a.x,a.y,a.z-.068},{b.x,b.y,b.z-.068},b,a,TowerCove);
            }
            if(ledge) g.beam(outer[j],outer[next],.048,TowerRim);
        }
        if(ledge && i+1<floors) {
            const double front=p.y+p.d*.5;
            box(p.x,front-.181,high,p.w-1.41,.289,.195,0x676f69);
            for(int j=0;j<7;++j) {
                const double x=p.x+(j-3)*(p.w-1.86)/6.;
                crown(x,front-.176,high+.289,.254,range(.17,.29),leaf());
            }
            for(int s:{-1,1}) {
                const double x=p.x+s*(p.w*.5-.72);
                box(x,front+.018,high,.039,.039,.504,metal);
            }
            box(p.x,front+.018,high+.475,p.w-1.36,.046,.042,metal);
        }
    }
    const double front=y+d*.5;
    box(0,front+.485,1.912,3.11,1.153,.116,metal);
    box(0,front+.95,1.889,2.69,.057,.025,CeilingLight);
    for(int s:{-1,1}) {
        box(s*1.34,front+.88,.082,.074,.074,1.833,fin);
        box(s*.102,front+.051,.636,.034,.047,.41,fin);
        box(s*3.39,3.16,.09,1.51,1.37,.296,Concrete);
        tree(s*3.39,3.16,range(2.91,3.67));
        for(int j=0;j<4;++j) {
            const double angle=.54+j*1.570796327;
            crown(s*3.39+.51*std::cos(angle),3.16+.49*std::sin(angle),.517,
                  .279,.296,blend(leaf(),0x486632,.49),12);
        }
    }
    box(0,front+.564,.078,3.46,1.34,.102,0xadafa9);
    // Set the plant room in from the roof edge and screen it with thin,
    // separated metal louvres. Its inclined edge gives the tower a distinct cap.
    const auto& p=shape(floors-1);
    const double top=zAt(floors),x=p.x-.5,cy=p.y-.1;
    const double mech=level==3?1.68:.94;
    box(x,cy,top,2.037,1.91,mech,0x535f63);
    box(x,cy,top+mech,2.163,2.01,.087,fin);
    for(int i=0;i<11;++i) {
        const double h=mech+.23+i*(level==3?.062:.03);
        for(int s:{-1,1}) {
            box(x-.99+i*.198,cy+s*1.048,top,.084,.133,h,fin);
            box(x-.99+i*.198,cy+s*1.124,top+.036,.044,.018,h-.042,TowerCrown);
        }
    }
    for(int s:{-1,1}) {
        g.beam({x-.99,cy+s*1.048,top+mech+.23},{x+.99,cy+s*1.048,top+mech+(level==3?.85:.53)},.084,fin);
        hvac(p.x+1.156,cy+s*.484,top+.013,1.01);
    }
    if(level==3) {
        const double baseZ=top+mech+.09;
        cyl(x,cy,baseZ,.073,2.34,Iron,6,.024);
        cyl(x,cy,baseZ+2.34,.066,.094,TowerBeacon,8);
        for(int s:{-1,1}) {
            box(x+s*.195,cy,baseZ+.69,.079,.14,.71,Concrete);
            g.beam({x+s*.72,cy-.62,baseZ},{x,cy,baseZ+1.54},.027,Iron);
        }
    }
}

void Lot::shop() {
    const unsigned storefront=state%7u;
    ground(0x9d9f99);
    const Color accent=pick({0x72483e,0x2a4a47,0x95744b,0x354d60,0x754239});
    const double w=range(6.1,7.55),d=range(4.92,5.84),y=-.75,front=y+d/2;
    const int floors=level==1?2+int(random()%2):(level==2?5+int(random()%3):10+int(random()%5));
    if(level>1) { office(w,d,y,floors); return; }
    const double step=1.72,top=2.17+(floors-1)*step;
    box(0,y,.081,w+.29,d+.29,.11,Concrete);
    interior(0,y,.191,1.667,w,d,0);
    box(0,y,1.857,w,d,.287,0x9c9284);
    for(int dir=0;dir<4;++dir) {
        const auto f=side(0,y,w,d,dir);
        f.rect(0,.19,f.length,1.67,GlazingTag|0x85a3a7u,0);
        for(int i=0;i<=5;++i) f.block((i*.2-.5)*(f.length-.081),.17,.082,1.73,.102,Iron);
    }
    box(0,y,1.86,w+.3,d+.3,.32,accent);
    // Enamel fascia with original stroke lettering. Paths use horizontal
    // and vertical digit pairs on a 6 x 8 grid, with room above for accents.
    constexpr const char* names[]={"CA PHE","BANH MI","SEN","TRA","VINH AN","AN VIEN","PHO"};
    const std::string name=names[storefront];
    const Color enamel=blend(accent,0x101b20,.614);
    const double pitch=.286,glyph=.217,letterY=front+.264;
    const double width=std::max(2.04,pitch*name.size()+.71);
    box(0,front+.197,1.841,width,.113,.451,enamel);
    for(double z:{1.862,2.267}) box(0,front+.257,z,width-.054,.009,.012,0xb7986e);
    for(int s:{-1,1}) {
        box(s*(width*.5-.121),front+.263,2.047,.117,.015,.017,0xdfc79d);
        box(s*(width*.5-.121),front+.263,2.09,.076,.015,.009,0xdfc79d);
    }
    for(std::size_t j=0;j<name.size();++j) {
        const double left=(double(j)-.5*(name.size()-1))*pitch-glyph/2;
        auto stroke=[&](double x0,double y0,double x1,double y1,double weight=.031) {
            const double dx=(x1-x0)*glyph/6.,dz=(y1-y0)*.0281;
            const double k=weight*.5/std::hypot(dx,dz),u=dz*k,v=-dx*k;
            const double x=left+x0*glyph/6.,z=1.922+y0*.0281;
            const auto p=[&](int n,int s) {
                const double t=n?1.+k*.57:-k*.57;
                return Vec{x+t*dx+s*u,letterY,z+t*dz+s*v};
            };
            g.quad(p(0,-1),p(1,-1),p(1,1),p(0,1),0xffedbf);
        };
        auto path=[&](const char* points) {
            for(const char* q=points;q[2];q+=2) stroke(q[0]-'0',q[1]-'0',q[2]-'0',q[3]-'0');
        };
        switch(name[j]) {
            case 'A': path("003860");path("1353");break;
            case 'B': path("00084867654404");path("4463614000");break;
            case 'C': path("6758180701105061");break;
            case 'E': path("68080060");path("0454");break;
            case 'H': path("0008");path("6068");path("0464");break;
            case 'I': path("3038");break;
            case 'M': path("0008336860");break;
            case 'N': path("00086068");break;
            case 'O': path("011050616758180701");break;
            case 'P': path("00084867654404");break;
            case 'R': path("00084867654404");path("3460");break;
            case 'S': path("675818070615536261501001");break;
            case 'T': path("0868");path("3830");break;
            case 'V': path("083068");break;
            default:break;
        }
        // CÀ PHÊ, BÁNH MÌ, SEN, TRÀ, VĨNH AN, AN VIÊN, PHỞ.
        if((storefront==0 && j==1)||(storefront==1 && j==6)||(storefront==3 && j==2))
            stroke(1.6,10.8,3.45,9.36,.022);
        if(storefront==1 && j==1) stroke(4.55,10.73,2.7,9.36,.022);
        if((storefront==0 && j==5)||(storefront==5 && j==5)) {
            stroke(1.37,9.35,3.,10.73,.022);stroke(3.,10.73,4.63,9.35,.022);
        }
        if(storefront==4 && j==1) {
            stroke(1.,9.48,2.,10.27,.022);stroke(2.,10.27,4.,9.65,.022);stroke(4.,9.65,5.,10.4,.022);
        }
        if(storefront==6 && j==2) {
            stroke(5.17,7.84,6.58,8.39,.022);stroke(6.58,8.39,6.58,9.45,.022);
            stroke(2.,10.33,2.8,10.95,.021);stroke(2.8,10.95,3.95,10.44,.021);
            stroke(3.95,10.44,3.,9.21,.021);
        }
    }
    for(int s:{-1,1}) {
        box(s*w*.491,front+.037,.129,.177,.226,1.74,Masonry|0x987c67);
        box(s*w*.491,front+.037,1.732,.247,.257,.13,Stone);
        box(s*.062,front+.046,.704,.039,.043,.32,0x9d967c);
        drain(s*(w*.5-.107),y-d*.5-.059,top,-.124);
    }
    box(0,front+.281,.077,1.924,.582,.114,0x847e74);
    {
        const Color plaster=wall();
        const Color upperWall=random()%3?(Masonry|pick({0xaa8c79,0x9b6e5c,0xae9c87,0x956f62})):plaster;
        box(0,y,2.17,w,d,top-2.17,upperWall);
        panes(0,y,2.17,w,d,floors-1,step,5,Style::Villa);
        box(0,y,top-.229,w+.137,d+.137,.087,0xb5aa96);
        box(0,y,top-.126,w+.273,d+.273,.099,0xcac2b4);
        for(int i=1;i<floors-1;++i) box(0,y,2.104+i*step,w+.123,d+.123,.084,0xc9bcaa);
        const int awnings=random()%2?3:2;
        const bool striped=random()%3==0;
        for(int k=0;k<awnings;++k) {
            const double span=(w-.31)/awnings,mid=(k+.5-awnings*.5)*span;
            const int strips=striped?7:1;
            for(int i=0;i<strips;++i) {
                const double a=mid-(span-.117)*.5+i*(span-.117)/strips,b=a+(span-.117)/strips;
                const Color cloth=(striped && i%2)?0xcfc5ac:accent;
                g.quad({a,front,1.817},{b,front,1.817},{b,front+.754,1.55},{a,front+.754,1.55},cloth);
                box((a+b)/2,front+.754,1.423,b-a,.044,.128,cloth);
            }
            for(int s:{-1,1}) {
                const double x=mid+s*(span*.5-.097);
                g.beam({x,front+.038,1.219},{x,front+.731,1.541},.037,0x454c4b);
            }
        }
        for(int s:{-1,1}) {
            const double tx=s*(1.85+.138*((storefront+(s==1?2:0))%4));
            const double ty=3.289+.139*((storefront+(s==1?1:0))%3);
            cyl(tx,ty,.078,.188,.059,Iron,8);
            cyl(tx,ty,.133,.041,.365,Iron,6);
            cyl(tx,ty,.495,.336,.055,Wood,10);
            for(int t:{-1,1}) {
                const double x=tx+t*.501,seatY=ty+t*.076*s;
                box(x,seatY,.083,.238,.212,.217,Iron);
                box(x,seatY,.3,.32,.325,.047,Wood);
                box(x+t*.139,seatY,.346,.046,.317,.286,Wood);
            }
            planter(s*(w*.5+.337),3.16,.079,.548,.572,1);
            if(floors>2) {
                const double x=s*w*.398;
                box(x,front+.174,4.089,.891,.375,.103,Stone);
                box(x,front+.338,4.54,.896,.04,.051,Iron);
                for(int n=-2;n<=2;++n) box(x+n*.207,front+.338,4.184,.031,.035,.376,Iron);
            }
        }
        if(random()%2==0) { roof(0,y,top,w+.32,d+.32,1.26,tile(),1.55); return; }
    }
    terrace(0,y,top,w,d);
    box(-w*.22,y-.54,top+.16,2.14,2.29,.77,0xadb6b4);
    hvac(1.33,y-.81,top+.17,1.51);
    hvac(1.33,y+.31,top+.17,1.51);
    if(random()%2) solar(.24,y+1.36,top+.17,5);
}

void Lot::hall() {
    ground(0xc8c4b4);
    constexpr Color Sandstone=Masonry|0xc8b89c;
    constexpr Color Limestone=0xc6bda7, Bronze=0x645442, Patina=0x476b62;
    const int floors=level==3?3:2;
    const double top=.56+floors*1.91;
    for(int i=0;i<4;++i) {
        box(0,1.5,.08+i*.117,4.25-i*.22,3.58-i*.41,.12,Limestone);
        box(0,3.261-i*.205,.164+i*.117,4.28-i*.22,.108,.037,Cream);
    }
    box(0,-1.12,.078,8.85,4.82,.48,Stone);
    box(0,-1.12,.091,8.94,4.91,.124,0x837e73);
    box(0,-1.12,.489,8.93,4.888,.094,Limestone);
    box(0,-1.12,.55,8.52,4.53,top-.55,Sandstone);
    panes(0,-1.12,.55,8.52,4.53,floors,1.91,9,Style::Classic);
    for(int i=1;i<=floors;++i) {
        box(0,-1.12,.392+i*1.91,8.68,4.67,.069,0xa19988);
        box(0,-1.12,.45+i*1.91,8.75,4.71,.14,Cream);
        box(0,-1.12,.551+i*1.91,8.866,4.82,.059,Limestone);
    }
    box(0,-1.12,top-.247,8.86,4.77,.129,0x9e988a);
    for(int j=-11;j<=11;++j) box(j*.364,1.244,top-.245,.131,.157,.176,0xe2ddca);
    roof(0,-1.12,top+.12,8.99,4.92,1.58,Copper,1.65);
    for(int s:{-1,1}) {
        drain(s*4.256,-3.462,top,-.088);
        box(s*4.12,-1.12,.55,.29,4.73,top-.55,0xddd4bf);
        for(int j=-6;j<=6;++j) box(s*4.424,-1.12+j*.352,top-.245,.121,.126,.176,Cream);
        box(s*4.495,-1.12,top+.058,.068,4.909,.073,Patina);
        // Alternating long and short stone returns wrap the rendered corners.
        for(int end:{-1,1}) {
            for(int k=0;.593+k*.321<top-.369;++k) {
                const double span=k%2?.215:.325;
                box(s*(4.349-span*.5),-1.12+end*(2.401-span*.5),.593+k*.321,
                    span,span,.296,k%3?Limestone:0xd0c5ad);
            }
        }
        const double pipeX=s*4.399;
        cyl(pipeX,.88,.184,.046,top-.365,Patina,8);
        g.beam({pipeX,.88,top-.181},{s*4.495,.88,top+.081},.089,Patina);
        g.beam({pipeX,.88,.192},{s*4.56,.88,.125},.093,Patina);
        for(int k=0;k<floors;++k) box(pipeX,.88,.715+k*1.91,.134,.121,.049,Bronze);
        for(double x:{.49,1.37}) {
            box(s*x,2.04,.542,.469,.469,.114,Limestone);
            cyl(s*x,2.04,.54,.225,.26,Stone,8);
            cyl(s*x,2.04,.8,.155,top-.96,White,16,.138);
            cyl(s*x,2.04,top-.19,.238,.24,Cream,8);
            cyl(s*x,2.04,.81,.19,.092,0xb3aa9b,10);
            cyl(s*x,2.04,.746,.219,.064,Cream,12,.19);
            cyl(s*x,2.04,top-.413,.162,.067,Limestone,12);
            cyl(s*x,2.04,top-.34,.174,.12,0xcfcabb,10,.205);
            box(s*x,2.04,top-.155,.5,.5,.115,Limestone);
        }
        box(s*3.39,2.86,.08,2.12,1.93,.19,Cream);
        box(s*3.39,2.86,.27,1.88,1.72,.22,Shrub);
        tree(s*3.43,2.87,3.2,true);
        for(int j=0;j<5;++j) crown(s*(2.69+j*.352),3.473,.563,.267,.289,Shrub,9);
        for(int k=0;k<=4;++k) {
            const double tread=2.423+k*.204;
            cyl(s*1.74,tread,.531-k*.089,.022,.512-k*.008,Iron,6);
        }
        g.beam({s*1.74,2.385,1.062},{s*1.74,3.278,.638},.049,Bronze);
        g.beam({s*1.74,2.423,.817},{s*1.74,3.239,.429},.029,Iron);
        if(level>1) tree(s*4.09,-4.1,3.92,true);
    }
    box(0,1.24,.55,1.24,.22,1.67,Wood);
    const auto entry=side(0,-1.12,8.52,4.53,0);
    for(int t:{-1,1}) {
        box(t*.274,1.362,.697,.419,.045,.42,0x604632);
        box(t*.274,1.362,1.26,.417,.045,.783,Glass);
        entry.rect(t*.274,1.26,.417,.783,GlazingTag|0x546d74,.245);
        box(t*.274,1.399,1.258,.028,.024,.789,Bronze);
        box(t*.274,1.399,1.705,.429,.022,.026,Bronze);
        box(t*.068,1.392,1.13,.046,.054,.183,0xad9161);
        box(t*.644,1.289,.556,.126,.252,1.665,Limestone);
        box(t*.644,1.316,2.116,.188,.274,.105,Cream);
        box(t*.891,1.34,1.885,.084,.33,.061,Iron);
        box(t*.891,1.482,1.692,.124,.133,.205,CeilingLight);
        box(t*.891,1.482,1.681,.162,.161,.044,Iron);
        box(t*.891,1.482,1.896,.194,.195,.067,Iron);
    }
    // Radial glazing bars and individually shaded voussoirs over the doors.
    const auto fan=[&](int k,double r,double depth) {
        const double a=(k-6)*.261799387799;
        return entry.pt(std::sin(a)*r,2.216+std::cos(a)*r,depth);
    };
    for(int k=0;k<12;++k) {
        g.triangle(entry.pt(0,2.216,.211),fan(k,.56,.211),fan(k+1,.56,.211),Glass);
        g.triangle(entry.pt(0,2.216,.223),fan(k,.56,.223),fan(k+1,.56,.223),GlazingTag|0x546d74);
        g.quad(fan(k,.713,.271),fan(k+1,.713,.271),fan(k+1,.56,.271),fan(k,.56,.271),k%2?Cream:Limestone);
        g.quad(fan(k,.56,.271),fan(k+1,.56,.271),fan(k+1,.56,.209),fan(k,.56,.209),0x8b7b66);
        if(k>0 && k%2==0) g.beam(entry.pt(0,2.216,.241),fan(k,.56,.241),.028,Bronze);
    }
    box(0,1.394,2.174,1.19,.084,.063,Bronze);
    box(0,1.69,top-.07,3.63,1.85,.32,Cream);
    box(0,1.69,top-.079,3.741,1.936,.07,Limestone);
    box(0,1.69,top+.158,3.817,2.048,.086,0xb5aa94);
    for(int k=-7;k<=7;++k) box(k*.239,2.646,top+.06,.113,.11,.113,Cream);
    roof(0,1.69,top+.28,3.82,2.04,1.04,Copper,0,Cream,true);
    for(int s:{-1,1}) {
        g.beam({s*1.879,2.731,top+.267},{0,2.731,top+1.29},.107,Limestone);
        g.beam({s*1.629,2.747,top+.268},{0,2.747,top+1.159},.038,0x92816d);
    }
    box(0,2.727,top+.237,3.829,.114,.074,Cream);
    // A cast bronze relief, set back from the moulded edge of the pediment.
    const auto crest=[&](int k,double r,double depth) {
        const double a=k*.314159265359;
        return Vec{std::sin(a)*r,2.71+depth,top+.615+std::cos(a)*r};
    };
    for(int k=0;k<20;++k) {
        g.quad(crest(k,.266,.003),crest(k+1,.266,.003),crest(k+1,.246,.052),crest(k,.246,.052),Limestone);
        g.triangle(crest(0,0,.052),crest(k,.246,.052),crest(k+1,.246,.052),Patina);
        if(k%2==0) g.triangle(crest(0,0,.104),crest(k,k%4?.09:.215,.057),
                             crest(k+2,k%4?.215:.09,.057),k%4?0xb28845:0xd8af63);
    }
    // Masonry bell tower and four clock faces, each with a raised brass bezel.
    const double y=-.52, z=top+1.12;
    box(0,y,top,2.18,2.1,3.48,Sandstone);
    box(0,y,z,2.39,2.32,.21,Cream);
    box(0,y,z+.205,2.464,2.387,.059,Limestone);
    box(0,y,z+1.964,2.31,2.243,.084,0xa0947f);
    box(0,y,z+2.03,2.41,2.32,.21,Cream);
    box(0,y,z+2.213,2.528,2.452,.119,Limestone);
    box(0,y,z+2.308,2.637,2.554,.058,Patina);
    for(int dir=0;dir<4;++dir) {
        const auto f=side(0,y,2.18,2.1,dir);
        const double cz=z+1.14;
        for(int s:{-1,1}) {
            f.block(s*.92,z+.21,.16,1.84,.12,Cream,.032);
            f.block(s*.92,z+.254,.226,.16,.159,Limestone,.052);
            f.block(s*.92,z+1.859,.236,.132,.165,Limestone,.052);
        }
        for(int j=0;j<12;++j) {
            const double a=j*.52359877559;
            const double start=j%3?.448:.402;
            g.beam(f.pt(start*std::sin(a),cz+start*std::cos(a),.074),
                   f.pt(.519*std::sin(a),cz+.519*std::cos(a),.074),j%3?.034:.049,Iron);
        }
        // Keep the face plane independent of the projecting metalwork.
        // The film renderer rotates the two hands about this centre.
        const auto clockPoint=[&](int k,double radius,double depth) {
            const double a=k*.174532925199433;
            return f.pt(std::sin(a)*radius,cz+std::cos(a)*radius,depth);
        };
        for(int i=0;i<36;++i) {
            const auto band=[&](double outer,double from,double inner,double to,Color col) {
                g.quad(clockPoint(i,outer,from),clockPoint(i+1,outer,from),
                       clockPoint(i+1,inner,to),clockPoint(i,inner,to),col);
            };
            band(.739,0,.715,.084,0x8a806e);
            band(.715,.084,.645,.104,(i/3)%2?Limestone:0xd5cbb3);
            band(.645,.104,.619,.147,Bronze);
            band(.619,.147,.579,.142,0xc79c58);
            band(.579,.142,.56,.057,0x614b34);
            g.triangle(f.pt(0,cz,.057),clockPoint(i,.56,.057),clockPoint(i+1,.56,.057),White);
        }
        g.beam(f.pt(0,cz,.084),f.pt(-.31,cz+.23,.084),.066,Slate);
        g.beam(f.pt(0,cz,.084),f.pt(.05,cz+.47,.084),.055,Slate);
    }
    roof(0,y,z+2.43,2.69,2.61,1.35,Copper,1.31);
    cyl(0,y,z+3.403,.479,.171,Patina,8,.458);
    cyl(0,y,z+3.561,.419,.59,0x223330,8,.369);
    for(int k=0;k<8;++k) {
        const double a=k*.7853981633974;
        g.beam({.421*std::sin(a),y+.421*std::cos(a),z+3.568},
               {.377*std::sin(a),y+.377*std::cos(a),z+4.133},.071,Patina);
    }
    for(int k=0;k<3;++k) cyl(0,y,z+3.745+k*.095,.428-k*.01,.041,Patina,8,.416-k*.01);
    cyl(0,y,z+4.061,.443,.091,0x568075,8,.518);
    cyl(0,y,z+4.15,.53,.95,Copper,8,.058);
    g.sphere({0,y,z+5.135},{.123,.123,.145},0xd2a047,8);
    flagPole(HallMast(level));
}

void Lot::park() {
    ground(lawn());
    box(0,0,.077,1.28,9.83,.045,0xd7c9a3);
    box(0,-.2,.08,9.82,1.22,.048,0xd7c9a3);
    cyl(0,-.2,.09,2.12,.07,0xdecda8,20);
    cyl(0,-.2,.16,1.54,.29,Concrete,20);
    cyl(0,-.2,.45,1.35,.035,0x52a7af,20);
    cyl(0,-.2,.481,.38,.88,Stone,10,.2);
    cyl(0,-.2,1.36,.23,.26,Concrete,12,.79);
    cyl(0,-.2,1.62,.71,.025,0x75bec2,12);
    cyl(0,-.2,1.64,.102,.86,0xa2d6d4,7,.028);
    for(int s:{-1,1}) {
        for(int t:{-1,1}) {
            tree(s*3.62,t*3.21,range(2.92,4.7));
            tree(s*1.74,t*3.33,range(2.1,3.61),true);
            box(s*2.77,t*1.23-.2,.082,2.52,.57,.22,Shrub);
            const Color blossom=pick({0xe6b249,0xd67469,0xe8e3ce});
            for(int k=0;k<4;++k) g.sphere({s*(1.98+k*.52),t*1.23-.2,.37},{.23,.22,.19},blossom,5);
        }
        box(s*2.94,1.86,.13,1.27,.23,.37,Iron);
        box(s*2.94,1.86,.5,1.58,.4,.08,Wood);
        box(s*2.94,2.05,.578,1.58,.085,.38,Wood);
        if(level>1) {
            cyl(s*4.17,-.91,.09,.057,2.46,Iron,6);
            g.sphere({s*4.17,-.91,2.64},{.227,.227,.255},Cream,6);
        }
    }
    if(level==3) {
        for(int i=0;i<8;++i) {
            const double a=i*.7853981634;
            const Vec p={std::cos(a)*1.08,-.2+std::sin(a)*1.08,.5};
            const Vec q={p.x*.57,-.2+std::sin(a)*.52,1.33};
            g.beam(p,q,.04,0x99d6dc);
        }
    }
}

void Lot::farm() {
    ground(0x927245,false);
    const Color crop=pick({0xc8ae58,0xbc9e49,0xa5b363,0x809e49,0xc6b975});
    for(int i=0;i<17;++i) {
        const double x=-4.41+i*.55;
        const double d=(x<.23)?8.97:4.77;
        box(x,-4.54+d/2,.08,.42,d,range(.15,.27),i%4==0?0xb6a457:crop);
    }
    box(2.42,2.38,.078,4.82,4.5,.108,0xb59a71);
    box(2.07,2.37,.17,2.94,3.13,2.01,0xa75c43);
    roof(2.07,2.37,2.22,3.21,3.38,1.13,Slate,0,0xa75c43,true);
    box(2.07,3.96,.17,1.96,.082,1.65,Cream);
    box(2.07,4.02,.18,1.74,.052,1.53,Wood);
    g.beam({1.22,4.07,.2},{2.94,4.07,1.69},.079,Cream);
    g.beam({1.22,4.07,1.69},{2.94,4.07,.2},.079,Cream);
    for(int i=0;i<(level==1?1:2);++i) {
        const double y=1.28+i*1.47, h=2.96+level*.34;
        cyl(4.18,y,.17,.58,h,0xc1c6bf,12);
        cyl(4.18,y,h+.17,.62,.58,0x7f8e94,12,.085);
        for(double t:{.18,.72}) cyl(4.18,y,h*t+.16,.59,.066,0x767d77,12);
    }
    for(double y:{-4.73,4.73}) {
        const double x=y>0?-2.33:0, w=y>0?4.83:9.61;
        for(int j=0;j<6;++j) box(x-w/2+j*w*.2,y,.08,.082,.082,.68,Wood);
        box(x,y,.47,w,.064,.08,0xbba782);
    }
    if(level>2) tree(-3.85,3.48,2.92);
}

void Lot::industry(bool military) {
    ground(0x8e9087);
    const Color siding=Masonry|(military?0x687562:pick({0x946e5a,0x8c6251,0xa29583,0x8e8177}));
    const Color roofCol=military?0x536052:pick({0x526573,0x556c77,0x778486});
    const double h=2.7+level*.48;
    box(-1.12,-1.23,.081,6.57,6.25,h,siding);
    for(int i=0;i<3;++i) {
        const double x=-3.31+i*2.19;
        roof(x,-1.23,h+.115,2.24,6.55,.71,roofCol,0,siding,true,false);
        box(x,1.93,.11,1.72,.079,2.16,0x60696b);
        for(int j=0;j<11;++j) box(x,1.981,.217+j*.18,1.65,.032,.028,0x434c50);
        for(int t:{-1,1}) {
            box(x+t*.888,1.963,.08,.091,.133,2.207,0x4e5150);
            box(x+t*.888,2.046,.091,.092,.054,.583,0xbba066);
            box(x+t*.408,1.998,1.352,.522,.025,.236,0x233846);
        }
        box(x,2.035,2.255,1.994,.429,.118,0x444e52);
        box(x,2.092,2.214,.736,.056,.059,CeilingLight);
        box(x,1.936,2.543,1.89,.095,.399,Glass);
        for(int j=-2;j<=2;++j) box(x+j*.351,1.991,2.546,.037,.027,.399,0xb5b5a9);
        for(int k=0;k<3;++k) {
            const double y=-3.52+1.95*k;
            box(x,y,h+.75,.532,1.138,.145,0x48565c);
            box(x,y,h+.895,.467,1.044,.026,0x8aa3a9);
            box(x,y,h+.921,.487,.038,.019,0xadb8b4);
        }
    }
    drain(-4.336,1.961,h+.131);
    drain(2.075,1.961,h+.131);
    for(int i=0;i<5;++i) {
        box(-4.421,-3.65+1.18*i,h-.83,.05,.94,.56,Glass);
        box(-4.445,-3.65+1.18*i,.1,.09,.066,h,Stone);
    }
    // Loading bays with painted safety margins.
    for(int i=0;i<4;++i) {
        const double x=-4.405+i*2.19;
        box(x,3,.077,.063,2.04,.028,0xc8b57d);
        cyl(x,2.38,.08,.067,.56,0xb9984b,7);
        cyl(x,2.38,.442,.071,.133,0x454641,7);
    }
    if(military) {
        for(int i=0;i<3;++i) {
            box(3.48,-3.42+i*1.35,.09,1.79,1.02,1.04,0x676f53);
            for(int s:{-1,1}) box(3.48+s*.52,-3.42+i*1.35,.09,.064,1.06,1.06,0x424b3e);
        }
        box(3.58,1.81,.08,1.64,2.41,2.45,0x95967b);
        box(3.58,1.81,2.53,1.78,2.57,.66,Glass);
        box(3.58,1.81,3.19,2.05,2.81,.22,0x4d5648);
        flagPole(ArsenalMast);
        for(int i=0;i<2;++i) {
            const double z=2.48+i*.23;
            g.beam({-.76,2.016,z},{-1.12,2.016,z+.18},.068,0xe5bc58);
            g.beam({-1.12,2.016,z+.18},{-1.48,2.016,z},.068,0xe5bc58);
        }
        return;
    }
    const int stacks=level>1?2:1;
    for(int k=0;k<stacks;++k) {
        const double x=3.48,y=-3.4+k*1.86,H=6.15+level*.84-k*1.21;
        cyl(x,y,.08,.71,.87,Stone,10);
        cyl(x,y,.94,.5,H,Masonry|0x85533e,14,.352);
        for(int j=0;j<4;++j) {
            const double fraction=.11+.158*j;
            cyl(x,y,.94+H*fraction,.519-fraction*.148,.067,0x4d5150,14);
        }
        for(int t:{-1,1}) g.beam({x+t*.103,y+.513,1.02},{x+t*.103,y+.421,H*.71},.029,Iron);
        for(int j=0;j<13;++j) {
            const double t=j/12.;
            box(x,y+.513-t*.092,1.035+t*(H*.71-1.02),.238,.037,.026,0x858681);
        }
        for(int i=0;i<3;++i) {
            const double z=H-i*.83;
            const double r=.5-(z-.94)*.148/H+.015;
            cyl(x,y,z,r,.36,Cream,12,r-.007);
        }
        cyl(x,y,H+.94,.375,.095,Slate,12);
        cyl(x,y,H+1.035,.281,.018,0x303234,12);
    }
    for(int i=0;i<2;++i) {
        const double y=.49+i*1.87;
        cyl(3.57,y,.085,.82,2.37,0x999e9b,16);
        cyl(3.57,y,2.45,.84,.53,0x899391,12,.19);
        cyl(3.57,y,1.61,.83,.159,0x5f7f8a,12);
        g.beam({2.12,y,1.25},{3.04,y,1.25},.21,0x777a73);
        for(double z:{.375,1.043,2.187}) cyl(3.57,y,z,.836,.052,0x626f72,16);
        g.beam({3.57,y,2.972},{3.57,y,3.281},.097,0x78878a);
        g.beam({3.57,y,3.241},{2.109,y,3.241},.102,0x78878a);
    }
}

void Lot::power() {
    ground(0xa6a797);
    box(-1.14,1.81,.078,6.66,3.48,3.16,Masonry|0x9d9688);
    box(-1.14,1.81,2.42,6.74,3.55,.61,0x536f7b);
    for(int i=0;i<7;++i) {
        box(-4.23+i*1.03,3.59,.12,.12,.11,3.08,Concrete);
        if(i<6) box(-3.71+i*1.03,3.578,.41,.74,.052,1.57,0x747d7b);
    }
    terrace(-1.14,1.81,3.24,6.66,3.48);
    hvac(.82,1.73,3.41,1.66);
    hvac(-1.31,1.73,3.41,1.66);
    for(int i=0;i<2;++i) {
        const double x=-2.53+i*3.87, y=-2.36, size=1.+.08*(level-1);
        cyl(x,y,.085,1.77,.57,0x898985,16,1.71);
        cyl(x,y,.655,1.71,1.91*size,0xc2c0b6,16,1.14);
        cyl(x,y,.655+1.91*size,1.14,2.24*size,0xc6c6bd,16,.97);
        cyl(x,y,.655+4.15*size,.97,1.31*size,0xc7c7be,16,1.18);
        cyl(x,y,.655+5.46*size,1.22,.18,Stone,16);
        cyl(x,y,.84+5.46*size,1.075,.03,0x4e5451,16);
    }
    for(int i=0;i<3;++i) {
        const double y=-2.67+i*2.44;
        box(3.75,y,.08,1.36,1.73,.92,0x657678);
        for(int j=0;j<3;++j) {
            cyl(3.75,y-.52+j*.52,.99,.115,.59,0x765b4b,6);
            cyl(3.75,y-.52+j*.52,1.58,.174,.094,0xbba389,6);
        }
    }
}

namespace waterworks {
constexpr Color Rail=0xc29a50, Zinc=0x939e9d, Steel=0x556466, Enamel=0x46676d;
constexpr Color Pipe=0x607e7d, Valve=0x914f39;
constexpr double Tau=6.283185307179586;

// One continuous shell per tank. A horizontal course running inwards makes
// a coping, and a descending course forms the inside face of the basin.
struct Drum {
    Geometry& g;
    double x,y;
    int segments;
    Vec at(double k,double radius,double z) const {
        const double angle=Tau*k/segments;
        return {x+radius*std::cos(angle),y+radius*std::sin(angle),z};
    }
    void course(double r0,double z0,double r1,double z1,Color col) const {
        for(int k=0;k<segments;++k)
            g.quad(at(k,r0,z0),at(k+1,r0,z0),at(k+1,r1,z1),at(k,r1,z1),col);
    }
    void seams(double radius,double lo,double hi,int spacing,Color col) const {
        for(int k=0;k<segments;k+=spacing)
            g.quad(at(k-.027,radius,lo),at(k+.027,radius,lo),at(k+.027,radius,hi),at(k-.027,radius,hi),col);
    }
};

// Short runs of round pipe in plan, including the end faces of flanges.
void spool(Geometry& g,Vec start,Vec finish,double radius,Color col) {
    const double dx=finish.x-start.x,dy=finish.y-start.y;
    const double scale=radius/std::hypot(dx,dy);
    const auto point=[&](Vec p,int k) {
        const double a=k*Tau/10,t=std::cos(a)*scale;
        return Vec{p.x-dy*t,p.y+dx*t,p.z+radius*std::sin(a)};
    };
    for(int k=0;k<10;++k) {
        const Vec a=point(start,k),b=point(start,k+1),c=point(finish,k+1),d=point(finish,k);
        g.quad(a,b,c,d,col);
        g.triangle(start,b,a,col);
        g.triangle(finish,d,c,col);
    }
}
} // namespace waterworks

void Lot::handwheel(double x,double y,double z) {
    using namespace waterworks;
    cyl(x,y,z,.083,.113,Enamel,8,.058);
    cyl(x,y,z+.11,.023,.133,Zinc,6);
    const Drum wheel{g,x,y,10};
    const double top=z+.247;
    for(int k=0;k<10;++k) g.beam(wheel.at(k,.127,top),wheel.at(k+1,.127,top),.021,Valve);
    for(int k=0;k<5;k+=2) g.beam(wheel.at(k,.122,top),wheel.at(k+5,.122,top),.016,Valve);
}

void Lot::clarifier(double cy,double angle,Color liquid) {
    using namespace waterworks;
    const Drum tank{g,-2.31,cy,40};
    tank.course(2.002,.076,1.997,.184,0x777970);
    tank.course(1.997,.184,1.943,.231,0x9e9d91);
    tank.course(1.943,.231,1.943,.802,0xaaa99f);
    tank.seams(1.948,.217,.792,2,0x797b74);
    tank.course(1.943,.802,1.987,.834,0x726f65);
    tank.course(1.987,.834,1.987,.918,0xbfbeb4);
    tank.course(1.987,.918,1.956,.954,0xd2d0c4);
    tank.course(1.956,.954,1.805,.954,0xc0bfb5);
    tank.course(1.805,.954,1.778,.918,0x92988b);
    tank.course(1.778,.918,1.778,.827,0x626c61);
    tank.course(1.778,.827,1.778,.77,0x344b45);
    // The wet line is below the coping. Keep a single upward-facing skin
    // for reflections, without a cylinder cap occupying the same plane.
    for(int k=0;k<tank.segments;++k) {
        g.triangle({tank.x,cy,.786},tank.at(k,1.778,.786),tank.at(k+1,1.778,.786),liquid);
        if(k%2==0) {
            g.quad(tank.at(k-.026,1.959,.957),tank.at(k+.026,1.959,.957),
                   tank.at(k+.026,1.804,.957),tank.at(k-.026,1.804,.957),0x83867f);
        }
    }
    // A scraper bridge with grated deck, toe boards and guard rails. Its
    // outboard stairs land directly on the shared concrete service path.
    const double c=std::cos(angle),s=std::sin(angle);
    const auto p=[&](double u,double v,double z) { return Vec{tank.x+u*c-v*s,cy+u*s+v*c,z}; };
    const auto deck=[&](double u,double v,double z,double length,double width,double depth,Color color) {
        const Vec q=p(u,v,z);
        box(q.x,q.y,z,length,width,depth,color,angle*360/Tau);
    };
    deck(.018,0,.973,3.941,.434,.073,Steel);
    for(int i=0;i<33;++i) {
        const double u=-1.913+i*.117;
        g.quad(p(u,-.199,1.049),p(u+.043,-.199,1.049),p(u+.043,.199,1.049),p(u,.199,1.049),Zinc);
    }
    for(int i=0;i<6;++i) deck(2.056+i*.164,0,.874-i*.131,.171,.444,.045,Zinc);
    for(int sign:{-1,1}) {
        const double v=sign*.21;
        deck(sign*1.881,0,.95,.122,.495,.044,Iron);
        deck(.019,v,.958,3.95,.031,.138,0x667375);
        for(int k=0;k<=6;++k) {
            const double u=-1.924+k*.646;
            g.beam(p(u,v,1.044),p(u,v,1.595),.027,Steel);
        }
        for(double h:{1.323,1.595}) g.beam(p(-1.932,v,h),p(1.966,v,h),.026,h>1.5?Rail:Zinc);
        g.beam(p(1.958,v,1.595),p(2.948,v,.752),.033,Rail);
        g.beam(p(1.954,v,.974),p(2.946,v,.148),.061,Steel);
        g.beam(p(2.894,v,.171),p(2.894,v,.791),.031,Steel);
    }
    for(double h:{1.323,1.595}) g.beam(p(-1.924,-.21,h),p(-1.924,.21,h),.026,h>1.5?Rail:Zinc);
    // Centre drive and motor fins, with a thrust bearing below the walkway.
    cyl(tank.x,cy,.751,.266,.216,0x626c69,16);
    cyl(tank.x,cy,.921,.289,.055,Iron,16);
    cyl(tank.x,cy,1.045,.188,.066,Zinc,12);
    cyl(tank.x,cy,1.111,.136,.17,Enamel,12);
    for(int k=0;k<4;++k) cyl(tank.x,cy,1.143+k*.034,.151,.012,Steel,12);
    cyl(tank.x,cy,1.28,.139,.066,0x76918f,12,.104);
    deck(1.67,-.182,1.193,.242,.138,.277,0xb1b4a9);
    deck(1.67,-.255,1.289,.175,.019,.103,Iron);
}

void Lot::waterTower() {
    using namespace waterworks;
    const double x=2.4,y=-1.83,h=4.35+level*.6;
    const Drum vessel{g,x,y,32};
    cyl(x,y,.076,1.492,.162,0x989990,24,1.443);
    cyl(x,y,.238,.163,h-.433,Pipe,12);
    cyl(x-.31,y,.238,.061,h-.434,Zinc,8);
    for(double z:{.351,h*.51,h-.375}) cyl(x,y,z,.202,.065,Steel,12);
    // Bracing works in both directions. The tie beams meet the gussets
    // halfway up each concrete leg, below the conical bottom of the tank.
    const auto leg=[&](int k,double z) {
        return Vec{x+(k%4<2?.77:-.77),y+(k%4==1 || k%4==2?.77:-.77),z};
    };
    for(int k=0;k<4;++k) {
        const Vec foot=leg(k,.238);
        box(foot.x,foot.y,.234,.428,.428,.249,Stone);
        box(foot.x,foot.y,.48,.373,.373,.051,Steel);
        cyl(foot.x,foot.y,.53,.139,h-.674,0xb4b5a9,10,.118);
        for(double z:{.586,h*.51,h-.238}) {
            box(foot.x,foot.y,z-.074,.314,.314,.148,Steel);
            g.beam(leg(k,z),leg(k+1,z),.096,0x73817f);
        }
        for(int j=0;j<2;++j) {
            const double lo=j?h*.51:.586,hi=j?h-.238:h*.51;
            g.beam(leg(k,lo),leg(k+1,hi),.056,Steel);
            g.beam(leg(k+1,lo),leg(k,hi),.056,Steel);
        }
    }
    cyl(x,y,h-.268,1.187,.115,Steel,32);
    vessel.course(1.158,h-.154,1.736,h+.626,0x849897);
    vessel.course(1.736,h+.626,1.785,h+.796,0x9aa9a5);
    vessel.course(1.785,h+.796,1.785,h+1.23,0xc5cac1);
    vessel.course(1.785,h+1.23,1.785,h+1.618,0x54777d);
    vessel.course(1.785,h+1.618,1.785,h+2.282,0xd0d1c7);
    vessel.course(1.785,h+2.282,1.806,h+2.388,0x929c95);
    vessel.seams(1.791,h+.781,h+2.326,2,0x7f8d87);
    for(double z:{h+.802,h+1.207,h+1.619,h+2.26})
        vessel.course(1.8,z,1.8,z+.029,0x87938d);

    // An inspection gallery supported by radial brackets. At the ladder
    // the rail stops short on both sides, leaving a clear landing.
    vessel.course(1.546,h+.466,2.106,h+.466,Steel);
    vessel.course(2.106,h+.466,2.106,h+.552,Enamel);
    vessel.course(2.106,h+.552,1.631,h+.552,Zinc);
    for(int k=0;k<32;k+=2) {
        g.beam(vessel.at(k,1.284,h+.008),vessel.at(k,2.02,h+.477),.052,Steel);
        if(k) g.beam(vessel.at(k,2.071,h+.546),vessel.at(k,2.071,h+1.082),.034,Steel);
        const double a=k?k:.543,b=k==30?31.457:k+2.;
        for(double z:{h+.81,h+1.08}) g.beam(vessel.at(a,2.071,z),vessel.at(b,2.071,z),.03,z>h+1?Rail:Zinc);
    }
    box(x+2.15,y,.076,.386,.627,.148,Stone);
    for(int s:{-1,1}) {
        box(x+2.146,y+s*.173,.224,.041,.041,h+.883,Steel);
        g.beam({x+2.146,y+s*.173,h+1.079},vessel.at(s*.543,2.071,h+1.079),.036,Rail);
    }
    const int rungs=int((h+.331)/.178);
    for(int k=1;k<=rungs;++k) box(x+2.155,y,.219+(h+.306)*k/rungs,.031,.353,.029,Zinc);
    for(double z:{.581,h*.51}) {
        for(int s:{-1,1}) g.beam({x+.77,y+s*.77,z},{x+2.14,y+s*.173,z},.044,Steel);
    }
    // Folded sheet roof and raised screened breather.
    vessel.course(1.805,h+2.358,1.863,h+2.394,Steel);
    vessel.course(1.863,h+2.394,1.863,h+2.452,Enamel);
    vessel.course(1.863,h+2.452,.237,h+3.063,0x657f80);
    for(int k=0;k<32;k+=2)
        g.beam(vessel.at(k,1.84,h+2.465),vessel.at(k,.23,h+3.073),.029,0x899c99);
    cyl(x,y,h+3.059,.242,.173,Iron,16);
    cyl(x,y,h+3.223,.324,.085,Zinc,16,.194);
    cyl(x,y,h+3.307,.195,.047,Steel,16);
}

void Lot::pumpHouse() {
    using namespace waterworks;
    constexpr double x=2.62,y=2.31,w=3.53,d=2.59;
    box(x,y,.075,3.692,2.765,.184,0x93958c);
    box(x,y,.257,w,d,1.813,Masonry|0xa79c88);
    box(x,y,.239,w+.074,d+.074,.092,0xafafa3);
    box(x,y,1.957,w+.096,d+.118,.113,Zinc);
    roof(x,y,2.1,3.82,2.83,.66,0x587073,0,0xb6b7ac,false,false);
    for(int s:{-1,1}) {
        for(int k=-4;k<=4;++k)
            g.beam({x+k*.413,y+s*1.414,2.115},{x+k*.413,y,2.772},.031,0x7e9190);
        drain(x+s*1.683,y+s*1.353,2.131,s*.075);
    }
    cyl(x+.992,y-.31,2.467,.112,.601,Steel,10);
    cyl(x+.992,y-.31,3.059,.17,.089,Zinc,10,.061);
    const auto entry=side(x,y,w,d,0);
    entry.block(0,.189,1.578,1.515,.108,Iron,.043);
    for(int s:{-1,1}) {
        entry.block(s*.371,.218,.709,1.443,.055,Enamel,.099);
        entry.rect(s*.371,1.007,.478,.446,Glass,.129);
        entry.rect(s*.371,1.007,.478,.446,GlazingTag|0x436573,.134);
        entry.block(s*.096,.755,.032,.184,.042,Zinc,.154);
        entry.block(s*.371,.37,.472,.088,.039,Steel,.127);
        entry.block(s*1.172,.667,.409,.567,.161,0xc0c3b8,.093);
        entry.rect(s*1.172,.965,.269,.126,Iron,.178);
        entry.block(s*1.172,.162,.048,.529,.058,Steel,.078);
        g.beam(entry.pt(s*.752,1.469,.092),entry.pt(s*.752,1.737,.433),.042,Steel);
    }
    entry.block(0,1.733,1.936,.063,.511,Steel,.211);
    entry.block(0,1.693,.467,.037,.083,CeilingLight,.267);
    box(x,3.851,.079,1.949,.395,.139,Stone);
    // Deep ventilation louvres on the river elevation and high wired-glass
    // lights on the gable ends of the pump room.
    for(int dir:{1,2,3}) {
        const auto f=side(x,y,w,d,dir);
        if(dir==2) {
            for(int s:{-1,1}) {
                const double u=s*.865;
                f.block(u,.768,1.113,.887,.118,0x6b7471,.042);
                f.rect(u,.812,1.003,.795,0x323e3f,.106);
                for(int k=0;k<7;++k) f.block(u,.852+k*.107,1.017,.046,.076,Zinc,.129);
                f.block(u,.716,1.198,.076,.192,0xbab9ad,.071);
            }
            f.block(0,.316,.069,1.635,.073,Pipe,.059);
        } else {
            f.block(0,1.162,1.827,.545,.088,Steel,.038);
            for(int j=-1;j<=1;++j) {
                f.rect(j*.579,1.209,.537,.454,0x29393f,.086);
                f.rect(j*.579,1.209,.537,.454,GlazingTag|0x546d74,.096);
            }
            f.block(0,1.107,1.946,.071,.179,Stone,.061);
            f.block(0,2.157,.648,.233,.083,Steel,.152);
            for(int j=0;j<3;++j) f.rect(0,2.188+j*.068,.557,.029,Zinc,.197);
        }
    }
}

void Lot::water() {
    using namespace waterworks;
    ground(lawn());
    box(0,0,.076,1.76,8.09,.065,0x9d9f93);
    for(int k=-3;k<=3;++k) box(0,k*1.128,.141,1.757,.023,.006,0x6f756c);
    clarifier(-2.38,-.287,0x385e60);
    clarifier(1.78,.213,0x416a69);
    waterTower();
    pumpHouse();
    // Exposed flanged supply main on masonry saddles along the river. The
    // return drops inside the clarifier, well below the visible waterline.
    constexpr double rear=-4.563,axis=.496;
    spool(g,{-2.31,rear,axis},{2.4,rear,axis},.1,Pipe);
    spool(g,{2.4,rear,axis},{2.4,-1.83,axis},.1,Pipe);
    for(double x:{-1.96,-.868,.275,1.46,2.37}) {
        box(x,rear,.077,.272,.332,.307,Stone);
        box(x,rear,.379,.221,.298,.047,Steel);
        spool(g,{x-.124,rear,axis},{x-.073,rear,axis},.129,Steel);
    }
    for(double x:{-2.31,2.4}) g.sphere({x,rear,axis},{.115,.115,.115},Pipe,10);
    cyl(-2.31,rear,axis,.095,.652,Pipe,10);
    cyl(-2.31,rear,.854,.128,.051,Steel,10);
    spool(g,{-2.31,rear,1.143},{-2.31,-3.943,1.143},.095,Pipe);
    for(double y:{rear,-3.943}) g.sphere({-2.31,y,1.143},{.106,.106,.106},Pipe,10);
    cyl(-2.31,-3.943,.748,.095,.393,Pipe,10);
    for(double x:{-1.467,.928}) {
        spool(g,{x-.148,rear,axis},{x+.148,rear,axis},.132,Enamel);
        for(int s:{-1,1}) spool(g,{x+s*.102,rear,axis},{x+s*.155,rear,axis},.156,Zinc);
        handwheel(x,rear,.602);
    }
    // A second isolation valve and riser against the far basin.
    spool(g,{-2.31,3.612,.447},{-2.31,3.946,.447},.093,Pipe);
    cyl(-2.31,3.946,.105,.096,.41,Pipe,10);
    cyl(-2.31,3.946,.407,.131,.074,Steel,10);
    handwheel(-2.31,3.946,.514);
    box(-2.31,3.946,.076,.472,.274,.134,Stone);
}

void Lot::services(bool clinic,bool lab) {
    ground(lawn());
    const Color plaster=clinic?0xd2d5ce:(lab?0xa9bbbf:(Masonry|0xbda78c));
    const Color detail=clinic?0x456e74:(lab?0x416577:0x844c3c);
    const int floors=(lab?3:2)+level-1;
    const double h=floors*1.78,top=h+.24;
    box(0,-1.52,.085,8.29,4.45,.18,Stone);
    box(0,-1.52,.24,8.1,4.29,h,plaster);
    panes(0,-1.52,.24,8.1,4.29,floors,1.78,8,lab?Style::Office:Style::Apartment);
    for(int i=1;i<floors;++i) box(0,-1.52,.14+i*1.78,8.24,4.41,.17,detail);
    for(int s:{-1,1}) {
        drain(s*3.916,-3.724,top,-.112);
        box(s*4.011,-1.52,.234,.159,4.417,h,detail);
        if(clinic) {
            box(s*2.619,.688,.16,.156,.211,h+.06,0xbdc4bf);
            planter(s*2.849,1.173,.084,1.891,.667,5);
            for(double x:{1.46,2.112}) {
                cyl(s*x,3.65,.09,.063,.591,Iron,8);
                cyl(s*x,3.65,.533,.066,.076,0xd1b15d,8);
            }
        }
    }
    if(clinic || lab) {
        terrace(0,-1.52,top,8.1,4.29);
        hvac(-2.44,-2.37,top+.17,1.65);
        hvac(-2.44,-1.29,top+.17,1.65);
        if(lab) {
            cyl(1.81,-1.69,top+.16,1.23,1.05,0x748991,16);
            g.sphere({1.81,-1.69,top+1.15},{1.23,1.23,1.19},White,12);
            box(1.81,-1.69,top+1.22,.21,2.3,1.06,0x496777);
            cyl(-.34,-2.87,top+.16,.055,3.38,Slate,6,.032);
            for(int i=0;i<4;++i) {
                box(-2.53+i*1.63,2.81,.08,1.52,1.83,.39,Stone);
                box(-2.53+i*1.63,2.81,.47,1.4,1.75,.073,0x355974);
                box(-2.53+i*1.63,2.81,.54,.04,1.76,.028,Concrete);
            }
        } else {
            box(1.76,-1.73,top+.167,2.65,2.78,.29,White);
            box(1.76,-1.73,top+.462,2.12,.67,.045,Red);
            box(1.76,-1.73,top+.463,.67,2.12,.046,Red);
            box(0,1.12,.15,2.26,1.37,h+.39,0xd6dbd5);
            box(0,1.12,h+.533,2.418,1.51,.127,detail);
            box(0,1.821,top-1.55,1.45,.067,.44,Red);
            box(0,1.821,top-2.045,.44,.07,1.43,Red);
            box(0,2.09,1.73,3.08,1.65,.19,detail);
            box(0,2.09,1.92,3.15,1.72,.063,0x859394);
            box(0,2.677,1.706,1.41,.095,.036,CeilingLight);
            for(int s:{-1,1}) {
                cyl(s*1.27,2.61,.14,.071,1.59,White,8);
                box(s*.774,1.866,.151,.066,.073,1.493,detail);
                box(s*.352,1.879,.83,.637,.023,.052,0x98afb1);
                box(s*.102,1.887,.668,.037,.046,.334,0xa3ada9);
            }
        }
    } else {
        roof(0,-1.52,top,8.53,4.65,1.21,detail,1.64);
        for(int s:{-1,1}) {
            box(s*3.23,1.32,.11,1.65,2.65,2.76,plaster);
            roof(s*3.23,1.32,2.88,1.97,2.96,.76,detail,.52,plaster,true);
            box(s*3.23,2.66,.79,1.16,.058,1.24,Glass);
        }
        box(0,2.4,.08,4.26,2.64,.042,0xc08a5b);
        for(int s:{-1,1}) {
            box(s*1.9,2.4,.128,.044,2.29,.013,White);
            box(0,2.4+s*1.12,.128,3.83,.045,.013,White);
        }
        box(0,2.4,.13,.045,2.29,.014,White);
        flagPole(SchoolMast);
    }
    const double front=clinic?1.81:.64;
    box(0,front,.14,1.45,.095,1.47,Glass);
    box(0,front+.051,.14,.064,.045,1.48,White);
    if(clinic) box(0,2.93,.079,3.56,2.26,.064,Concrete);
    for(int s:{-1,1}) tree(s*3.94,3.27,range(2.39,3.91),!clinic);
}

void Lot::base(bool air) {
    ground(air?0x929797:0x989b74);
    constexpr Color Olive=0x6e7957;
    if(air) {
        // Hangar, marked apron, inset landing pad and control tower.
        box(-1.25,-2.37,.078,6.39,4.15,2.67,0x8a968d);
        roof(-1.25,-2.37,2.8,6.65,4.39,1.24,0x616e6d,0,0x8a968d,true);
        box(-1.25,-.263,.11,5.87,.082,2.37,0x384449);
        for(int i=0;i<6;++i) box(-3.68+i*.97,-.208,.115,.93,.043,2.3,0x758182);
        for(int s:{-1,1}) box(-1.25+s*2.86,1.85,.08,.12,3.99,.036,0xe3ba4c);
        cyl(-1.25,1.91,.079,1.97,.036,0xf3d169,24);
        cyl(-1.25,1.91,.117,1.79,.028,0x5f686d,24);
        for(int s:{-1,1}) box(-1.25+s*.59,1.91,.146,.27,2.08,.023,White);
        box(-1.25,1.91,.147,1.25,.28,.024,White);
        box(3.38,-1.98,.08,1.45,1.54,3.67+level*.5,Concrete);
        const double z=3.75+level*.5;
        box(3.38,-1.98,z,2.29,2.26,.27,Stone);
        box(3.38,-1.98,z+.27,2.16,2.12,1.05,Glass);
        box(3.38,-1.98,z+1.32,2.42,2.35,.24,White);
        cyl(3.38,-1.98,z+1.56,.06,1.61,Iron,6);
        box(3.38,-1.98,z+3.17,1.65,.22,.44,0xc6d1cc,26);
        for(int k=0;k<3;++k) box(3.26,.61+1.1*k,.083,2.13,.114,.027,White);
    } else {
        for(int k=0;k<2;++k) {
            const double y=-3.19+k*3.24;
            box(-.94,y,.08,6.53,2.44,1.96,0xa3a284);
            roof(-.94,y,2.08,6.86,2.76,.74,Olive,.75);
            panes(-.94,y,.1,6.53,2.44,1,1.77,6);
            box(-.94,y+1.27,.11,.86,.082,1.45,0x4b573f);
        }
        box(-.97,2.75,.078,6.1,2.26,.038,0xb5a98a);
        for(int j=0;j<3;++j) for(int i=0;i<6;++i)
            box(-3.18+i*.85,2.09+j*.6,.118,.29,.11,.025,Cream);
        box(3.51,-2.96,.08,1.64,2.12,2.84+level*.5,Olive);
        const double z=2.92+level*.5;
        box(3.51,-2.96,z,1.88,2.21,.92,Glass);
        roof(3.51,-2.96,z+.98,2.23,2.53,.69,Olive,.8);
        flagPole(BarracksMast);
    }
    for(int s:{-1,1}) {
        box(s*4.78,-.36,.08,.1,8.87,.76,0x777a6d);
        for(int i=0;i<5;++i) box(s*4.78,-4.65+i*2.15,.08,.18,.18,1.1,0x62695d);
    }
}

} // namespace architecture

void AddBuilding(Geometry& geometry,const std::string& type,int level,int seed) {
    architecture::Lot lot{geometry,std::clamp(level,1,3),static_cast<std::uint32_t>(seed)};
    if(type=="house") lot.house();
    else if(type=="shop") lot.shop();
    else if(type=="hall") lot.hall();
    else if(type=="factory" || type=="arsenal") lot.industry(type=="arsenal");
    else if(type=="farm") lot.farm();
    else if(type=="power") lot.power();
    else if(type=="water") lot.water();
    else if(type=="park") lot.park();
    else if(type=="clinic" || type=="school" || type=="lab") lot.services(type=="clinic",type=="lab");
    else if(type=="barracks" || type=="airbase") lot.base(type=="airbase");
}
} // namespace TMQ

