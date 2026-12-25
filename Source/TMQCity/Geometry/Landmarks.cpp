#include "Landmarks.h"
#include <cmath>
#include <algorithm>

namespace TMQ
{
namespace quay
{
constexpr Color Window=0x02000000u,Led=0x03000000u, Dark=0x172736,Silver=0x728697;
constexpr double Turn=6.283185307179586;
struct Builder {
    Geometry& g;
    unsigned state=31672;
    double random(){state=1664525u*state+1013904223u;return (state>>8)/16777216.;}
    Color light(double brightness) {
        constexpr Color tones[]={0xffb955,0xffce75,0xffdc94,0xf9dfac,0xfff1c7,
            0xafcfed,0x95d6ff,0xb2cff7,0xe7e4da};
        Color base=tones[int(9.*random())];
        Color out=Window;
        for(int i=0;i<24;i+=8)out|=unsigned(((base>>i)&255)*brightness)<<i;
        return out;
    }
    // The hotel's elliptical floor plates shear towards the skyline.
    // Separate curtain wall faces allow the windows to follow that profile.
    void arcHotel() {
        const auto p=[](int i,double z,double extra=0.){
            const double a=Turn*i/56.,f=z/40.;
            const double taper=1.-.15*f-.31*f*f*f+.068*std::sin(f*5.+.14);
            return Vec{-16.+(5.3*taper+extra)*std::cos(a),
                       27.-1.29*f+(6.*taper+extra)*std::sin(a),z};
        };
        for(int j=0;j<44;++j){
            const double z=j*.897;
            const double occupancy=.086+.48*random();
            for(int i=0;i<56;++i){
                const auto surface=[&](double b,double t,double extra,Color colour){
                    g.quad(p(i,b,extra),p(i+1,b,extra),p(i+1,t,extra),p(i,t,extra),colour);
                };
                surface(z,z+.897,0,Dark);
                surface(z+.022,z+.078,.032,j==0||j==25||j==43?Led|0x74ccffu:
                    j%7==1?Window|0x487793u:0x517387u);
                if(i<16||i>=39){
                    const auto a=p(i,z+.117,.014),b=p(i+1,z+.117,.014);
                    const auto c=p(i+1,z+.697,.014),d=p(i,z+.697,.014);
                    const auto inset=[](Vec a0,Vec b0){return Vec{a0.x*.92+b0.x*.08,a0.y*.92+b0.y*.08,a0.z};};
                    const Color col=random()<occupancy?light(.31+.57*random()):Window|0x112338u;
                    g.quad(inset(a,b),inset(b,a),inset(c,d),inset(d,c),col);
                }
                if(j==43)g.triangle(p(i,z+.897),p(i+1,z+.897),{-16.,25.71,z+.897},0x587887);
            }
        }
        for(int side:{-1,1}){
            for(int i=0;i<9;++i)g.beam(p(side*12,4.+i*3.94,.06),p(side*12,4.+(i+1)*3.94,.06),.072,Led|0x65acdbu);
        }
        // Cantilevered two-storey sky garden with a floating bronze rim.
        for(int i=0;i<52;++i){
            auto deck=[](int k,double z,double r){
                const double a=Turn*k/52.;
                return Vec{-12.1+r*4.35*std::cos(a),30.26+r*4.26*std::sin(a),z};};
            g.quad(deck(i,24.8,.65),deck(i+1,24.8,.65),deck(i+1,25.99,1.),deck(i,25.99,1.),0x434951);
            g.quad(deck(i,25.99,1.),deck(i+1,25.99,1.),deck(i+1,26.15,1.),deck(i,26.15,1.),Window|0xffb863u);
            g.triangle(deck(i,26.15,1.),deck(i+1,26.15,1.),deck(i,26.15,0.),0x545d68);
            g.beam(deck(i,26.42,1.),deck(i+1,26.42,1.),.045,Led|0xffcf7bu);
            g.beam(deck(i,26.15,1.),deck(i,26.42,1.),.021,Silver);
        }
        for(int i=0;i<21;++i){
            const double u=(i-10)*.246;
            const double h=40.23+1.84*(1.-u*.36);
            g.beam({-14.95,25.7+u,39.49},{-15.78,25.7+u,h},.082,Window|0xa5e8ffu);
        }
        g.cylinder({-15.6,26.57,43.05},.065,2.22,Led|0xdceeffu,9,.03);
    }
    void curtain(double x,double y,double w,double d,double z,int n,double dy,double dz,int kind)
    {
        const double b=z,t=z+n*dz;
        g.box({x,y,(t+b)*.5},{d,w,t-b},Dark);
        for(int face=0;face<4;++face){
            const bool flank=face%2!=0;
            const double nx=face==0?1.:face==2?-1.:0.,ny=face==1?1.:face==3?-1.:0.;
            const double width=flank?d:w,depth=flank?w:d;
            auto p=[&](double u,double h,double offset=.021){
                return Vec{x+(depth*.5+offset)*nx-ny*u,y+(depth*.5+offset)*ny+nx*u,h};};
            const int count=int(width/dy);
            const double step=width/count;
            const bool media=kind==1&&face==0;
            for(int row=0;row<n;++row){
                const double lo=b+row*dz;
                const double activity=(kind==4?.085:kind==3?.27:.066)+(kind==2?.43:kind==0?.34:.57)*random();
                const bool white=kind==2&&row>=n-2;
                const bool mechanical=row%13==10;
                for(int j=0;j<count;++j){
                    const double a=-width*.5+step*j;
                    Color glass=random()<activity&&!mechanical?light(.34+.64*random()):Window|0x0c1a29u;
                    if(glass!=(Window|0x0c1a29u)) {
                        // Amber hotel rooms and cooler upper offices have distinct silhouettes at dusk.
                        if(kind==3)glass=(glass&0xffff0000u)|((((glass>>8)&255)*83/100)<<8)|((glass&255)*52/100);
                        if(kind==2)glass=(glass&0xff00ffffu)|((((glass>>16)&255)*72/100)<<16);
                    }
                    const double sill=lo+dz*.12,head=lo+dz*.84;
                    const Color col=media?MediaFlag:white?light(.46+.49*random()):glass;
                    g.quad(p(a+.021,media?lo+.009:sill),p(a+step-.021,media?lo+.009:sill),
                           p(a+step-.021,media?lo+dz-.009:head),p(a+.021,media?lo+dz-.009:head),col);
                }
                if(!media){
                    const Color band=white?Led|0x5ba8cbu:kind==3&&row%3==2?Window|0xe49952u:kind==0&&row%4==2?Window|0x457592u:Window|0x193548u;
                    const bool chase=kind==0&&y>-24.&&row%4==2;
                    g.beam(p(-width*.5,lo+.05,.043),p(width*.5,lo+.05,.043),chase?.094:white?.079:.044,chase?MediaCrown:band);
                }
            }
            for(int j=0;j<=count;++j){
                const double u=-width*.5+j*step;
                const bool corner=j==0||j==count;
                Color col=corner&&kind==1?MediaRibbon:corner&&kind==2?Led|0xb8e6ffu:Silver;
                if(kind==1&&!media&&j%3==0)col=MediaRibbon;
                if(kind==4&&(j%2==0||corner))col=MediaCrown;
                if(kind==2&&j%5==1)col=Window|0x47778cu;
                const bool fin=col==MediaCrown;
                const double inset=fin?.135:.067;
                const double thickness=fin?.099:corner?.081:.022;
                g.beam(p(u,b,inset),p(u,t,inset),thickness,col);
                if(kind==3&&corner&&t>15.)g.beam(p(u,b,.128),p(u,t,.128),.081,Led|0xff9e3bu);
                if(kind==0&&y<-24.&&j%5==0)g.beam(p(u,b,.126),p(u,t,.126),.056,Window|0x609bb5u);
            }
            g.beam(p(-width*.5,t,.032),p(width*.5,t,.032),.082,kind==1?MediaRibbon:kind==2?Led|0xb7e6ffu:Window|0xfac57eu);
        }
    }
};
}
void AddLandmarks(Geometry& g)
{
    using namespace quay;
    Builder city{g};
    city.arcHotel();
    // Three distinct silhouettes share a low podium line along the quay.
    city.curtain(-10.,-4.,12.2,8.,0.,8,.47,.85,3);
    city.curtain(-10.,-4.,10.7,7.58,6.8,33,.334,.81,1);
    city.curtain(-10.5,-4.,9.2,6.6,33.53,2,.41,.74,4);
    city.curtain(-12.,-30.,12.8,8.9,0.,23,.41,.89,0);
    city.curtain(-12.45,-29.65,11.37,8.15,20.47,15,.41,.91,2);
    city.curtain(-12.6,-28.36,8.28,7.26,34.12,5,.42,.92,2);
    city.curtain(-12.9,-26.9,4.74,5.73,38.72,4,.46,.84,2);
    g.cylinder({-11.48,-25.77,44.18},.146,5.39,Led|0xb9f2ffu,12,.044);
    g.sphere({-11.48,-25.77,46.9},{.096,.096,.124},Led|0xff2925u,8);
    city.curtain(-22.,13.15,10.64,9.5,0.,28,.52,.84,4);
    city.curtain(-22.,13.15,9.52,8.9,23.52,4,.52,.77,3);
    city.curtain(-18.,-16.82,8.32,8.92,0.,30,.42,.89,0);
    city.curtain(-17.,-16.82,6.42,6.95,26.7,3,.491,.73,3);
    city.curtain(-13.,43.2,10.,8.76,0.,21,.498,.78,3);
    city.curtain(-28.,-53.4,9.42,9.93,0.,31,.391,.92,4);
    city.curtain(-31.,48.71,7.58,9.93,0.,32,.391,.92,0);
    city.curtain(-14.,-46.66,12.3,8.89,0.,19,.45,.86,3);
}
}
