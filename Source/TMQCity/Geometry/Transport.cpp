#include "Transport.h"
#include "Geometry.h"
#include "../Model/CitySim.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

namespace TMQ
{
namespace transport
{
constexpr int DX[] = {1, 0, -1, 0};
constexpr int DY[] = {0, 1, 0, -1};
constexpr double HalfWidth = 2.52, WalkWidth = 1.19, Lane = 1.21;
constexpr double Paving = 0.145, Marking = RoadHeight + 0.004;
constexpr double Outside = HalfWidth+WalkWidth;
constexpr Color Asphalt = 0x484e52, Kerb = RoadKerbTag|0xb4b3a9, Walk = RoadStoneTag|0xa6a69e;
constexpr Color Paint = 0xdedfd3, Stripe = 0xd3c796, Steel = 0x576365;
constexpr Color Joint = RoadStoneTag|0x747772, Gutter = RoadKerbTag|0x666b68;
constexpr Color Concrete[] = {0x08aaa9a1,0x08a7a89f,0x08adaca3,0x08a4a69f,0x08a9a9a1,0x08a7a69d};
constexpr Color EdgeStone[] = {0x18b6b7b0,0x18b0b1ac,0x18acaba2,0x18aeaea5,0x18afaea6};
constexpr double HalfPi=1.57079632679489661923;
constexpr int MaxCars = 80;

unsigned Hash(int x, int y, unsigned salt = 0)
{
    std::uint32_t v = std::uint32_t(x) * 0x165667b1u ^ std::uint32_t(y) * 0x85ebca77u ^ (salt+13u) * 0xc2b2ae3du;
    v = (v ^ (v >> 16)) * 0x7feb352du;
    v = (v ^ (v >> 15)) * 0x846ca68bu;
    return v ^ (v >> 16);
}

bool IsRoad(const std::string& type) { return type == "road" || type == "bridge"; }

// Local U runs down the road, V points toward the right-hand verge.
struct Frame
{
    Geometry& g;
    double x, y;
    int d;

    Vec point(double u, double v, double h) const
    {
        return {x + DX[d]*u - DY[d]*v, y + DY[d]*u + DX[d]*v, h};
    }
    void box(double u, double v, double h, double l, double w, double height, Color color) const
    {
        g.box(point(u,v,h), DX[d] ? Vec{l,w,height} : Vec{w,l,height}, color);
    }
    void flat(double u, double v, double l, double w, Color color, double height = Marking) const
    {
        g.quad(point(u-l/2,v-w/2,height), point(u+l/2,v-w/2,height),
               point(u+l/2,v+w/2,height), point(u-l/2,v+w/2,height), color);
    }
    Color axisAsphalt() const {return Asphalt|(DX[d]?RoadAxisXTag:RoadAxisYTag);}
    // A common cross-section is swept around the corner and along each arm.
    // Profile changes at dropped kerbs are built into the mesh, not decals.
    struct Section
    {
        Vec channel,foot,nose,crest,back,slab,edge,skirt;
    };
    Section profile(double u,double v,double du,double dv,double drop) const
    {
        const double high=Paving+.006-.068*drop;
        const double low=high-(.014-.011*drop);
        const auto p=[&](double offset,double z){return point(u+du*offset,v+dv*offset,z);};
        return {p(-.157,RoadHeight+.0015),p(0,RoadHeight+.0015),p(0,low),
                p(.016,high),p(.141,high),p(.151,Paving-.060*drop),
                p(WalkWidth,Paving),p(WalkWidth,.012)};
    }
    void join(const Section& a,const Section& b,Color slab,Color kerb,bool reverse=false) const
    {
        const auto band=[&](Vec p,Vec q,Vec r,Vec s,Color color){
            if(reverse)g.quad(p,s,r,q,color);else g.quad(p,q,r,s,color);
        };
        band(a.channel,b.channel,b.foot,a.foot,Gutter);
        band(a.foot,b.foot,b.nose,a.nose,kerb);
        band(a.nose,b.nose,b.crest,a.crest,kerb);
        band(a.crest,b.crest,b.back,a.back,kerb);
        band(a.back,b.back,b.slab,a.slab,0x18777973);
        band(a.slab,b.slab,b.edge,a.edge,slab);
        band(a.edge,b.edge,b.skirt,a.skirt,0x088f9288);
    }
    void tactile(bool flip) const
    {
        const auto p=[&](double u,double v,double elevation){
            const double level=Paving-.06*(WalkWidth-v)/(WalkWidth-.151)+elevation;
            return flip?point(HalfWidth+v,u,level):point(u,HalfWidth+v,level);
        };
        const auto face=[&](Vec a,Vec b,Vec c,Vec e,Color color){
            if(flip)g.quad(a,e,c,b,color);else g.quad(a,b,c,e,color);
        };
        for(int i=0;i<3;++i)
        {
            const double u=3.77+i*.236;
            face(p(u,.194,.003),p(u+.23,.194,.003),p(u+.23,.45,.003),p(u,.45,.003),0xb9a069);
            for(int xIndex=0;xIndex<3;++xIndex)for(int yIndex=0;yIndex<3;++yIndex)
            {
                const double x0=u+.04+xIndex*.074,y0=.236+yIndex*.084;
                face(p(x0-.016,y0-.016,.008),p(x0+.016,y0-.016,.008),
                     p(x0+.016,y0+.016,.008),p(x0-.016,y0+.016,.008),0xd2bb85);
            }
        }
    }
    void strip(double start,double end,bool flip,bool cross=false) const
    {
        const auto slice=[&](double u,double drop){
            return flip?profile(HalfWidth,u,1,0,drop):profile(u,HalfWidth,0,1,drop);
        };
        const auto run=[&](double a,double b,double from,double to){
            if(b-a<.001)return;
            const int count=std::max(1,int(std::round((b-a)/.89)));
            const double spacing=(b-a)/count;
            for(int i=0;i<count;++i)
            {
                const double low=a+i*spacing, high=low+spacing;
                const auto at=[&](double u){return slice(u,from+(to-from)*(u-a)/(b-a));};
                const Section p=at(low),q=at(high-.013),r=at(high);
                const unsigned seed=Hash(int(std::round(p.edge.x*8)),int(std::round(p.edge.y*8)),7+d);
                join(p,q,Concrete[seed%6],EdgeStone[(seed>>8)%5],flip);
                // Separating stone and mortar in the same surface avoids
                // overlapping planes along a long, grazing camera view.
                join(q,r,Joint,0x187d8079,flip);
            }
        };
        if(!cross){run(start,end,0,0);return;}
        if(start<Outside){
            run(start,3.39,0,0);
            run(3.39,Outside,0,1);
        }
        run(Outside,4.52,1,1);
        run(4.52,4.88,1,0);
        run(4.88,end,0,0);
        tactile(flip);
    }
    void corner(bool a,bool b,bool crossingA,bool crossingB) const
    {
        if(a&&b)
        {
            strip(Outside,5,false,crossingA);
            strip(Outside,5,true,crossingB);
            constexpr int steps=8;
            const auto arc=[&](int i){
                const double t=HalfPi*i/steps,u=std::cos(t),v=std::sin(t);
                const double drop=(i==0&&crossingB)||(i==steps&&crossingA)?1.:
                    ((i==1&&crossingB)||(i==steps-1&&crossingA)?.25:0.);
                return profile(Outside-WalkWidth*u,Outside-WalkWidth*v,u,v,drop);
            };
            for(int i=0;i<steps;++i)
            {
                const auto p=arc(i),q=arc(i+1);
                // The radial strips converge on the common paving apex.
                // Fill the inner fillet in asphalt and finish the slab as a fan.
                const auto asphaltPoint=[&](Vec v){v.z=RoadHeight;return v;};
                g.triangle(point(HalfWidth,HalfWidth,RoadHeight),asphaltPoint(q.foot),asphaltPoint(p.foot),Asphalt);
                g.quad(p.channel,q.channel,q.foot,p.foot,Gutter);
                g.quad(p.foot,q.foot,q.nose,p.nose,EdgeStone[i%5]);
                g.quad(p.nose,q.nose,q.crest,p.crest,EdgeStone[i%5]);
                g.quad(p.crest,q.crest,q.back,p.back,EdgeStone[i%5]);
                g.quad(p.back,q.back,q.slab,p.slab,0x18757973);
                g.triangle(p.slab,q.slab,point(Outside,Outside,Paving),Concrete[(i/2)%6]);
            }
        }
        else if(a||b)strip(0,5,b,a?crossingA:crossingB);
        else
        {
            strip(0,HalfWidth,false);
            strip(0,HalfWidth,true);
            box(HalfWidth+WalkWidth*.5,HalfWidth+WalkWidth*.5,Paving*.5,WalkWidth,WalkWidth,Paving,Walk);
        }
    }
    void arm(bool crossroads,bool bend,bool crossing,bool terminal=false) const
    {
        flat((5+HalfWidth)*.5,0,5-HalfWidth,HalfWidth*2,axisAsphalt(),RoadHeight);
        if(!crossroads&&!bend)
        {
            if(!terminal)flat(1.25,0,1.22,.076,Stripe);
            flat(3.75,0,1.22,.076,Stripe);
        }
        else if(!crossing)flat(4.38,0,.90,.076,Stripe);
        if(crossing)
        {
            for(int i=-4;i<=4;++i)flat(4.115,i*.488,.824,.241,Paint);
            flat(4.781,-1.197,.132,2.134,Paint);
        }
        for(int side : {-1,1})
        {
            if(crossroads||bend)flat(4.357,side*(HalfWidth-.251),1.286,.063,0xbbc1b9);
            else if(terminal)flat(3.12,side*(HalfWidth-.251),3.76,.063,0xbbc1b9);
            else flat(2.5,side*(HalfWidth-.251),5,.063,0xbbc1b9);
        }
    }
    void turnGuide() const
    {
        // A dashed centreline follows the actual quarter-circle turn.
        constexpr double r=3.65;
        const auto at=[&](double angle,double offset){
            return point(r-(r+offset)*std::cos(angle),r-(r+offset)*std::sin(angle),Marking);
        };
        for(int i=0;i<2;++i)
            for(int j=0;j<4;++j)
            {
                const double a=.279+i*.699+j*.080,b=a+.080;
                g.quad(at(a,.038),at(b,.038),at(b,-.038),at(a,-.038),Stripe);
            }
    }
    void drain(double along) const
    {
        const double offset=HalfWidth-.096;
        // A cast frame, recessed throat and crowned ribs catch grazing light.
        // Keep the grate clear of the painted edge and the lowered kerb.
        flat(along,offset,.492,.188,0x303633,RoadHeight+.0025);
        flat(along,offset,.478,.176,0x6b6b60,RoadHeight+.0035);
        flat(along,offset,.416,.139,0x212627,RoadHeight+.0045);
        for(int k=-3;k<=3;++k)
        {
            const double u=along+k*.054;
            const auto rib=[&](double x0,double z0,double x1,double z1,Color tint){
                g.quad(point(u+x0,offset-.071,RoadHeight+z0),point(u+x1,offset-.071,RoadHeight+z1),
                       point(u+x1,offset+.071,RoadHeight+z1),point(u+x0,offset+.071,RoadHeight+z0),tint);
            };
            rib(-.012,.0045,-.007,.008,0x77776c);
            rib(-.007,.008,.007,.008,0x595e59);
            rib(.007,.008,.012,.0045,0x414640);
        }
        flat(along,offset,.421,.011,0x585951,RoadHeight+.0085);
        for(int s : {-1,1})for(int t : {-1,1})
            flat(along+s*.222,offset+t*.057,.012,.012,0x373c37,RoadHeight+.005);
    }
    void utilityCover(unsigned seed) const
    {
        // Inset cast-iron cover. Every layer is within 7 mm of the road.
        const double u=(int(seed%121)-60)*.029,v=(seed&128)?.98:-.98;
        const double angle=.019*(seed%331);
        const auto radial=[&](double r,double a,double h){
            return point(u+r*std::cos(a+angle),v+r*std::sin(a+angle),RoadHeight+h);
        };
        constexpr double radii[]={.246,.222,.21,.199,.188};
        constexpr Color band[]={0x343534,0x726b60,0x262925,0x77776f};
        for(int i=0;i<32;++i)
        {
            const double a=HalfPi*i/8.,b=HalfPi*(i+1)/8.;
            for(int j=0;j<4;++j)
            {
                const double dz=j?.0035:.001;
                g.quad(radial(radii[j],a,dz),radial(radii[j],b,dz),
                       radial(radii[j+1],b,.0035),radial(radii[j+1],a,.0035),band[j]);
            }
            g.triangle(point(u,v,RoadHeight+.004),radial(.188,a,.0035),radial(.188,b,.0035),0x494c48);
            for(int ring=1;ring<=3;++ring)
            {
                if(i%2==0&&ring==1)continue;
                const double r=.047*ring,t=a+ring*.32;
                g.quad(radial(r,t,.005),radial(r+.018,t+.074,.006),
                       radial(r+.018,t+.159,.006),radial(r,t+.085,.005),0x78756c);
            }
        }
        for(int sign:{-1,1})flat(u+sign*.149,v,.031,.013,0x292d2c,RoadHeight+.0065);
    }
    void vergeLeaves(unsigned seed,double start) const
    {
        // Small clusters collect beside the gutter, outside the wheel paths.
        constexpr Color autumn[]={0x8c6535,0x876c38,0xa59153,0x634932,0x766c32,0x8a7e40};
        for(int i=0;i<int(5+seed%7);++i)
        {
            const unsigned h=Hash(i,int(seed&0xffff),23);
            const double a=(h%628)*.01,k=.016+((h>>11)%151)*.0001;
            const double u=start+((h>>7)%129)*.01,v=2.474-((h>>15)%217)*.001;
            const auto p=[&](double along,double across,double height){
                return point(u+k*(along*std::cos(a)-across*std::sin(a)),
                             v+k*(along*std::sin(a)+across*std::cos(a)),RoadHeight+height);
            };
            const Vec stem=p(-1,0,.004),tip=p(1.22,0,.009),rib=p(0,0,.012);
            const Color c=autumn[h%6];
            g.quad(stem,p(-.04,-.53,.004),tip,rib,c);
            g.quad(stem,rib,tip,p(.18,.60,.005),c-0x0a0805);
        }
    }
    void cornerApron() const
    {
        // Join the two pavement backs to the adjacent building apron.
        // The inner corner is level with the ramp, the far edge meets the lot.
        const Vec a=point(Outside,Outside,Paving),b=point(5.,Outside,Paving);
        const Vec c=point(5.,5.,.11),e=point(Outside,5.,Paving);
        g.triangle(a,b,c,Walk);g.triangle(a,c,e,Walk);
        g.quad(b,point(5.,Outside,.016),point(5.,5.,.016),c,Joint);
        g.quad(c,point(5.,5.,.016),point(Outside,5.,.016),e,Joint);
    }
    void shoreRail(double u,double width) const
    {
        box(u,0,.087,.195,width,.163,Kerb);
        box(u,0,.759,.062,width,.066,0x566867);
        box(u,0,.327,.039,width,.044,Steel);
        const int bays=std::max(2,int(width/.96));
        for(int i=0;i<=bays;++i)
        {
            const double v=width*(double(i)/bays-.5);
            box(u,v,.439,.056,.055,.649,0x526461);
            if(i<bays)
                for(int j=1;j<=3;++j)box(u,v+j*width/(4*bays),.524,.021,.022,.435,Steel);
        }
    }
    void barrier(double u) const
    {
        for(int side : {-1,1})
        {
            box(u,side*1.45,.365,.113,.117,.61,Steel);
            box(u,side*1.45,.106,.352,.274,.086,Kerb);
        }
        box(u,0,.537,.125,4.27,.239,0xd8d4be);
        for(int k=-5;k<=5;++k)
        {
            const double v=k*.372;
            const auto p=[&](double a,double h){return point(u-.065,a,h);};
            g.quad(p(v-.129,.429),p(v-.012,.646),p(v+.145,.646),p(v+.004,.429),0xa3402d);
        }
    }
    void turnaround(bool isolated,bool water) const
    {
        const int segments=isolated?32:16;
        const auto arc=[&](int i){
            const double a=HalfPi*(2.*i/16.-1.),u=std::cos(a),v=std::sin(a);
            return profile(u*HalfWidth,v*HalfWidth,u,v,0);
        };
        for(int i=0;i<segments;++i)
        {
            const Section p=arc(i),q=arc(i+1);
            const auto asphaltPoint=[&](Vec v){v.z=RoadHeight;return v;};
            g.triangle(point(0,0,RoadHeight),asphaltPoint(p.foot),asphaltPoint(q.foot),Asphalt);
            join(p,q,Concrete[(i/2)%6],EdgeStone[i%5],true);
        }
        if(!isolated){
            const Frame inbound{g,x,y,(d+2)%4};
            inbound.flat(HalfWidth*.5,0,HalfWidth,2*HalfWidth,inbound.axisAsphalt(),RoadHeight);
            inbound.arm(false,false,false,true);
            inbound.strip(0,5,false);
            const Frame mirror{g,x,y,(d+1)%4};
            mirror.strip(0,5,true);
        }
        for(int sign : {-1,1}){
            const double u=2.56,v=sign*1.08;
            g.cylinder(point(u,v,.358),.066,.433,0x424d4f,8,.057);
            g.cylinder(point(u,v,.493),.068,.064,0xd9cba3,8);
        }
        if(water)shoreRail(4.11,7.44);
    }
    void hedge(double v,double length,unsigned seed,bool flowers) const
    {
        constexpr double u=4.34;
        constexpr Color leaves[]={0xacc696,0xbbcb99,0xc3dbb7,0xa7bf9f,0xc6d9a3};
        constexpr Color blooms[]={0xc97759,0xe7ce8f,0xd7aaa8,0xe7dfc5,0x965e87};
        const double h=flowers?.29:.435;
        const Color bloom=blooms[seed%5];
        box(u,v,.144,.686,length,.091,0x8e8774);
        box(u,v,.192,.612,length-.067,.027,0x594635);
        // Branches follow each plant's root so there is room to see beneath the
        // outer leaves. Avoid a solid cuboid in the centre of the hedge.
        const int count=int(37.*length);
        for(int i=0;i<count;++i)
        {
            const unsigned bits=Hash(i,int(seed&65535),61);
            const double a=2.39996323*i+double(bits&255)*.003;
            const double k=double((bits>>8)&255)/255.;
            const double along=v+((i+.5)/count-.5)*(length-.21);
            const double du=std::cos(a),dv=std::sin(a);
            const Vec root=point(u+.080*du,along,.203+h*k*.144);
            const Vec tip=point(u+du*(.204+.11*k),along+dv*.16,.207+h*(.52+k*.72));
            const Vec width{-DY[d]*du*.142-DX[d]*dv*.142,DX[d]*du*.142-DY[d]*dv*.142,0.};
            g.sprigs.push_back({root,tip,width,leaves[(bits>>16)%5]});
            if(i%5==0)g.beam(point(u,along,.192),point(u+.14*du,along+dv*.089,.209+h*.71),.011,0x51432e);
            if(flowers && i%7==0)
            {
                const Vec center=point(u+du*.161,along,.21+h*(.75+k*.37));
                g.beam(root,center,.008,0x52652e);
                for(int j=0;j<5;++j)
                {
                    const double q=j*1.2566370614,t=q+1.2566370614;
                    const auto petal=[&](double phi,double r,double rise){
                        return Vec{center.x+r*std::cos(phi),center.y+r*std::sin(phi),center.z+rise};
                    };
                    g.quad(center,petal(q,.029,.012),petal(q+.628,.045,.018),
                           petal(t,.029,.012),bloom);
                }
            }
        }
    }
    void hydrant(double v) const
    {
        constexpr Color red=0xa23f2b;
        constexpr double u=4.08;
        g.cylinder(point(u,v,.153),.131,.095,0x565e59,7);
        g.cylinder(point(u,v,.319),.091,.307,red,8);
        g.cylinder(point(u,v,.476),.108,.051,0xcfa54f,8);
        g.cylinder(point(u,v,.537),.096,.078,red,8,.049);
        g.cylinder(point(u,v,.593),.034,.041,Steel,6);
        for(int side : {-1,1})
        {
            box(u,v+side*.097,.36,.089,.067,.087,red);
            box(u,v+side*.141,.36,.103,.042,.106,0x484f4b);
        }
    }
    void sign(double v) const
    {
        constexpr double u=4.201;
        g.cylinder(point(u,v,.908),.03,1.607,0x687675,6);
        box(u,v,1.59,.041,.642,.194,0xd5d6c6);
        box(u-.026,v,1.59,.022,.614,.166,0x35605e);
        // Roadside wayfinding blade with a small white arrow.
        box(u-.042,v-.007,1.59,.018,.351,.026,Paint);
        for(int side : {-1,1})
            g.beam(point(u-.04,v+.113,1.59+side*.05),point(u-.04,v+.184,1.59),.022,Paint);
    }
    void bicycle(double u,double v,int direction,Color frame) const
    {
        constexpr Color rubber=0x292e30,alloy=0xa4aba8;
        const auto at=[&](double s,double h){return point(u,v+direction*s,.132+h);};
        for(double axle : {-.293,.293})
        {
            const auto rim=[&](int index,double r){
                const double a=index*.523598775598;
                return at(axle+r*std::cos(a),.182+r*std::sin(a));
            };
            for(int j=0;j<12;++j)
            {
                const auto a=rim(j,.183),b=rim(j+1,.183),c=rim(j+1,.158),e=rim(j,.158);
                g.quad(a,b,c,e,rubber);g.quad(e,c,b,a,rubber);
                if(j<3)g.beam(rim(j*2,.161),rim(j*2+6,.161),.005,alloy);
            }
        }
        const Vec rear=at(-.293,.182), crank=at(-.032,.138), seat=at(-.105,.397);
        const Vec fork=at(.176,.393), front=at(.293,.182);
        g.beam(rear,crank,.022,frame);g.beam(crank,seat,.025,frame);
        g.beam(seat,rear,.018,frame);g.beam(seat,fork,.023,frame);
        g.beam(crank,fork,.026,frame);g.beam(front,fork,.022,alloy);
        g.beam(seat,at(-.126,.492),.018,alloy);g.beam(fork,at(.161,.514),.019,alloy);
        box(u,v-direction*.126,.621,.067,.132,.031,rubber);
        box(u,v+direction*.161,.646,.293,.02,.021,Steel);
    }
    void cycleStand(double v) const
    {
        for(int side : {-1,1})box(4.347,v+side*.22,.333,.038,.037,.421,Steel);
        box(4.347,v,.549,.038,.475,.043,Steel);
        bicycle(4.134,v-.12,1,0x287273);
        bicycle(4.572,v+.11,-1,0xa94e32);
    }
    // The last metre of verge connects each occupied frontage to the public
    // footpath. Shops and civic buildings open onto a wider paved forecourt.
    void frontage(const std::string& type,unsigned seed) const
    {
        if(type=="river"){shoreRail(4.58,7.30);return;}
        if(type.empty() || IsRoad(type))return;
        const bool plaza=type=="shop"||type=="hall"||type=="school"||type=="clinic"||type=="lab";
        const bool service=type=="factory"||type=="farm"||type=="barracks"||type=="water"||type=="power"||type=="arsenal"||type=="airbase";
        const int slabs=plaza?7:service?3:1;
        const double depth=5-HalfWidth-WalkWidth,center=5-depth*.5;
        // Meet the building's 11 cm apron and the kerb with a gentle grade.
        // The 6 cm overrun seals the inset lot edge without covering the kerb.
        const double edge=HalfWidth+WalkWidth, outer=5.061;
        const auto slope=[&](double left,double right,double drop,Color color){
            g.quad(point(edge,left,Paving-drop),point(outer,left,.111-drop),
                   point(outer,right,.111-drop),point(edge,right,Paving-drop),color);
        };
        slope(-slabs*.5,slabs*.5,.009,Joint);
        for(int i=0;i<slabs;++i)
            slope(i-slabs*.5+.01,i+1.-slabs*.5-.01,0,Concrete[(seed+i)%6]);
        const int side=(seed%2)?1:-1;
        for(int s : {-1,1})
        {
            const double left=slabs*.5, right=5.;
            const double lawnWidth=right-left;
            const double mid=s*(left+right)*.5;
            if(plaza)
            {
                slope(s<0?-right:left,s<0?-left:right,0.,Concrete[(seed+(s<0?3:5))%6]);
                continue;
            }
            box(center,mid,.060,depth,lawnWidth,.108,seed%2?0x778d50:0x71874b);
            // Fan the blades out from the same roots so the verge reads as
            // loose tussocks rather than isolated triangles on the pavement.
            for(int i=0;i<63;++i)
            {
                const unsigned h=Hash(i,s,seed);
                const double pos=s*(right-.11-((h>>8)%107)*.012);
                const double across=3.81+((h>>17)%100)*.0107;
                const double hi=.039+.082*((h>>24)%101)*.01;
                constexpr Color tips[]={0x77834a,0x889454,0x626f40,0x9b9d59};
                for(int k=0;k<4;++k)
                {
                    const double a=.01*(h%628)+2.39996*k;
                    const double du=std::cos(a),dv=std::sin(a),rise=hi*(1.-.125*k);
                    const double w=.0047+.001*(k%2);
                    g.triangle(point(across+dv*w,pos-du*w,.113),point(across-dv*w,pos+du*w,.113),
                        point(across+du*.052,pos+dv*.052,.113+rise),tips[(k+(h&3))%4]);
                }
            }
            const double margin=s*left;
            const Vec a=point(edge,margin,.099),b=point(outer,margin,.099);
            const Vec c=point(outer,margin,.111),e=point(edge,margin,Paving);
            if(s>0)g.quad(a,e,c,b,0x18a3a49c);
            else g.quad(a,b,c,e,0x18a3a49c);
        }
        if(!plaza)
        {
            if(!service)
            {
                hedge(-side*2.06,2.34,seed,(seed>>3)%3==0);
                if(type=="park" || seed%11==0)
                {
                    box(4.36,side*2.13,.109,1.1,1.65,.044,0x089c9f95);
                    cycleStand(side*2.13);
                }
                else if((seed>>2)%5==1)hydrant(side*1.79);
                else if((seed>>2)%5==3)sign(side*2.49);
                else if(seed%3)hedge(side*2.19,1.91,seed>>4,true);
            }
            else if(seed%3==1)hydrant(side*2.72);
            return;
        }
        const double v=side*2.29;
        // Pairs of steel legs, hardwood seat and back rail facing the street.
        for(int leg : {-1,1})box(4.37,v+leg*.48,.253,.33,.066,.247,Steel);
        for(int slat : {-1,0,1})box(4.37+slat*.113,v,.396,.102,1.33,.047,0x865d3e);
        box(4.53,v,.55,.053,1.33,.204,0x795438);
        box(4.49,v,.676,.089,1.35,.047,0x9d7751);
        if(type=="school"||type=="hall"||(type=="shop"&&seed%5==2))cycleStand(-v);
        else
        {
            g.cylinder(point(4.38,-v,.35),.167,.44,0x475754,8);
            g.cylinder(point(4.38,-v,.58),.187,.048,0x707b76,8);
            g.cylinder(point(4.38,-v,.609),.113,.02,0x222d2b,8);
        }
        if(type=="school" || type=="clinic" || (type=="shop" && seed%3==0))
        {
            // A cantilevered transit shelter and route marker.
            for(int post : {-1,1})
                box(4.71,v+post*.818,.989,.061,.066,1.71,Steel);
            box(4.66,v,1.19,.063,1.66,.78,0x687f80);
            box(4.61,v,1.21,.04,.59,.57,0xc1c1ac);
            for(int line : {-1,0,1})box(4.582,v,1.22+line*.12,.023,.394,.04,0x597374);
            box(4.23,v,1.89,1.24,2.07,.093,0x425655);
            box(4.23,v,1.951,1.14,1.97,.045,0x899898);
            box(3.6,v,1.853,.038,2.04,.116,0x386e79);
        }
    }
    void streetPlate(double u,double v) const
    {
        // Name the cross street by its world centreline, so the opposite
        // approaches agree. Enamel, aluminium return, bolts and raised type.
        const int road=int(std::round((DX[d]?x:y)*.1));
        const int index=((road%3)+3)%3+(DX[d]?3:0);
        constexpr const char* names[]={"VINH AN","HA NOI","HAI AN","LE LOI","PHO HUE","AN VIEN"};
        const std::string label=names[index];
        constexpr Color ivory=0xeff5e9;
        const double z=2.373,center=v+.157;
        box(u+.061,center,z,.056,1.01,.289,0xa7b0ae);
        box(u+.092,center,z,.012,.985,.267,ivory);
        box(u+.101,center,z,.01,.962,.244,0x174c80);
        for(int s:{-1,1})box(u+.111,center+s*.448,z,.009,.017,.019,0xcad3d3);
        for(std::size_t j=0;j<label.size();++j)
        {
            const double left=(double(j)-.5*(label.size()-1))*.117-.042;
            auto mark=[&](double a,double b,double c,double e)
            {
                const double dx=(c-a)*.014,dz=(e-b)*.015,k=.0072/std::hypot(dx,dz);
                const auto p=[&](double t,double side)
                {
                    return point(u+.111,center-left-a*.014-t*dx-side*dz*k,z-.075+b*.015+t*dz-side*dx*k);
                };
                g.quad(p(-.5*k,-1),p(-.5*k,1),p(1.+.5*k,1),p(1.+.5*k,-1),ivory);
            };
            auto path=[&](const char* line)
            {
                for(auto q=line;q[2];q+=2)mark(q[0]-'0',q[1]-'0',q[2]-'0',q[3]-'0');
            };
            switch(label[j])
            {
                case 'A':path("003860");path("1353");break;
                case 'E':path("68080060");path("0454");break;
                case 'H':path("0008");path("0464");path("6068");break;
                case 'I':path("3038");break;
                case 'L':path("080060");break;
                case 'N':path("00086068");break;
                case 'O':path("011050616758180701");break;
                case 'P':path("00084867654404");break;
                case 'U':path("080110506168");break;
                case 'V':path("083068");break;
                default:break;
            }
            if(index==0&&j==1){mark(1,9.6,2.4,10.4);mark(2.4,10.4,4,9.5);mark(4,9.5,5,10.4);}
            if(index==1&&j==1)mark(1.7,10.4,3.5,9.4);
            if(index==2&&j==1){mark(2,10.4,3.8,10.5);mark(3.8,10.5,3.,9.2);}
            if((index==1&&j==4)||(index==3&&j==1)||(index==4&&(j==2||j==6))||(index==5&&j==5))
            {mark(1.5,9.4,3,10.6);mark(3,10.6,4.5,9.4);}
            if((index==1||index==3)&&j==4)mark(3,-1.,3,-1.9);
            if(index==3&&j==4){mark(5.3,7.7,7.,8.3);mark(7.,8.3,7.,9.5);}
            if(index==4&&j==2){mark(3.5,11.8,5.,12.5);}
            if(index==4&&j==6)mark(3.9,11.3,5.2,12.4);
        }
    }
    void lamp(int side, bool junction, bool signal) const
    {
        const double u = junction ? 3.38 : 2.29, v = side * 3.44;
        g.cylinder(point(u,v,1.354),.049,2.444,0x556165,12,.026);
        g.cylinder(point(u,v,.27),.075,.275,Steel,12,.057);
        g.cylinder(point(u,v,.41),.061,.036,0x7a8481,12,.05);
        g.cylinder(point(u,v,2.51),.037,.107,Steel,10,.031);
        // Curved, tapering outreach arm and shallow die-cast LED housing.
        const auto neck=[&](int i){
            const double t=i*.2;
            return point(u,v-side*(.738*t*t),2.55+.357*t*(2.-t));
        };
        for(int i=0;i<5;++i)g.beam(neck(i),neck(i+1),.041-i*.002,Steel);
        const auto lens=[&](double radius,double h,int j){
            const double a=j*HalfPi/4.;
            return point(u+.105*radius*std::cos(a),v-side*.838+.232*radius*std::sin(a),h);
        };
        for(int j=0;j<16;++j)
        {
            g.triangle(point(u,v-side*.838,2.947),lens(1.,2.907,j),lens(1.,2.907,j+1),0x858e8d);
            g.quad(lens(1.,2.907,j),lens(.94,2.867,j),lens(.94,2.867,j+1),lens(1.,2.907,j+1),Steel);
            g.quad(lens(.94,2.867,j),lens(.79,2.861,j),lens(.79,2.861,j+1),lens(.94,2.867,j+1),0x323a3a);
            g.triangle(point(u,v-side*.838,2.855),lens(.79,2.861,j+1),lens(.79,2.861,j),0xd6d5c9);
        }
        if (signal)
        {
            streetPlate(u,v);
            // The signal faces incoming drivers. Lenses are round and hooded
            // with one illuminated head per approach, clear of the ramp.
            constexpr Color housing=0x263033;
            const double col=v-side*.176;
            box(u,col,1.91,.134,.219,.569,housing);
            for(double h : {1.694,2.113})box(u,v-side*.071,h,.074,.16,.042,Steel);
            const Color tag=DX[d]?SignalXTag:SignalYTag;
            const Color lights[] = {tag|SignalRed,tag|SignalAmber,tag|SignalGreen};
            for (int i=0; i<3; ++i)
            {
                const double h=2.082-i*.172;
                const auto rim=[&](double depth,int j,double r){
                    const double a=j*HalfPi*.5;
                    return point(u+depth,col+std::cos(a)*r,h+std::sin(a)*r);
                };
                for(int j=0;j<8;++j)
                {
                    g.triangle(point(u+.082,col,h),rim(.073,j,.059),rim(.073,j+1,.059),lights[i]);
                    if(j<4)
                        g.quad(rim(.067,j,.073),rim(.067,j+1,.073),rim(.16,j+1,.073),rim(.16,j,.073),housing);
                }
            }
        }
    }
};

// A pair of tied arches share the deck girders. Each crossing only creates
// this structure from its first tile, even when built one segment at a time.
void Arch(const Frame& f, int tiles)
{
    constexpr Color paint = 0xb64c35, tie = 0x914030, bolt = 0xd5d3c5;
    const double length = 10.0*tiles - 1.4;
    const double height = std::min(10.5, length*.17);
    const int divisions = std::min(48,tiles*5);
    const auto point = [&](int i, int side, double offset = 0.0) {
        const double t = double(i)/divisions;
        return f.point(-4.3+length*t,side*3.42,.42+height*4*t*(1-t)+offset);
    };
    for (int side : {-1,1})
    {
        for (int i=0; i<divisions; ++i)
        {
            f.g.beam(point(i,side),point(i+1,side),.315,paint);
            f.g.beam(point(i,side,-.37),point(i+1,side,-.37),.131,tie);
            if (i > 0)
            {
                const double u = -4.3+length*i/divisions;
                f.g.beam(f.point(u,side*3.42,.22),point(i,side),.064,bolt);
                f.g.beam(point(i,side,-.37),point(i+1,side),.079,paint);
            }
        }
        for (double u : {-4.3, length-4.3}) f.box(u,side*3.42,.29,1.1,.66,.47,0xaea99e);
    }
    for (int i=3; i<divisions-2; i+=3)
    {
        if (point(i,1).z > 3.8) f.g.beam(point(i,-1),point(i,1),.18,paint);
    }
}

void Deck(Geometry& g, int x, int y, const std::function<std::string(int,int)>& lookup, bool arms[4])
{
    const bool alongX = arms[0] || arms[2];
    const bool alongY = arms[1] || arms[3];
    if (alongX && alongY)
    {
        g.box({x*10.,y*10.,-.17},{10,10,.4},0xb0b2ab);
        g.cylinder({x*10.,y*10.,-1.12},.77,1.8,0x919589,10);
        return;
    }
    const int d = alongY ? 1 : 0;
    arms[d] = arms[d+2] = true;
    Frame f{g,x*10.,y*10.,d};
    const auto segment = [&](int offset) {
        return lookup(x+DX[d]*offset,y+DY[d]*offset) == "bridge";
    };
    f.box(0,0,-.132,10,7.55,.344,0xb6b7af);
    for (int side : {-1,1})
    {
        f.box(0,side*3.42,-.27,10,.33,.28,0x717d80);
        f.box(0,side*3.65,.56,10,.074,.08,0xbfc5bd);
        f.box(0,side*3.65,.36,10,.047,.04,0x899394);
        for (int i=0; i<7; ++i) f.box(-5+(i+.5)*10/7,side*3.65,.335,.066,.067,.5,Steel);
    }
    if (segment(1))
    {
        f.box(5,0,-.42,.67,6.73,.36,0xb4b3a8);
        for (int side : {-1,1}) f.box(5,side*2.31,-1.25,.68,1.04,1.76,0x979d9d);
    }
    if (!segment(-1))
    {
        int span = 1;
        while (span < 96 && segment(span)) ++span;
        if (span >= 4) Arch(f,span);
    }
}

// Horizontal loops have coincident vertices at all adjacent seams. Body
// panels and windscreens use the same topology as the smoothed coachwork.
constexpr int CoachSteps=4, Quarter=CoachSteps+1, Loop=Quarter*4;
using Contour=std::array<Vec,Loop>;

Contour CoachLine(double rear, double nose, double width, double radius, double z)
{
    Contour line{};
    for(int arc=0;arc<4;++arc)
    {
        const double x=(arc==0||arc==3)?rear+radius:nose-radius;
        const double y=arc<2?-width+radius:width-radius;
        for(int i=0;i<Quarter;++i)
        {
            const double angle=1.5707963267948966*(arc+2+double(i)/CoachSteps);
            line[arc*Quarter+i]={x+radius*std::cos(angle),y+radius*std::sin(angle),z};
        }
    }
    return line;
}

Vec Between(Vec a, Vec b, double t)
{
    if(t==0.)return a;
    if(t==1.)return b;
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}

void Skin(Geometry& g, const Contour& lower, const Contour& upper, Color tint)
{
    for(int i=0;i<Loop;++i)
    {
        const int j=(i+1)%Loop;
        g.quad(lower[i],lower[j],upper[j],upper[i],tint);
    }
}

void Cap(Geometry& g, const Contour& rim, double crown, Color tint)
{
    const Vec center{(rim[0].x+rim[2*Quarter-1].x)*.5,0,crown};
    for(int i=0;i<Loop;++i)g.triangle(rim[i],rim[(i+1)%Loop],center,tint);
}

void Wheel(Geometry& body,VehicleWheels& wheels,double side,Color alloy,Color flare,int spokes)
{
    Geometry& g=wheels.axle;
    const double r=wheels.radius;
    constexpr Color tyre=0x191d20, rubber=0x252a2c,lip=0xadb6b9;
    constexpr int segments=20;
    const double sign=side>0?1.:-1.;
    const auto radial=[&](double angle,double radius,double depth) {
        return Vec{radius*std::sin(angle),side+sign*depth,radius*std::cos(angle)};
    };
    // The hub, recessed brake disc and rolled lip sit at different depths.
    // Keep the recess outside the body shell, including on the tall bus.
    for(int i=0;i<segments;++i)
    {
        const double a=4*HalfPi*((side>0?i:i+1)%segments)/segments;
        const double b=4*HalfPi*((side>0?i+1:i)%segments)/segments;
        const auto band=[&](double from,double y0,double to,double y1,Color tint){
            g.quad(radial(a,from,y0),radial(b,from,y0),radial(b,to,y1),radial(a,to,y1),tint);
        };
        band(r,-.115,r,.002,tyre);
        band(r,.002,.967*r,.012,tyre);
        band(.967*r,.012,.878*r,.019,rubber);
        band(.878*r,.019,.676*r,.017,rubber);
        band(.676*r,.017,.641*r,.014,tyre);
        band(.641*r,.014,.581*r,.019,lip);
        band(.581*r,.019,.543*r,.004,0x454d52);
        band(.543*r,.004,.462*r,.004,0x262b30);
        band(.462*r,.004,.17*r,.005,0x565a5b);
        band(.17*r,.005,.15*r,.022,alloy);
        g.triangle(radial(a,.15*r,.022),radial(b,.15*r,.022),radial(0,0,.024),lip);
        if(i>=6 && i<14)continue;
        // Only the stationary arch liners and flares belong to the body.
        for(double x : {-wheels.offset,wheels.offset})
        {
            const auto arch=[&](double angle,double radius,double depth){
                Vec p=radial(angle,radius,depth);
                p.x+=x;p.z+=r;
                return p;
            };
            const Vec lipA=arch(a,r+.015,.022),lipB=arch(b,r+.015,.022);
            body.quad(arch(a,r,.002),lipA,lipB,arch(b,r,.002),0x23292f);
            body.quad(lipA,arch(a,r+.038,-.005),arch(b,r+.038,-.005),lipB,flare);
        }
    }
    for(int k=0;k<spokes;++k)
    {
        const double angle=4*HalfPi*k/spokes,span=HalfPi/spokes;
        const auto spoke=[&](double turn,double radius,double depth){
            return radial(angle+sign*turn*span,radius*r,depth);
        };
        const Vec a=spoke(-.39,.597,.018),b=spoke(.22,.597,.018);
        const Vec c=spoke(.85,.148,.019),d=spoke(-.65,.148,.019);
        g.quad(a,b,c,d,alloy);
        g.quad(b,spoke(.38,.579,.009),spoke(1.,.163,.009),c,0x56616a);
        g.quad(spoke(-.33,.241,.020),spoke(.33,.241,.020),
               spoke(.42,.184,.020),spoke(-.42,.184,.020),0x343940);
    }
}

void Glazing(Geometry& g,const Contour& sill,const Contour& rail,int windows,Color paint,bool panelVan)
{
    constexpr Color seal=0x171e23, glass=0x253b49, windscreen=0x314e60;
    const bool bus=windows>3;
    for(int i=0;i<Loop;++i)
    {
        const int j=(i+1)%Loop;
        const bool flank=i==Quarter-1||i==3*Quarter-1;
        if((i+1)%Quarter!=0)
        {
            g.quad(sill[i],sill[j],rail[j],rail[i],paint);
            continue;
        }
        // Give the laminated glass a compound curve, preserving its boundary
        // against each pillar. Use one tint per pane so reflections stay smooth.
        const auto panelPoint=[&](double u,double v) {
            Vec p=Between(Between(sill[i],sill[j],u),Between(rail[i],rail[j],u),v);
            const double bow=16*u*(1-u)*v*(1-v);
            if(flank)p.y+=(i==Quarter-1?-1.:1.)*bow*(bus?.003:.017);
            else p.x+=(i==2*Quarter-1?1.:-1.)*bow*(bus?.021:.028);
            return p;
        };
        if(i==2*Quarter-1)
        {
            // Blades follow the camber of the windscreen, including the
            // short, steep screen of the city bus.
            const auto blade=[&](double u,double v){
                Vec p=panelPoint(u,v);
                p.x+=.005;p.z+=.004;
                return p;
            };
            for(double start : {.045,.493})
            {
                g.beam(blade(start+.374,.039),blade(start+.208,.139),.009,seal);
                g.beam(blade(start,.174),blade(start+.208,.139),.011,seal);
                g.beam(blade(start+.208,.139),blade(start+.408,.112),.011,seal);
            }
        }
        const int panes=flank?windows:1;
        for(int n=0;n<panes;++n)
        {
            const double u=double(n)/panes,v=double(n+1)/panes;
            const double pillar=(n==0?0.:bus?.056:.073)/panes;
            const bool cargo=panelVan&&flank&&(i==Quarter-1?n<panes-1:n>0);
            const int across=flank?(bus||cargo?1:2):6;
            const auto strip=[&](double start,double finish,double bottom,double top,Color tint){
                g.quad(panelPoint(start,bottom),panelPoint(finish,bottom),
                       panelPoint(finish,top),panelPoint(start,top),tint);
            };
            if(n>0)
            {
                for(const auto& band : {std::pair{0.,.06},{.06,.51},{.51,.95},{.95,1.}})
                    strip(u,u+pillar,band.first,band.second,seal);
            }
            for(int k=0;k<across;++k)
            {
                const double a=u+pillar+(v-u-pillar)*k/across;
                const double b=u+pillar+(v-u-pillar)*(k+1)/across;
                const Color surface=cargo?paint:flank?glass:windscreen;
                strip(a,b,0.,.06,cargo?paint:seal);
                strip(a,b,.06,.51,surface);
                strip(a,b,.51,.95,surface);
                strip(a,b,.95,1.,cargo?paint:seal);
            }
        }
    }
}

// The front and tail use several materials, including clear glass, brushed
// brightwork, contrasting lens surrounds and narrow running lights.
void Fascia(Geometry& g,double w,double shoulder,bool tall,bool bus,Color trim,
            const Contour& bumper,const Contour& waist,const Contour& crown,const Contour& hips,bool vertical)
{
    constexpr Color chrome=0xadb6b9, headlight=0xfff4d9, brake=0xd42f29;
    const double lampZ=shoulder-(tall?.133:.117);
    const auto surface=[&](int index,double z){
        const Vec a=bumper[index],b=waist[index],c=crown[index],d=hips[index];
        if(z<=b.z)return Between(a,b,(z-a.z)/(b.z-a.z));
        if(z<=c.z)return Between(b,c,(z-b.z)/(c.z-b.z));
        return Between(c,d,(z-c.z)/(d.z-c.z));
    };
    const auto at=[&](int front,double y,double z,double offset){
        const double x=surface(front>0?2*Quarter:0,z).x;
        return Vec{x+front*offset,front*y,z};
    };
    const auto endPanel=[&](int front,double y0,double y1,double z0,double z1,Color tint,double offset){
        g.quad(at(front,y0,z0,offset),at(front,y1,z0,offset),
               at(front,y1,z1,offset),at(front,y0,z1,offset),tint);
    };
    const double grille=w*(bus?.58:.44);
    const double low=bus?.246:.19;
    const double pinch=bus?1.:vertical?.92:.75;
    const auto grillePoint=[&](double across,double top,double offset){
        const double y=across*grille*(pinch+(1.-pinch)*top);
        return at(1,y,low+(lampZ+.036-low)*top,offset);
    };
    const auto grillePanel=[&](double left,double right,double bottom,double top,Color tint,double offset){
        const double crease=(waist[2*Quarter].z-low)/(lampZ+.036-low);
        const auto section=[&](double a,double b){
            g.quad(grillePoint(left,a,offset),grillePoint(right,a,offset),
                   grillePoint(right,b,offset),grillePoint(left,b,offset),tint);
        };
        if(crease>bottom+.001&&crease<top-.001){section(bottom,crease);section(crease,top);}
        else section(bottom,top);
    };
    grillePanel(-1.,1.,0.,1.,trim,.004);
    if(vertical&&!bus)
    {
        for(int i=-6;i<=6;++i)grillePanel(i*.143-.017,i*.143+.017,.053,.931,0x77848a,.009);
    }
    else
    {
        const int bars=bus?6:4;
        for(int i=0;i<bars;++i)
            grillePanel(-.956,.956,(i+.39)/bars,(i+.56)/bars,0x56616a,.009);
    }
    endPanel(1,-grille,grille,lampZ+.021,lampZ+.037,chrome,.006);
    endPanel(-1,-w*.54,w*.54,.16,.204,trim,.004);
    endPanel(-1,-w*.52,w*.52,lampZ+.004,lampZ+.019,chrome,.006);
    for(int front : {-1,1})
    {
        const double plateZ=front==1?low+.013:lampZ-.077;
        endPanel(front,-.123,.123,plateZ-.009,plateZ+.057,0x2e3539,.012);
        endPanel(front,-.11,.11,plateZ,plateZ+.047,0xe2e5d8,.014);
        for(int k=-3;k<=3;++k)
        {
            const double left=k*.024-.006;
            endPanel(front,left,left+.012,plateZ+.011,plateZ+.036,0x435163,.016);
        }
        endPanel(front,-.03,.03,lampZ+.017,lampZ+.055,chrome,.009);
        endPanel(front,-.019,.019,lampZ+.025,lampZ+.043,0x253744,.012);
    }
    for(double sign : {-1.,1.})
    {
        for(int front : {-1,1})
        {
            const bool ahead=front>0;
            const double z=lampZ+(ahead?0.:.018);
            const double inner=w*(bus?.62:ahead?.45:.35);
            const Color lens=ahead?headlight:brake;
            const Color body=ahead?0x273542:0x812128;
            const int edge=ahead?(sign>0?2*Quarter:2*Quarter-1):(sign>0?Loop-1:0);
            const int direction=sign*front>0?1:-1;
            const auto point=[&](int pos,double height,double lip) {
                if(pos==0)return at(front,front*sign*inner,z+height*.72,.004+lip);
                const double t=double(pos-1)/CoachSteps;
                Vec p=surface(edge+direction*(pos-1),z+height*(1.-.58*t*t)+.029*t);
                p.x+=front*(.004+lip)*std::cos(t*HalfPi);
                p.y+=sign*(.004+lip)*std::sin(t*HalfPi);
                return p;
            };
            const auto band=[&](double lo,double hi,double lip,Color tint) {
                for(int k=0;k<=CoachSteps;++k)
                {
                    const int a=sign*front>0?k:k+1,b=sign*front>0?k+1:k;
                    g.quad(point(a,lo,lip),point(b,lo,lip),point(b,hi,lip),point(a,hi,lip),tint);
                }
            };
            band(-.027,.002,0.,body);
            band(.002,.062,0.,body);
            band(-.018,-.011,.003,ahead?chrome:lens);
            band(.032,.05,.005,lens);
            if(ahead)
            {
                // Round projector and reflector bowl under the running strip.
                const double y=sign*(inner+.028);
                const auto pupil=[&](int j,double radius,double offset){
                    const double a=j*HalfPi*.5;
                    return at(1,y+radius*std::cos(a),z+.004+radius*std::sin(a),offset);
                };
                for(int j=0;j<8;++j)
                {
                    g.quad(pupil(j,.019,.008),pupil(j+1,.019,.008),
                           pupil(j+1,.013,.011),pupil(j,.013,.011),chrome);
                    g.triangle(pupil(j,.013,.011),pupil(j+1,.013,.011),pupil(0,0.,.014),lens);
                }
            }
            else band(.004,.018,.004,lens);
            if(!bus)
            {
                const double y=sign*(w-.214);
                endPanel(front,y-.034,y+.034,.194,.226,trim,.006);
                endPanel(front,y-.023,y+.023,.202,.212,ahead?0xd5dcd7:brake,.008);
            }
        }
    }
}
bool Bus(int seed) { return Hash(seed,1,8)%9 == 0; }
} // namespace transport

void AddRoad(Geometry& g, int x, int z, const std::function<std::string(int,int)>& lookup)
{
    using namespace transport;
    bool arms[4]={}, physical[4]={}, crossings[4]={};
    std::string neighbor[4];
    int degree=0, first=0;
    for(int d=0;d<4;++d)
    {
        neighbor[d]=lookup(x+DX[d],z+DY[d]);
        physical[d]=arms[d]=IsRoad(neighbor[d]);
        if(arms[d]){++degree;first=d;}
    }
    const bool bridge=lookup(x,z)=="bridge";
    const Frame tile{g,10.*x,10.*z,0};
    if(bridge)Deck(g,x,z,lookup,arms);
    else tile.flat(0,0,10,10,Hash(x,z)%2?0x79914e:0x74894e,.017);
    if(!bridge&&degree<=1)
    {
        const int end=(first+2)%4;
        const Frame cap{g,tile.x,tile.y,end};
        cap.turnaround(degree==0,neighbor[end]=="river");
        for(int d=0;d<4;++d)
        {
            if(physical[d]||(d==end&&neighbor[d]=="river"))continue;
            Frame{g,tile.x,tile.y,d}.frontage(neighbor[d],Hash(x,z,42+d));
        }
        return;
    }
    const bool junction=degree>=3;
    const bool bend=degree==2&&arms[0]!=arms[2];
    const bool allWay=!bridge&&degree==4;
    for(int d=0;d<4;++d)
    {
        if(!junction||bridge||neighbor[d]!="road")continue;
        // A cul-de-sac or a half-finished bridge is not a through approach.
        for(int j=0;j<4;++j)
            if(j!=(d+2)%4&&IsRoad(lookup(x+DX[d]+DX[j],z+DY[d]+DY[j])))crossings[d]=true;
    }
    const Color asphalt=junction||bend?Asphalt:(arms[0]||arms[2]?Asphalt|RoadAxisXTag:Asphalt|RoadAxisYTag);
    tile.flat(0,0,HalfWidth*2,HalfWidth*2,asphalt,RoadHeight);
    if(!bridge&&!bend&&((junction&&Hash(x,z,72)%3!=0)||(!junction&&Hash(x,z,81)%4==0)))
        Frame{g,tile.x,tile.y,arms[0]?0:1}.utilityCover(Hash(x,z,56));
    for(int d=0;d<4;++d)
    {
        const int next=(d+1)%4;
        const Frame arm{g,tile.x,tile.y,d};
        const unsigned seed=Hash(x,z,42+d);
        if(arms[d])
        {
            arm.arm(junction,bend,crossings[d]);
            if(bridge&&!physical[d])arm.barrier(4.65);
            if(!bridge&&seed%3==0)arm.drain(junction||bend?4.744:1.62);
            if(!bridge&&seed%4!=0)arm.vergeLeaves(seed,(junction||bend)?3.58:.32+(seed%300)*.01);
            if(allWay&&crossings[d])arm.lamp(-1,true,true);
            if(bend&&arms[next])arm.turnGuide();
        }
        else if(!bridge)arm.frontage(neighbor[d],seed);
        else if(junction||bend)arm.shoreRail(4.61,7.39);
        arm.corner(arms[d],arms[next],crossings[d],crossings[next]);
        if(!bridge&&arms[d]&&arms[next]&&lookup(x+DX[d]+DX[next],z+DY[d]+DY[next])!="river")
            arm.cornerApron();
    }
    if(!bridge&&!allWay&&(junction||Hash(x,z,26)%100<55))
    {
        int d=int(Hash(x,z,7)%4);
        while(!arms[d])d=(d+1)%4;
        const Frame post{g,tile.x,tile.y,d};
        post.lamp(Hash(x,z,1)%2?-1:1,junction,false);
    }
}

void AddVehicle(Geometry& g,int seed,VehicleWheels* wheels)
{
    using namespace transport;
    constexpr Color palette[]={0xeae9e2,0x9c302c,0x244b68,0xd5d7d8,0x39424c,0xc78936,
        0xebece6,0x8b979d,0x36655d,0xd6caba,0x435468,0xb14832,0x75869a,0xebe8dd,0x303337,0xc2c6c7};
    constexpr Color trim=0x242d34,chrome=0xadb6b9;
    const bool bus=Bus(seed);
    const unsigned shape=Hash(seed,2)%12;
    const bool van=!bus&&shape<2,suv=!bus&&shape>=2&&shape<5,hatch=!bus&&shape>=5&&shape<8;
    const bool tall=bus||van;
    const Color color=bus?0xe5e6dd:van?(shape==0?0xe7e7de:0x72919a):palette[Hash(seed,7)%16];
    const Color roof=bus?0xe0e4df:(suv||hatch)&&Hash(seed,12)%4==0?0x343d45:color;
    const double h=bus?1.84:van?1.075:suv?1.05:hatch?.896:1.057;
    const double w=bus?.527:van?.46:suv?.464:hatch?.426:.444;
    const double wheelRadius=bus?.213:van?.169:suv?.178:hatch?.149:.154;
    const double shoulder=bus?.611:van?.531:suv?.512:hatch?.474:.453;
    const double ceiling=bus?1.147:van?1.002:suv?.852:hatch?.797:.746;
    const double setback=bus?.105:van?.144:.183;
    const double trunk=bus?-h+.052:van?-h+.061:suv?-h+.096:hatch?-h+.084:-h+.234;
    const double glassFront=bus?h-.061:van?h-.183:suv?h-.368:hatch?h-.284:h-.411;
    const double roofRear=trunk+(bus?.043:van?.095:suv?.182:hatch?.209:.365);
    const double roofFront=glassFront-(bus?.064:van?.254:suv?.32:hatch?.322:.366);
    const double rise=bus?.014:van?.032:.072;
    const double beltWidth=w-(bus?.012:.036);
    const double roofWidth=beltWidth-rise;
    const Color alloy=Hash(seed,31)%4?0xb6bfc1:0x77848a;
    const double axle=h*(bus?.627:van?.648:suv?.639:hatch?.66:.625);
    const int spokes=bus||van?8:Hash(seed,79)%2?5:7;
    VehicleWheels fixed;
    VehicleWheels& parts=wheels?*wheels:fixed;
    parts.axle.faces.clear();
    parts.axle.sprigs.clear();
    parts.offset=axle;
    parts.radius=wheelRadius;
    const double radius=bus?.072:van?.084:.105;
    const auto base=CoachLine(-h+.056,h-.06,w-.042,setback,.106);
    const auto valance=CoachLine(-h+.013,h-.018,w-.024,setback,.153);
    const auto bumper=CoachLine(-h,h,w-.011,setback,tall?.201:.192);
    const auto waist=CoachLine(-h+.009,h-.007,w,setback,shoulder-(tall?.098:.113));
    auto crown=CoachLine(-h+.023,h-.041,w-.009,setback,shoulder-.028);
    auto hips=CoachLine(-h+.037,h-.073,w-.019,setback,shoulder+.002);
    for(auto& p:crown)p.z-=p.x>0?(tall?.012:.031):.002;
    for(auto& p:hips)p.z-=p.x>0?(tall?.018:.044):.006;
    Skin(g,base,valance,trim);
    Skin(g,valance,bumper,bus?0x205968:color);
    Skin(g,bumper,waist,color);
    Skin(g,waist,crown,color);
    Skin(g,crown,hips,color);

    // A double break in the shoulder and three-stage crown catch glancing
    // sunlight along the roof and bonnet. The rear roof of the sedan falls
    // sooner to meet the boot; vans retain a taller, longer cargo profile.
    const auto sill=CoachLine(trunk,glassFront,beltWidth,radius,shoulder+.013);
    const auto brow=CoachLine(roofRear,roofFront,roofWidth,radius,ceiling-.066);
    const auto gutter=CoachLine(roofRear+.039,roofFront-.033,roofWidth-.018,radius,ceiling-.036);
    const auto roofLine=CoachLine(roofRear+.097,roofFront-.088,roofWidth-.055,radius,ceiling-.009);
    const auto cap=CoachLine(roofRear+.155,roofFront-.15,roofWidth-.118,.071,ceiling+.005);
    auto hood=hips;
    for(int i=0;i<Loop;++i)
    {
        hood[i]=Between(hips[i],sill[i],.47);
        if(!tall)hood[i].z+=hood[i].x>0?.012:.009;
    }
    Skin(g,hips,hood,color);
    Skin(g,hood,sill,color);
    if(!bus)
    {
        // Two pressed ridges run from the headlamps to the windscreen.
        // Each station uses the bonnet's original vertices to avoid gaps.
        const auto press=[&](const Contour& line,double v,double lift){
            Vec p=Between(line[2*Quarter-1],line[2*Quarter],v);
            p.z+=lift;return p;
        };
        for(double edge : {.119,.881})
        {
            const auto crease=[&](const Contour& a,const Contour& b,double from,double to){
                const double inward=edge<.5?1.:-1.;
                const auto strip=[&](double x0,double z0,double x1,double z1,Color tint){
                    g.quad(press(a,from+x0,z0),press(a,from+x1,z1),
                           press(b,to+x1,z1),press(b,to+x0,z0),tint);
                };
                strip(-.026,.0003,0.,.007,color);
                strip(0.,.007,.026,.0003,color);
                const double v=-inward*.053;
                strip(v-.003,.001,v+.003,.001,0x42494e);
            };
            const double shift=edge<.5?.039:-.039;
            crease(hips,hood,edge,edge+shift);
            crease(hood,sill,edge+shift,edge+shift*2.);
        }
    }
    Glazing(g,sill,brow,bus?7:van||suv?3:2,bus?trim:color,van);
    Skin(g,brow,gutter,roof);
    Skin(g,gutter,roofLine,roof);
    Skin(g,roofLine,cap,roof);
    Cap(g,cap,ceiling+.012,roof);

    Fascia(g,w,shoulder,tall,bus,trim,bumper,waist,crown,hips,suv||(!tall&&Hash(seed,32)%3==0));
    for(double side : {-1.,1.})
    {
        const auto sidePanel=[&](double a,double b,double bottom,double top,double out,Color tint) {
            const double y=side*(w+out);
            if(side>0)g.quad({b,y,bottom},{a,y,bottom},{a,y,top},{b,y,top},tint);
            else g.quad({a,y,bottom},{b,y,bottom},{b,y,top},{a,y,top},tint);
        };
        Wheel(g,parts,side*w,alloy,suv?trim:color,spokes);
        const double mirrorX=glassFront-(tall?.109:.147);
        const double mirrorY=side*(w+.051);
        g.beam({mirrorX+.02,side*(w-.041),shoulder+.046},{mirrorX,mirrorY,shoulder+.079},.023,trim);
        g.sphere({mirrorX,mirrorY,shoulder+.084},{.043,.061,.035},bus?trim:color,8);
        g.quad({mirrorX-.039,mirrorY+.041,shoulder+.064},{mirrorX-.039,mirrorY-.041,shoulder+.064},
            {mirrorX-.039,mirrorY-.041,shoulder+.1},{mirrorX-.039,mirrorY+.041,shoulder+.1},0x486679);
        if(bus)
        {
            // A jade and vermilion municipal livery, folding doors, side
            // marker lamps and engine cooling slats break up the long flank.
            sidePanel(-h+.109,h-.109,.406,.504,.001,0x20616a);
            sidePanel(-h+.109,h-.109,.516,.54,.002,0xc26b45);
            for(int k=0;k<6;++k)sidePanel(-1.64,-1.421,.218+k*.027,.233+k*.027,.002,0x4a575a);
            for(double x : {-1.56,-.76,.77,1.58})
                sidePanel(x-.031,x+.031,.212,.23,.003,0xf2b945);
            if(side>0)
            {
                for(double x : {-.365,1.515})
                {
                    sidePanel(x-.181,x+.181,.175,shoulder+.013,.004,trim);
                    for(double pane : {-1.,1.})
                    {
                        const double cx=x+pane*.085;
                        sidePanel(cx-.066,cx+.066,.25,shoulder+.016,.007,0x253b49);
                    }
                    sidePanel(x-.149,x+.149,.181,.195,.008,0xf0bd55);
                }
            }
        }
        else
        {
            const double span=axle-wheelRadius-.038;
            const int left=side>0?3*Quarter:Quarter-1,right=side>0?3*Quarter-1:Quarter;
            // Sample the actual door surface at every body crease. A straight
            // vertical decal would float above the rolled waist and sill.
            const auto flank=[&](const Contour& line,double x){
                Vec p=Between(line[left],line[right],(x-line[left].x)/(line[right].x-line[left].x));
                p.y+=side*.002;
                return p;
            };
            const auto face=[&](Vec a,Vec b,Vec c,Vec d,Color tint){
                if(side>0)g.quad(a,d,c,b,tint);else g.quad(a,b,c,d,tint);
            };
            const auto seam=[&](Vec a,Vec b){
                Vec c=b,d=a;
                c.x+=.0045;d.x+=.0045;
                face(a,d,c,b,0x30383c);
            };
            const double front=std::min(span+.089,glassFront-radius);
            const double rear=std::max(-span-.087,trunk+radius);
            const double pillar=trunk+radius+(glassFront-trunk-2*radius)*(suv||van?.68:.518);
            for(double x : {rear,pillar,front})
            {
                const double lower=std::clamp(x,-span+.012,span-.012);
                const Vec a=flank(bumper,lower),b=flank(waist,lower*.67+x*.33);
                const Vec c=flank(crown,x),d=flank(hips,x);
                seam(a,b);seam(b,c);seam(c,d);
                if(x==front)continue;
                const double handle=x+.084;
                Vec p=Between(flank(waist,handle),flank(crown,handle),.46);
                g.box(p,{.093,.009,.024},0x363d40);
                p.y+=side*.006;p.z+=.005;
                g.box(p,{.084,.012,.012},suv?chrome:color);
            }
            const auto rocker=[&](double x,double rise){
                return Between(flank(valance,x),flank(bumper,x),rise);
            };
            face(rocker(-span,.05),rocker(span,.05),rocker(span,.85),rocker(-span,.85),suv?trim:0x485159);
            face(rocker(-span,.85),rocker(span,.85),rocker(span,1.),rocker(-span,1.),chrome);
            if(!van)
            {
                const auto bright=[&](double x,double v){
                    return Between(flank(hood,x),flank(sill,x),v);
                };
                face(bright(trunk+radius,.58),bright(glassFront-radius,.58),
                     bright(glassFront-radius,1.),bright(trunk+radius,1.),alloy);
            }
            if(van)
            {
                sidePanel(-.84,.17,.401,.422,.004,0x5a6872);
                sidePanel(-.79,.116,.447,.463,.003,0x8b9aa0);
            }
        }
        if(suv)
            g.box({(roofRear+roofFront)*.5,side*(roofWidth-.055),ceiling+.014},
                  {roofFront-roofRear-.14,.028,.029},0x465158);
    }
    if(bus)
    {
        const auto fanBase=CoachLine(-.91,.093,.333,.061,ceiling-.002);
        const auto fanTop=CoachLine(-.879,.062,.313,.073,ceiling+.081);
        Skin(g,fanBase,fanTop,0xbec7c2);
        Cap(g,fanTop,ceiling+.083,0xbec7c2);
        for(int i=-3;i<=3;++i)g.box({-.41+i*.112,0,ceiling+.085},{.044,.49,.014},0x7b8989);
        g.box({roofFront+.022,0,ceiling-.136},{.055,.706,.116},trim);
        for(int i=-4;i<=4;++i)g.box({roofFront+.053,i*.044,ceiling-.136},{.009,.026,.038},0xe7ae55);
    }
    else if(van)
    {
        for(int ridge=-2;ridge<=2;++ridge)
            g.box({-.21,ridge*.121,ceiling+.009},{1.122,.029,.018},0xc5cbc8);
    }
    else if(!hatch && Hash(seed,44)%4==1)
    {
        const double center=(roofFront+roofRear)*.5;
        g.box({center,0,ceiling+.012},{(roofFront-roofRear)*.60,roofWidth*1.42,.012},0x2b404d);
    }
    if(suv||hatch||van)
    {
        // Spoiler, high brake lamp, and pivoted rear-window wiper.
        g.box({roofRear-.018,0,ceiling-.051},{.107,roofWidth*1.77,.025},roof);
        g.box({roofRear-.073,0,ceiling-.056},{.009,.224,.017},0xd42f29);
        const double x=trunk+(roofRear-trunk)*.145-.02;
        const double z=shoulder+(ceiling-shoulder)*.14;
        g.beam({x-.01,0,z},{x-.002,.206,z+.032},.012,trim);
        g.beam({x-.009,.084,z+.021},{x+.009,.271,z+.032},.011,trim);
    }
    if(!wheels)
        for(double x : {-axle,axle})g.append(parts.axle,{x,0,wheelRadius});
}

int Traffic::signal(bool alongX) const
{
    const double phase=clockSeconds-(alongX?0.:10.);
    if(phase<0.||phase>=8.5)return 0;
    return phase<7.?2:1;
}

void Traffic::chooseExit(Car& car) const
{
    const Node& node = nodes[car.node];
    const int back = (car.heading+2)%4;
    if (node.degree == 1) { car.exit = back; return; }
    const unsigned draw = transport::Hash(car.seed,car.node,car.turns++);
    if (node.edges[car.heading] >= 0 && draw%10 < 6)
    {
        car.exit = car.heading;
        return;
    }
    int pick = int((draw>>5) % unsigned(node.degree-1));
    for (int d=0; d<4; ++d)
        if (d != back && node.edges[d] >= 0 && pick-- == 0) { car.exit = d; return; }
}

void Traffic::sample(Car& car, VehiclePose& pose) const
{
    using namespace transport;
    const Node& node = nodes[car.node];
    const double a = DX[car.heading], b = DY[car.heading];
    const double c = DX[car.exit], d = DY[car.exit];
    const double t = car.t, u = 1-t;
    double x, y, vx, vy;
    // Curves have matching tangent directions and positions at tile boundaries.
    if (car.heading == car.exit)
    {
        x = (10*t-5)*a - Lane*b; y = (10*t-5)*b + Lane*a;
        vx = 10*a; vy = 10*b;
    }
    else if ((car.heading+2)%4 == car.exit)
    {
        const double forward = -5 + 21*t*u, lateral = Lane*(1-6*t*t+4*t*t*t);
        const double df = 21*(1-2*t), dl = -12*Lane*t*u;
        x = a*forward-b*lateral; y = b*forward+a*lateral;
        vx = a*df-b*dl; vy = b*df+a*dl;
    }
    else
    {
        const double ax = -5*a-Lane*b, ay = -5*b+Lane*a;
        const double bx = -Lane*(b+d), by = Lane*(a+c);
        const double cx = 5*c-Lane*d, cy = 5*d+Lane*c;
        x = u*u*ax + 2*t*u*bx + t*t*cx;
        y = u*u*ay + 2*t*u*by + t*t*cy;
        vx = 2*(u*(bx-ax)+t*(cx-bx)); vy = 2*(u*(by-ay)+t*(cy-by));
    }
    car.tangentLength = std::sqrt(vx*vx+vy*vy);
    car.dx = vx/car.tangentLength; car.dy = vy/car.tangentLength;
    pose = {node.x*10.+x,node.y*10.+y,std::atan2(vy,vx)*57.29577951308232,car.seed};
}

void Traffic::rebuild(const std::vector<Building>& buildings)
{
    using namespace transport;
    const auto oldNodes = std::move(nodes);
    const auto oldCars = std::move(cars);
    nodes.clear(); cars.clear(); poses.clear();
    std::map<std::pair<int,int>,int> index;
    for (const auto& b : buildings)
        if (IsRoad(b.type)) index[{b.x,b.z}] = b.type=="bridge"?-1:0;
    for (auto& [pos,id] : index)
    {
        Node node;
        node.bridge = id<0;
        id = int(nodes.size());
        node.x = pos.first; node.y = pos.second;
        nodes.push_back(node);
    }
    std::vector<int> available;
    for (int i=0; i<int(nodes.size()); ++i)
    {
        Node& node = nodes[i];
        for (int d=0; d<4; ++d)
        {
            const auto neighbor = index.find({node.x+DX[d],node.y+DY[d]});
            if (neighbor != index.end())
            {
                node.edges[d] = neighbor->second;
                ++node.degree;
            }
        }
        if (node.degree > 0) available.push_back(i);
    }
    if (available.empty()) return;
    std::sort(available.begin(),available.end(),[&](int a, int b) {
        const auto ha = Hash(nodes[a].x,nodes[a].y), hb = Hash(nodes[b].x,nodes[b].y);
        return ha != hb ? ha < hb : a < b;
    });
    const int count = std::clamp((int(available.size())*4+5)/10,1,MaxCars);
    cars.resize(count); poses.resize(count);
    std::vector<bool> occupied(nodes.size(),false);
    // Rebuilding after a construction action should not teleport surviving cars.
    for (int i=0; i<count && i<int(oldCars.size()); ++i)
    {
        const Car& car = oldCars[i];
        const auto& old = oldNodes[car.node];
        const auto it = index.find({old.x,old.y});
        if (it == index.end()) continue;
        const Node& n = nodes[it->second];
        if (n.edges[(car.heading+2)%4] < 0 || n.edges[car.exit] < 0) continue;
        cars[i] = car;
        cars[i].node = it->second;
        occupied[it->second] = true;
    }
    std::size_t next = 0;
    for (int i=0; i<count; ++i)
    {
        Car& car = cars[i];
        if (car.seed == 0)
        {
            while (occupied[available[next]]) ++next;
            car.node = available[next++];
            car.seed = 5231 + i*7919;
            car.heading = int(Hash(car.seed,1)%4);
            while (nodes[car.node].edges[(car.heading+2)%4] < 0) car.heading = (car.heading+1)%4;
            car.t = .19 + (Hash(car.seed,2)%620)*.001;
            car.cruise = (Bus(car.seed) ? 2.5 : 3.05) + (Hash(car.seed,3)%121)*.01;
            car.speed = car.cruise;
            chooseExit(car);
        }
        sample(car,poses[i]);
    }
}

void Traffic::update(double dt)
{
    if (!(dt > 0) || !std::isfinite(dt)) return;
    const double finalClock=std::fmod(clockSeconds+dt,20.);
    if (cars.empty()){clockSeconds=finalClock;return;}
    // Preserve phase over long suspends while bounding catch-up work.
    double remaining = std::min(dt,60.);
    if(dt>remaining)clockSeconds=std::fmod(clockSeconds+dt-remaining,20.);
    std::array<double,transport::MaxCars> targets{};
    std::array<double,transport::MaxCars> stop{};
    while (remaining > 1.e-8)
    {
        const double step = std::min(remaining,1./24.);
        remaining -= step;
        for (std::size_t i=0; i<cars.size(); ++i)
        {
            const Car& car = cars[i];
            double target = car.cruise;
            if (car.heading != car.exit) target *= nodes[car.node].degree == 1 ? .56 : .77;
            stop[i]=1.;
            const auto& here=nodes[car.node];
            const auto& ahead=nodes[here.edges[car.exit]];
            // Match exactly the approaches on which AddRoad places a head.
            // Cars already past the stop line finish crossing on clearance.
            if(ahead.degree==4 && !ahead.bridge && !here.bridge && here.degree>1)
            {
                const int aspect=signal(car.exit%2==0);
                if(aspect!=2)
                {
                    const double setback=transport::Bus(car.seed)?1.90:1.12;
                    const int turn=(car.exit+4-car.heading)%4;
                    // The projection of a 90-degree Bezier onto its exit
                    // axis is quadratic, unlike the straight lane's distance.
                    const double radius=5.+(turn==1?-transport::Lane:transport::Lane);
                    const double line=turn==0?1.-setback*.1:std::sqrt(1.-setback/radius);
                    const double space=(line-car.t)*car.tangentLength;
                    const bool clearing=aspect==1 && car.speed*car.speed>7.*std::max(0.,space);
                    if(car.t<=line && !clearing)
                    {
                        stop[i]=line;
                        target=std::min(target,std::sqrt(5.2*std::max(0.,space)));
                    }
                }
            }
            for (std::size_t j=0; j<cars.size(); ++j)
            {
                if (j == i) continue;
                const double x = poses[j].x-poses[i].x, y = poses[j].y-poses[i].y;
                if (x*x+y*y > 36) continue;
                const Car& other = cars[j];
                const double along = x*car.dx+y*car.dy;
                const double across = x*car.dy-y*car.dx;
                const double alignment = car.dx*other.dx+car.dy*other.dy;
                if (along > 0 && std::abs(across) < 1.04 && alignment > .42)
                {
                    const double spacing = 2.36 + (transport::Bus(car.seed) ? .87 : 0.) +
                                           (transport::Bus(other.seed) ? .87 : 0.);
                    target = std::min(target,std::max(0.,(along-spacing)*1.8));
                }
                else if (car.node == other.node && nodes[car.node].degree >= 3 &&
                         car.t < .31 && other.t < .70 && std::abs(alignment) < .62 &&
                         (other.t > car.t || (other.t == car.t && j < i)))
                {
                    target = std::min(target,std::max(0.,(.24-car.t)*16));
                }
            }
            targets[i] = target;
        }
        for (std::size_t i=0; i<cars.size(); ++i)
        {
            Car& car = cars[i];
            car.speed = std::clamp(targets[i],car.speed-6.8*step,car.speed+2.1*step);
            car.t += step*car.speed/car.tangentLength;
            if(stop[i]<1. && car.t>=stop[i]){car.t=stop[i];car.speed=0.;}
            if (car.t >= 1)
            {
                const double excess = (car.t-1)*car.tangentLength;
                car.node = nodes[car.node].edges[car.exit];
                car.heading = car.exit;
                chooseExit(car);
                car.t = 0;
                sample(car,poses[i]);
                car.t = excess/car.tangentLength;
            }
            sample(car,poses[i]);
        }
        clockSeconds=std::fmod(clockSeconds+step,20.);
    }
    clockSeconds=finalClock;
}
}
