#include "Promenade.h"
#include "Geometry.h"

#include <algorithm>
#include <cmath>

namespace TMQ
{
namespace promenade
{
constexpr double Pi=3.14159265358979323846;
constexpr Color Glass=0x1b3641, Iron=0x23373b, Bronze=0x886546, Gilt=0xbe955a;
constexpr Color Stone=0xc7b89c, Ivory=0xe4d7b9, Wood=0x704431, Linen=0xf2e1bb;
constexpr Color Gold=0x03ffb251, Pearl=0x03fff6d3, Opal=0x02ffe3a3, Honey=0x02f5ad58;
constexpr Color Ice=0x0374e3f9, Coral=0x03ff6243;
constexpr double CarStart[]={
    -54.6,-47.9,-37.2,-30.96,-20.1,-10.3,-4.03,3.91,12.05,19.27,30.21,40.63,51.03,
    -51.3,-41.7,-32.41,-17.2,-6.97,.805,8.76,16.38,21.70,34.16,45.15,54.06
};
constexpr int CarCount=int(sizeof(CarStart)/sizeof(CarStart[0])),FirstOutbound=13;

struct Random
{
    unsigned seed=39348837;
    double next(){seed=1664525u*seed+1013904223u;return double(seed>>8)/16777216.;}
    double range(double a,double b){return a+(b-a)*next();}
    template<int N> Color pick(const Color (&set)[N]){return set[int(next()*N)];}
};

struct Waterfront
{
    Geometry& g;
    Random rng;

    // Boxes take a base elevation. Thin inlays are single-sided relief facing the river.
    void box(double x,double y,double z,double depth,double width,double h,Color c)
    {
        g.box({x,y,z+h*.5},{depth,width,h},c);
    }
    void front(double x,double y,double z,double w,double h,Color c)
    {
        g.quad({x,y-w*.5,z},{x,y+w*.5,z},{x,y+w*.5,z+h},{x,y-w*.5,z+h},c);
    }
    void paving(double x,double y,double z,double d,double w,Color c)
    {
        g.quad({x-d*.5,y-w*.5,z},{x+d*.5,y-w*.5,z},{x+d*.5,y+w*.5,z},{x-d*.5,y+w*.5,z},c);
    }
    void line(double x,double a,double b,double c,double d,double w,Color col)
    {
        const double t=.5*w/std::hypot(c-a,d-b),u=(b-d)*t,v=(c-a)*t;
        g.quad({x,a-u,b-v},{x,c-u,d-v},{x,c+u,d+v},{x,a+u,b+v},col);
    }
    void post(double x,double y,double z,double h,double r,Color c,int n=7,double rt=-1.)
    {
        g.cylinder({x,y,z+.5*h},r,h,c,n,rt);
    }
    void orb(double x,double y,double z,double r,Color c)
    {
        g.sphere({x,y,z},{r,r,r},c,6);
    }
    void arch(double x,double y,double z,double r,double spring,double trim,Color pane,Color frame)
    {
        const double h=z+spring;
        front(x,y,z,2*r,spring,pane);
        for(double s:{-1.,1.})front(x+.009,y+s*(r+trim*.5),z,trim,spring,frame);
        auto arc=[&](double a,double radius,double dx){
            return Vec{x+dx,y+radius*std::cos(a),h+radius*std::sin(a)};
        };
        for(int i=0;i<16;++i){
            const double a=Pi*i/16,b=Pi*(i+1)/16;
            g.triangle({x,y,h},arc(a,r,0.),arc(b,r,0.),pane);
            g.quad(arc(a,r,.009),arc(a,r+trim,.009),arc(b,r+trim,.009),arc(b,r,.009),frame);
            if(i%3==2)line(x+.025,y,h,y+r*std::cos(a),h+r*std::sin(a),.031,Iron);
        }
        front(x+.028,y,h-.024,2*r,.048,Iron);
        front(x+.032,y,z,.049,spring,Iron);
    }
    // Hand-drawn strokes for the two original venue signs, in a local 4 x 6 grid.
    void lettering(double x,double y,double z,const char* word,int count,double height,Color ink,bool vertical=false)
    {
        const double t=height/6.;
        for(int i=0;i<count;++i){
            // At yaw 180 degrees, the right of the camera is world -Y.
            const double u=y-(vertical?0.:(i-.5*(count-1))*5.9*t)+2.*t;
            const double v=z+(vertical?(count-i-1)*7.85*t:0.);
            auto draw=[&](const char* stroke){
                for(int k=2;stroke[k];k+=2)
                    line(x,u-(stroke[k-2]-'0')*t,v+(stroke[k-1]-'0')*t,
                         u-(stroke[k]-'0')*t,v+(stroke[k+1]-'0')*t,.68*t,ink);
            };
            switch(word[i]){
                case 'L':draw("060040");break;
                case 'Y':draw("062346");draw("2320");break;
                case 'R':draw("00063645443303");draw("2340");break;
                case 'A':draw("002640");draw("1232");break;
                case 'H':draw("0006");draw("4046");draw("0343");break;
                case 'O':draw("100105163645413010");break;
                case 'T':draw("0646");draw("2620");break;
                case 'E':draw("46060040");draw("0333");break;
            }
        }
    }
    void balcony(double x,double y,double z,double width,Color base)
    {
        box(x+.265,y,z,.62,width,.11,base);
        for(double h:{.23,.80})box(x+.556,y,z+h,.041,width,.042,h>.5?Bronze:Iron);
        const int n=int(width/.155);
        for(int j=0;j<=n;++j)
            front(x+.574,y-width*.5+j*width/n,z+.113,j%5==0?.046:.024,.69,Iron);
        for(double s:{-1.,1.})box(x+.284,y+s*width*.49,z+.8,.515,.042,.042,Bronze);
    }
    void shop(double a,double b,int theme)
    {
        constexpr Color paint[]={0xc9ab80,0x69998e,0xc9b89c,0x9a6454,0xbb8d61,0xd0b78f,0x87a5aa};
        constexpr Color cloth[]={0x116663,0x8b3134,0x213c54,0xb8692f,0x295548,0x873f35,0x354451};
        constexpr Color signage[]={Gold,0x03ff866f,Ice,Opal,0x0325dccc,0x03fa6761,Pearl};
        constexpr Color rooms[]={0x273e47,0x29505c,0x028d6b49,0x02ce9c65,0x02efc591,0x02a6caca};
        const double y=.5*(a+b),w=b-a-.05,x=rng.range(4.24,4.83);
        const int floors=theme%4==0?0:theme%3==0?2:1;
        const double h=3.24+floors*2.36+rng.range(-.12,.18);
        const Color stucco=paint[theme%7],fabric=cloth[theme%7],neon=signage[theme%7];
        box(x*.5,y,.02,x,w,h,stucco);
        box(x+.05,y,.11,.19,w,.24,0x625a50);
        // Recessed shopfronts. Frames, doors, light boxes and displays have independent depths.
        const int bays=std::max(3,int(w/1.28));
        const double module=(w-.5)/bays;
        for(int j=0;j<bays;++j){
            const double u=y+(j-.5*(bays-1))*module;
            const bool door=j==bays/2;
            const Color tint=door?Glass:theme%4==2?0x0284b5bd:theme%3?0x02e7ad70:0x02c58c54;
            front(x+.031,u,.23,module-.055,2.08,tint);
            front(x+.043,u,1.92,module-.024,.063,Iron);
            front(x+.049,u,2.12,module-.12,.063,Opal);
            if(door){
                front(x+.06,u,.23,.04,1.7,Gilt);
                for(double s:{-.086,.086})box(x+.1,u+s,.89,.08,.027,.37,Ivory);
            } else {
                front(x+.055,u,.25,module-.06,.36,fabric);
                for(int k=0;k<4;++k){
                    const double t=u+(k-1.5)*module*.214;
                    front(x+.063,t,.61,module*rng.range(.08,.18),rng.range(.09,.51),rng.next()<.5?Wood:Bronze);
                }
                front(x+.063,u,1.49,.037,.50,Iron);
                front(x+.065,u,1.45,.21,.095,Pearl);
            }
            box(x+.06,u-module*.5,.18,.13,.068,2.23,Iron);
        }
        for(double s:{-1.,1.})box(x+.066,y+s*(w*.5-.122),.11,.22,.245,2.97,Ivory);
        box(x+.13,y,2.58,.28,w-.12,.43,fabric);
        front(x+.276,y,2.97,w-.21,.043,neon);
        // Radial fan insignia in a bronze bezel above the awning.
        for(int j=-3;j<=3;++j){
            const double d=j*.12;
            front(x+.28,y+d,2.676,.071,.27-std::abs(d)*.44,neon);
        }
        for(double s:{-1.,1.})front(x+.281,y+s*w*.27,2.77,w*.33,.028,Gilt);
        const int stripes=2*int(w/.72)+1;
        for(int j=0;j<stripes;++j){
            const double p=y-w*.49+j*w*.98/stripes,q=p+w*.98/stripes;
            const Color c=(j%2&&theme%3)?Linen:fabric;
            g.quad({x+.10,p,2.585},{x+1.02,p,2.28},{x+1.02,q,2.28},{x+.10,q,2.585},c);
            front(x+1.021,(p+q)*.5,2.167,q-p,.115,c);
        }
        front(x+1.025,y,2.151,w*.98,.024,Opal);
        for(int k=0;k<floors;++k){
            const double z=3.16+2.36*k;
            const int n=std::max(2,int(w/1.67));
            box(x+.045,y,z-.065,.15,w,.098,Ivory);
            for(int i=0;i<n;++i){
                const double u=y+(i-.5*(n-1))*(w-.27)/n;
                const Color glow=rng.pick(rooms);
                const double r=std::min(.544,(w-.32)/n*.285);
                if((theme+i)%3==0)arch(x+.015,u,z+.21,r,1.15,.066,glow,Ivory);
                else {
                    front(x+.014,u,z+.21,2*r,1.61,glow);
                    front(x+.027,u,z+.22,.05,1.58,Iron);
                    front(x+.031,u,z+1.40,2*r,.045,Iron);
                    box(x+.064,u,z+1.83,.19,r*2+.26,.086,Ivory);
                }
                for(double s:{-1.,1.}){
                    const double side=u+s*(r+.155);
                    box(x+.065,side,z+.21,.12,.235,1.48,fabric);
                    for(int slat=0;slat<7;++slat)front(x+.13,side,z+.33+.18*slat,.221,.026,Iron);
                }
                box(x+.096,u,z+.15,.25,2*r+.21,.085,Ivory);
            }
            if((k+theme)%3!=0)balcony(x,y,z+.015,w-.47,Stone);
        }
        box(x*.5+.075,y,h-.13,x+.15,w+.063,.18,Ivory);
        box(x*.5+.045,y,h+.035,x+.09,w+.04,.084,Bronze);
        front(x+.166,y,h-.086,w,.039,theme%3==0?neon:Honey);
        if(theme%2){
            const double ridge=h+.89;
            const Color tile=theme%3?0x874838:0x3c555e;
            for(double s:{-1.,1.}){
                const double e=x*.5+s*x*.5;
                g.quad({e,y-s*w*.5,h+.12},{e,y+s*w*.5,h+.12},
                       {x*.5,y+s*w*.32,ridge},{x*.5,y-s*w*.32,ridge},tile);
                g.triangle({x*.5,y+s*w*.32,ridge},{x*.5+s*x*.5,y+s*w*.5,h+.12},
                           {x*.5-s*x*.5,y+s*w*.5,h+.12},tile);
            }
            box(x*.5,y,ridge-.045,.14,w*.665,.104,tile);
        } else {
            box(x-.16,y,h+.11,.21,w,.31,stucco);
            box(x-.13,y,h+.42,.34,w+.03,.072,Ivory);
            box(1.6,y,h+.10,1.85,w*.43,.66,0x6d736d);
            for(int j=0;j<5;++j)front(2.54,y,h+.18+.099*j,w*.382,.054,Iron);
        }
    }

    void hotel(double a,double b,bool grand)
    {
        const double y=(a+b)*.5,w=b-a,x=4.64,h=grand?8.20:7.65;
        const Color plaster=grand?0xd2bc90:0xc4c4ad,trim=grand?Gold:Opal;
        const int n=grand?9:7;
        const double span=(w-.48)/n;
        box(x*.5,y,.01,x,w,h,plaster);
        for(int i=0;i<=n;++i){
            const double u=y+(i-n*.5)*span;
            box(x+.09,u,.095,.26,.21,h-.16,Ivory);
            for(double z:{.12,2.76,5.18,h-.53}){
                box(x+.134,u,z,.32,.326,.19,Stone);
                box(x+.15,u,z+.125,.35,.36,.064,Ivory);
            }
            front(x+.23,u,.42,.058,2.32,trim);
            if(i==n)break;
            const double v=u+.5*span;
            arch(x+.026,v,.16,span*.414,1.92,.088,i==n/2?0x02ffe5b4:0x02d8995c,Ivory);
            for(int k=0;k<2;++k){
                const double z=3.19+k*(h-3.3)*.5;
                const Color panes[]={0x02a57852,0x02ecbb7f,0x02ffe0aa,0x023b545a,Glass,0x02c0d2c8};
                const Color lit=rng.pick(panes);
                const double r=span*.316;
                if(k==1)arch(x+.021,v,z+.10,r,1.10,.065,lit,Ivory);
                else {
                    front(x+.021,v,z+.1,2*r,1.68,lit);
                    front(x+.04,v,z+.11,.047,1.68,Wood);
                    front(x+.042,v,z+1.43,2*r,.052,Wood);
                }
                for(double s:{-1.,1.}){
                    const double p=v+s*(r+.046);
                    front(x+.041,p,z+.10,.074,1.44,Ivory);
                    front(x+.046,p-s*.132,z+.12,.104,1.35,0x856d51);
                }
                box(x+.101,v,z+1.84,.247,span*.82,.083,Ivory);
                box(x+.108,v,z+.04,.257,span*.80,.088,Stone);
                if((i+k)%3!=2)balcony(x,v,z+.02,span*.86,Ivory);
            }
        }
        for(double z:{2.94,h-.31,h-.012}){
            box(x*.5+.125,y,z,x+.25,w+.124,.166,Ivory);
            front(x+.26,y,z+.038,w+.102,.057,trim);
        }
        const double crown=w*.33;
        for(int k=0;k<3;++k){
            box(3.36,y,h+.13+.188*k,2.76,crown-k*.76,.193,plaster);
            front(4.751,y,h+.247+.188*k,crown-k*.76,.046,trim);
        }
        for(double s:{-1.,1.}){
            box(3.22,y+s*w*.394,h+.1,2.82,w*.192,.485,plaster);
            box(3.3,y+s*w*.394,h+.57,2.96,w*.20,.107,Ivory);
        }
        // Shallow entrance canopy with a glazed edge and separately lit soffit.
        box(5.19,y,2.62,1.33,4.64,.216,Iron);
        for(double z:{2.612,2.787})front(5.87,y,z,4.64,.054,trim);
        for(double s:{-1.,1.}){
            post(5.68,y+s*2.111,.104,2.53,.053,Bronze);
            post(5.68,y+s*2.111,.104,.39,.087,Iron);
        }
        const double sign=y+w*.5-.33;
        box(5.05,sign,3.31,.49,.894,4.24,0x153943);
        for(double s:{-1.,1.})front(5.307,sign+s*.396,3.32,.04,4.21,trim);
        lettering(5.324,sign,3.625,"HOTEL",5,.58,grand?Pearl:Gold,true);
    }

    void theatre(double y)
    {
        constexpr double x=4.63;
        box(2.18,y,.01,4.36,13.44,6.06,0xb89974);
        box(2.47,y,.09,4.32,7.51,7.62,0xd7bf93);
        for(double s:{-1.,1.}){
            const double u=y+s*5.17;
            box(4.38,u,.19,.45,2.70,6.25,Stone);
            for(int i=0;i<3;++i){
                const double p=u+(i-1)*.785;
                arch(4.62,p,.33,.312,1.84,.054,0x02d4995c,Ivory);
                front(4.619,p,3.05,.53,2.54,Glass);
                for(double e:{-.21,.21})front(4.633,p+e,3.11,.041,2.46,Honey);
                for(int k=0;k<4;++k)front(4.643,p,3.36+k*.58,.44,.071,Bronze);
            }
            for(int i=0;i<3;++i){
                const double z=6.31+.19*i;
                box(3.42,u,z,2.56,2.97-i*.47,.213,Ivory);
                front(4.713,u,z+.08,2.92-i*.47,.047,Gold);
            }
            for(double d:{3.75,6.57}){
                const double v=y+s*d;
                box(4.626,v,.126,.42,.31,6.59,Ivory);
                front(4.845,v,.50,.052,5.92,Opal);
                post(4.624,v,6.68,.53,.13,Bronze,7,.047);
                orb(4.624,v,7.23,.116,Gold);
            }
        }
        // Central fanlight and a fluted setback crown.
        for(int i=-5;i<=5;++i){
            const double h=8.85-.178*std::abs(i);
            const double u=y+i*.608;
            box(3.09,u,7.61,3.09,.612,h-7.61,Stone);
            front(4.642,u,h-.08,.602,.064,Gold);
            front(4.65,u,7.20,.054,h-7.32,Opal);
        }
        arch(x+.025,y,3.49,2.89,.761,.15,0x02365e69,Ivory);
        for(int i=0;i<=16;++i){
            const double a=i*Pi/16.;
            line(x+.076,y+.45*std::cos(a),4.25+.45*std::sin(a),
                 y+2.84*std::cos(a),4.25+2.84*std::sin(a),i%2?.042:.079,i%2?Gilt:Gold);
        }
        for(int j=-3;j<=3;++j){
            const double u=y+j*.933;
            front(x+.019,u,.155,.886,2.56,j%2?0x02edb76f:0x02ffe4ac);
            front(x+.055,u,2.12,.885,.057,Bronze);
            front(x+.062,u,.18,.05,1.98,Wood);
            front(x+.067,u,1.16,.84,.048,Wood);
        }
        for(int j=0;j<3;++j){
            box(5.22,y,2.665+j*.139,1.19+.13*j,7.98+.18*j,.155,j==1?Bronze:Iron);
            front(5.831+.065*j,y,2.71+j*.139,7.98+.18*j,.055,j==1?Pearl:Gold);
        }
        box(5.43,y,3.08,.868,6.36,1.22,0x173a41);
        for(double z:{3.17,4.14})front(5.878,y,z,6.32,.053,Gilt);
        lettering(5.90,y,3.323,"LYRA",4,.69,Pearl);
        for(double s:{-1.,1.})for(int i=0;i<3;++i)
            front(5.905,y+s*(2.23+.12*i),3.41+.22*i,1.066-.168*i,.053,Gold);
        for(int j=-17;j<=17;++j)orb(5.916,y+j*.225,2.669,.046,Opal);
        for(double s:{-1.,1.}){
            box(5.52,y+s*3.63,.10,.216,.255,2.62,Bronze);
            front(5.636,y+s*3.63,.27,.052,2.26,Gold);
        }
    }

    void street()
    {
        // Two traffic lanes, a shaded shopping arcade and a raised granite esplanade.
        box(3.1,0.,.002,6.20,116.,.095,0x887f73);
        box(8.5,0.,.002,4.60,116.,.031,0x323c42);
        box(12.40,0.,.002,3.20,116.,.095,0x7b7971);
        constexpr Color tile[]={0x9d9a8d,0x969587,0x969288,0x938f84,0xa29e91};
        for(int j=0;j<116;++j){
            const double y=j-57.5;
            for(int k=0;k<5;++k){
                paving(11.21+k*.57,y,.101,.554,.986,rng.pick(tile));
                if(k<2)paving(5.27+k*.55,y,.101,.54,.983,rng.pick(tile));
            }
            for(double x:{6.11,10.89})box(x,y,.036,.192,.982,.097,Stone);
            if(j%3==0)paving(8.5,y,.037,.075,1.62,0xc5b387);
            if(j%6==1)for(int i=0;i<6;++i)paving(10.62,y+i*.081,.038,.21,.043,Iron);
        }
        for(double x:{6.378,10.622})paving(x,0.,.036,.052,116.,0xc5bc9f);
        for(double y:{-23.82,25.49})for(int j=0;j<7;++j)
            paving(6.671+.61*j,y,.042,.329,2.53,0xcecbb9);
        for(double x:{11.802,13.456})paving(x,0.,.105,.081,116.,0x615f57);
        // Dark tide line and articulated coping stones stand slightly proud of the supplied wall.
        front(14.009,0.,-1.23,116.,1.276,0x474d4d);
        for(int j=0;j<116;++j){
            const double y=j-57.5;
            for(int k=0;k<3;++k){
                constexpr Color block[]={0x696963,0x71716b,0x76756e,0x6b6c62};
                front(14.022,y,-.947+k*.311,.974,.292,rng.pick(block));
            }
            front(14.027,y,-1.128,.983,.164,0x303e3c);
            box(13.93,y,-.093,.285,.989,.22,rng.pick(tile));
            if(j%4==0){
                box(14.044,y,-1.21,.144,.205,1.198,0x686961);
                box(14.082,y,-.234,.199,.32,.134,Stone);
                front(14.19,y,-.217,.168,.07,Gold);
            }
            if(j%4!=0)front(14.079,y,-.078,.981,.041,j%5?Honey:Opal);
        }
    }
    void railing(double x,double a,double b,double z)
    {
        const int n=std::max(1,int(std::round((b-a)/1.85)));
        const double stride=(b-a)/n;
        for(double h:{.17,.81,.96})
            box(x,.5*(a+b),z+h,.063,b-a,h>.9?.066:.031,h>.9?Bronze:Iron);
        for(int j=0;j<=n;++j){
            const double y=a+j*stride;
            box(x,y,z,.081,.081,1.047,Iron);
            box(x,y,z,.125,.125,.15,Bronze);
            box(x,y,z+.981,.123,.123,.067,Gilt);
            if(j%3==0){
                box(x,y,z+1.039,.112,.112,.14,Opal);
                box(x,y,z+1.179,.168,.168,.053,Bronze);
            }
            if(j==n)break;
            for(int i=1;i<8;++i)front(x+.023,y+stride*i/8.,z+.18,.022,.629,Iron);
            const double p=y+stride*.5;
            for(double s:{-1.,1.}){
                line(x+.042,p,z+.205,p+s*stride*.25,z+.48,.035,Gilt);
                line(x+.042,p+s*stride*.25,z+.48,p,z+.794,.035,Gilt);
            }
        }
    }
    void festoon(double x,double y0,double y1,double z,double drop,int n)
    {
        auto at=[&](int i){
            const double t=double(i)/n;
            return Vec{x,y0+t*(y1-y0),z-4.*drop*t*(1.-t)};
        };
        for(int i=1;i<=n;++i){
            const Vec p=at(i);
            g.beam(at(i-1),p,.012,Iron);
            if(i==n)continue;
            post(x,p.y,p.z-.087,.086,.012,Iron,4);
            orb(x,p.y,p.z-.12,.050,i%4==1?Pearl:Gold);
        }
    }
    void lamp(double y)
    {
        constexpr double x=11.14;
        post(x,y,.10,.21,.184,Iron,8,.143);
        post(x,y,.31,.47,.111,Iron,8,.081);
        post(x,y,.78,2.49,.065,Iron,8,.046);
        for(double z:{.32,.74,2.69,3.12})post(x,y,z,.056,z<1.?.12:.084,Gilt,8);
        for(double s:{-1.,1.}){
            const double p=y+s*.45;
            g.beam({x,y,2.69},{x,p,3.08},.043,Bronze);
            g.beam({x,y,3.07},{x,p,3.08},.056,Iron);
            post(x,p,3.07,.098,.083,Iron,7,.124);
            post(x,p,3.168,.272,.094,Gold,7,.145);
            post(x,p,3.438,.108,.199,Iron,7,.066);
            post(x,p,3.54,.113,.044,Gilt,6,.009);
        }
        post(x,y,3.22,.089,.082,Bronze,8,.17);
        post(x,y,3.30,.396,.129,Pearl,8,.18);
        post(x,y,3.695,.145,.244,Iron,8,.054);
        post(x,y,3.839,.181,.047,Gilt,6,.008);
    }
    void steps(double y)
    {
        for(int i=0;i<7;++i){
            const double z=.102-i*.149,x=14.21+i*.341;
            box(x,y,-1.26,.346,3.115,z+1.26,0x776f65);
            box(x,y,z-.086,.362,3.136,.086,Stone);
            front(x+.184,y,z-.068,2.94,.027,i%2?Bronze:Honey);
        }
        for(double s:{-1.,1.}){
            const double p=y+1.471*s;
            for(int i:{0,3,6})post(14.21+i*.341,p,.102-i*.149,.873,.032,Bronze,6);
            g.beam({14.17,p,.99},{16.34,p,.038},.058,Gilt);
        }
    }
    void pier(double y,bool dining)
    {
        const double half=dining?5.90:3.85,end=dining?18.76:17.83;
        const double mid=.5*(end+14.),depth=end-14.;
        box(mid,y,-.312,depth,2.*half,.352,0x503931);
        constexpr Color plank[]={0x976e4e,0xa47d5a,0x906b4f,0xb18a63};
        const int boards=int(2.*half/.145);
        for(int i=0;i<boards;++i)
            box(mid,y-half+(2*i+1)*half/boards,.03,depth,2.*half/boards-.009,.071,rng.pick(plank));
        for(double z:{-.265,-.055})box(end,y,z,.102,2.*half,.082,Bronze);
        front(end+.058,y,-.135,2.*half-.135,.068,dining?Gold:Ice);
        const int n=dining?6:4;
        for(int i=0;i<=n;++i){
            const double u=y-half+.208+(2.*half-.416)*i/n;
            post(end-.226,u,-1.47,1.277,.159,Wood,9);
            post(end-.226,u,-.74,.149,.168,Iron,9);
            g.beam({end-.26,u,-.926},{end-1.18,u,-.263},.124,Wood);
            if(i%2==0){
                post(end+.044,u,-.881,1.207,.107,Iron,8);
                post(end+.044,u,.292,.073,.137,Bronze,8);
            }
        }
        railing(end-.139,y-half+.09,y+half-.09,.102);
        for(double s:{-1.,1.}){
            const double u=y+s*(half-.108);
            for(double h:{.285,.624,1.076})box(mid,u,h,depth-.16,.052,.05,h>1.?Bronze:Iron);
            for(int j=0;j<6;++j)box(14.15+(depth-.35)*j/5.,u,.094,.063,.067,1.019,Iron);
            post(end-.53,u,.102,2.635,.053,Iron);
            post(end-.53,u,2.63,.104,.167,Bronze);
            orb(end-.53,u,2.847,.165,Pearl);
        }
        if(!dining){
            festoon(end-.53,y-half+.108,y+half-.108,2.611,.465,17);
            for(double s:{-1.,1.})bench(15.18,y+s*1.985);
            return;
        }
        // Two scalloped fabric sails with separately lit bronze ribs over the dining deck.
        for(int j=-1;j<=1;++j){
            const double u=y+j*5.25;
            for(double x:{14.63,18.03}){
                post(x,u,.105,3.50,.063,Bronze);
                post(x,u,.104,.29,.113,Iron);
                post(x,u,3.57,.117,.102,Gilt);
                orb(x,u,3.73,.064,Pearl);
            }
        }
        for(int bay=0;bay<2;++bay){
            const double a=y+(bay-1)*5.25;
            auto roof=[&](int i,int j){
                const double u=i/10.,v=j/16.,h=3.57-.68*(4.*v*(1.-v))+.36*std::sin(u*Pi);
                return Vec{14.50+3.68*u,a+5.25*v,h-.15*std::sin(Pi*v)*std::cos(2.*Pi*u)};
            };
            for(int j=0;j<16;++j){
                for(int i=0;i<10;++i){
                    const Color tone=j%4==0?0xcab994:0xe9d6aa;
                    g.quad(roof(i,j),roof(i+1,j),roof(i+1,j+1),roof(i,j+1),tone);
                }
                g.beam(roof(10,j),roof(10,j+1),.064,Opal);
                g.beam(roof(0,j),roof(0,j+1),.045,Bronze);
            }
            festoon(18.028,a,a+5.25,3.33,.802,14);
            for(int j=0;j<3;++j){
                const double u=a+.903+1.72*j;
                const double x=j%2?15.54:16.93;
                post(x,u,.10,.663,.077,Iron);
                post(x,u,.765,.081,.46,Linen,10);
                post(x,u,.846,.14,.058,Gold);
                for(double s:{-.646,.646}){
                    box(x+s,u,.497,.34,.405,.068,Wood);
                    box(x+s*1.238,u,.496,.047,.39,.454,Wood);
                    for(double t:{-.155,.155})box(x+s,u+t,.098,.151,.039,.403,Iron);
                }
            }
        }
    }
    void bench(double x,double y)
    {
        for(double s:{-.65,.65}){
            box(x,y+s,.1,.452,.075,.38,Iron);
            box(x-.211,y+s,.431,.066,.061,.54,Iron);
        }
        for(int i=0;i<4;++i)box(x-.194+.125*i,y,.474,.105,1.64,.063,Wood);
        for(int i=0;i<3;++i)box(x-.209,y,.592+.139*i,.063,1.66,.113,Wood);
    }

    void tree(double y,bool palm,double h)
    {
        const double x=11.39;
        box(x,y,.102,.828,2.02,.297,0x75695c);
        box(x,y,.385,.917,2.116,.105,Stone);
        paving(x,y,.495,.766,1.974,0x332c20);
        front(x+.469,y,.348,1.91,.046,Honey);
        constexpr Color leaves[]={0x305037,0x45674a,0x396342,0x6b8644,0x4e723f};
        for(int i=0;i<14;++i){
            const double a=rng.range(0.,2.*Pi);
            const Vec p{x+rng.range(-.26,.26),y+rng.range(-.87,.87),.50};
            for(int j=0;j<5;++j){
                const double u=a+j*1.257,dx=std::cos(u),dy=std::sin(u);
                const Vec q{p.x+.13*dx,p.y+.13*dy,p.z+.16};
                const Vec tip{p.x+.269*dx,p.y+.269*dy,p.z+rng.range(.11,.34)};
                g.quad(p,{q.x+.069*dy,q.y-.069*dx,q.z},tip,{q.x-.069*dy,q.y+.069*dx,q.z},rng.pick(leaves));
            }
        }
        const double lean=rng.range(-.39,.41);
        if(!palm){
            post(x,y,.42,h*.52,.139,0x534339,8,.076);
            for(int j=0;j<9;++j){
                const double a=j*2.39996,u=std::cos(a),v=std::sin(a);
                const double r=j==0?.07:rng.range(.45,1.35);
                const Vec root{x,y,.51+h*rng.range(.31,.48)};
                const Vec p{x+r*u,y+r*v,h-r*.634+rng.range(-.29,.26)};
                const Vec fork{x+r*u*.56,y+r*v*.56,root.z+.39*(p.z-root.z)};
                g.beam(root,fork,.087,0x534338);
                g.beam(fork,p,.047,0x564739);
                const double size=rng.range(.51,.81);
                g.sphere(p,{size,size*.92,size*.66},rng.pick(leaves),7);
                for(int i=0;i<22;++i){
                    const double angle=i*2.39996+j,dx=std::cos(angle),dy=std::sin(angle);
                    const double len=rng.range(.657,1.15),slope=rng.range(-.59,.64);
                    const double tilt=rng.range(-.58,.62),l=.31*len;
                    const Vec start{p.x+dx*.076,p.y+dy*.076,p.z+rng.range(-.185,.175)};
                    const Vec tip{start.x+dx*len,start.y+dy*len,start.z+len*slope};
                    const Vec width{(-dy-dx*tilt*slope)*l,(dx-dy*tilt*slope)*l,tilt*l};
                    constexpr Color leafTint[]={0xa8bb8a,0xcbd897,0xe2d993,0x9bbb85,0x9dae6c};
                    g.sprigs.push_back({start,tip,width,rng.pick(leafTint)});
                }
            }
            return;
        }
        // A curved, banded trunk, with individual tapering pinnae on each drooping frond.
        const auto trunk=[&](double t){return Vec{x+.135*std::sin(t*Pi),y+lean*t*t,.46+(h-.46)*t};};
        for(int i=0;i<15;++i){
            const Vec p=trunk(i/15.),q=trunk((i+1)/15.);
            const double r=.119-.0029*i;
            post((p.x+q.x)*.5,(p.y+q.y)*.5,p.z-.017,q.z-p.z+.031,r,0x746044,7,r-.004);
            post(q.x,q.y,q.z-.015,.032,r+.011,0x483e2c,7);
        }
        const Vec hub=trunk(1.);
        for(int k=0;k<14;++k){
            const double a=k*2.39996+y*.46,dx=std::cos(a),dy=std::sin(a),f=k/13.;
            const double radius=1.04+1.07*std::sin(f*2.4);
            const double rise=1.39-1.52*f,fall=2.16*f;
            const Color col=rng.pick(leaves);
            auto at=[&](double t){
                const double run=radius*t,wind=.203*std::sin(Pi*t);
                return Vec{hub.x+run*dx-wind*dy,hub.y+run*dy+wind*dx,
                           hub.z+rise*t+.44*std::sin(Pi*t)-fall*t*t};
            };
            for(int j=0;j<11;++j){
                const double t=j/11.;
                const Vec p=at(t),q=at((j+1)/11.);
                const double w=.022*(1.-.65*t);
                g.quad({p.x+dy*w,p.y-dx*w,p.z},{q.x+dy*w,q.y-dx*w,q.z},
                       {q.x-dy*w,q.y+dx*w,q.z},{p.x-dy*w,p.y+dx*w,p.z},0x8d8443);
                for(double s:{-1.,1.}){
                    const double span=s*(.094+.326*std::sin(std::pow(t,.78)*Pi));
                    const Vec r=at((j+.77)/11.);
                    const Vec tip{r.x+.119*dx-span*dy,r.y+.119*dy+span*dx,r.z-.149-.39*std::abs(span)};
                    const Vec fold{r.x-span*dy*.53,r.y+span*dx*.53,r.z-.059};
                    if(s>0){
                        g.triangle(p,r,fold,col);
                        g.triangle(p,fold,tip,col);
                        g.triangle(fold,r,tip,0x415f39);
                    } else {
                        g.triangle(r,p,fold,col);
                        g.triangle(fold,p,tip,col);
                        g.triangle(r,fold,tip,0x375233);
                    }
                }
            }
        }
    }

    void person(double x,double y,double z,double heading,bool child=false)
    {
        constexpr Color shirts[]={0xb64236,0xefe6cf,0x233d55,0x35706b,0xcc9847,0xcdc6a3,0x9cb7c9,0x98556b};
        constexpr Color pants[]={0x212532,0x374753,0x655140,0x263d49,0x332e2b};
        constexpr Color skins[]={0xb5724c,0xcb915f,0xe1af7c,0xad6f4e};
        const Color shirt=rng.pick(shirts),legs=rng.pick(pants),skin=rng.pick(skins);
        const double h=child?rng.range(.986,1.284):rng.range(1.521,1.837);
        const double stride=rng.range(-.143,.145)*h;
        Geometry model;
        model.faces.reserve(260);
        model.cylinder({0.,0.,.638*h},h*.092,h*.319,shirt,7,.109*h);
        model.cylinder({0.,0.,.821*h},.042*h,.082*h,skin,6);
        model.sphere({.012*h,0.,.90*h},{.067*h,.059*h,.081*h},skin,6);
        model.sphere({0.,0.,.945*h},{.073*h,.063*h,.057*h},0x302725,6);
        if(rng.next()<.267)model.sphere({-.054*h,0.,.887*h},{.041*h,.063*h,.088*h},0x302725,5);
        const bool satchel=rng.next()<.204;
        for(double s:{-1.,1.}){
            const Vec hip{0.,s*.049*h,.514*h},knee{.5*s*stride+.017*h,s*.052*h,.284*h};
            const Vec ankle{s*stride,s*.052*h,.053*h};
            model.beam(hip,knee,.078*h,legs);
            model.beam(knee,ankle,.056*h,legs);
            model.box({ankle.x+.023*h,ankle.y,.028*h},{.117*h,.058*h,.052*h},0x302c28);
            const Vec shoulder{0.,s*.095*h,.763*h},elbow{-.35*s*stride,s*.124*h,.62*h};
            const Vec wrist{.034*h-.77*s*stride,s*.122*h,.482*h};
            model.beam(shoulder,elbow,.066*h,shirt);
            model.beam(elbow,wrist,.046*h,skin);
            if(s>0&&satchel)model.box({wrist.x,wrist.y,wrist.z-.094*h},{.13*h,.056*h,.155*h},0xb08a55);
        }
        g.append(model,{x,y,z},heading);
    }

    void car(double x,double y,int index)
    {
        constexpr Color paint[]={0xd8d7cc,0x41565d,0x883e35,0xcc9237,0xc6c9bd,0x222e35,0x506065,0x224e63};
        // Retain the original palette and proportions when a car is requested on its own.
        Random appearance{588087613u};
        for(int i=0;i<3*index;++i)appearance.next();
        const Color body=appearance.pick(paint);
        const double length=appearance.range(.90,1.04),height=appearance.range(.93,1.052);
        const double f=index<FirstOutbound?-1.:1.;
        const auto p=[&](double a,double b,double h){return Vec{x+a*f,y+b*length*f,.034+h*height};};
        struct Station{double y,w,z;};
        const Station deck[]={{-2.06,.694,.691},{-1.89,.821,.798},{-1.357,.847,.87},
                              {.87,.838,.816},{1.79,.793,.703},{2.046,.694,.613}};
        for(int i=0;i<5;++i){
            const auto a=deck[i],b=deck[i+1];
            g.quad(p(-a.w,a.y,a.z),p(a.w,a.y,a.z),p(b.w,b.y,b.z),p(-b.w,b.y,b.z),body);
            for(double s:{-1.,1.}){
                auto side=[&](const Station& q,double t){return p(s*q.w,q.y,.21+(q.z-.21)*t);};
                if(s>0)g.quad(side(a,0.),side(b,0.),side(b,1.),side(a,1.),body);
                else g.quad(side(b,0.),side(a,0.),side(a,1.),side(b,1.),body);
                g.beam(side(a,.83),side(b,.83),.023,0xb3baba);
            }
        }
        const Station roof[]={{-1.46,.801,.849},{-.887,.662,1.346},{-.54,.645,1.399},
                              {.479,.623,1.366},{1.221,.791,.776}};
        for(int i=0;i<4;++i){
            const auto a=roof[i],b=roof[i+1];
            g.quad(p(-a.w,a.y,a.z),p(a.w,a.y,a.z),p(b.w,b.y,b.z),p(-b.w,b.y,b.z),i==0||i==3?Glass:body);
            for(double s:{-1.,1.}){
                const Vec v0=p(s*.814,a.y,.79),v1=p(s*.814,b.y,.79);
                const Vec v2=p(s*b.w,b.y,b.z),v3=p(s*a.w,a.y,a.z);
                if(s>0)g.quad(v0,v1,v2,v3,Glass);
                else g.quad(v1,v0,v3,v2,Glass);
                g.beam(v3,v2,.048,body);
                if(i==2)g.beam(p(s*.82,-.123,.79),p(s*.638,-.123,1.379),.064,Iron);
            }
        }
        for(double s:{-1.,1.}){
            const auto end=deck[s>0?5:0];
            g.quad(p(s*end.w,end.y,.21),p(-s*end.w,end.y,.21),
                   p(-s*end.w,end.y,end.z),p(s*end.w,end.y,end.z),body);
            g.box(p(0.,end.y,.328),{1.37,.066,.098},Iron);
            g.box(p(0.,end.y+s*.056,.393),{.366,.035,.102},Stone);
            for(double u:{-1.,1.}){
                g.box(p(u*.57,end.y,.548),{.36,.092,.116},s>0?Pearl:Coral);
                g.box(p(u*.743,end.y-s*.178,.545),{.057,.314,.095},s>0?Opal:0x03f82914);
                const double axle=s*1.273;
                const Vec hub=p(u*.834,axle,.291);
                const double r=.289*height;
                for(int k=0;k<10;++k){
                    auto rim=[&](int j,double radius,double dx){
                        const double a=j*Pi*.2;
                        return Vec{hub.x+dx,hub.y+radius*std::cos(a),hub.z+radius*std::sin(a)};
                    };
                    const double depth=f*u*.056;
                    const int a=f*u>0?k:k+1,b=f*u>0?k+1:k;
                    g.quad(rim(a,r,depth),rim(a,r,-depth),rim(b,r,-depth),rim(b,r,depth),0x171c21);
                    g.quad(rim(a,r,depth),rim(b,r,depth),rim(b,r*.57,depth),rim(a,r*.57,depth),0x171c21);
                    g.triangle({hub.x+depth,hub.y,hub.z},rim(a,r*.57,depth),rim(b,r*.57,depth),0x929a99);
                }
            }
        }
        if(body==0xcc9237)g.box(p(0.,0.,1.445),{.468,.264,.15},Opal);
        paving(x,y,.039,1.607,3.779*length,0x1f292e);
    }

    void build(bool includeCars)
    {
        street();
        shop(-57.98,-52.79,5);
        shop(-52.76,-46.82,3);
        hotel(-46.64,-36.37,false);
        shop(-36.27,-30.76,4);
        shop(-30.67,-25.71,1);
        shop(-22.06,-16.54,2);
        shop(-16.47,-9.91,6);
        theatre(-2.99);
        shop(3.91,9.11,7);
        hotel(9.26,23.82,true);
        shop(27.12,32.64,12);
        shop(32.72,39.07,3);
        shop(39.18,44.34,2);
        shop(44.43,50.93,8);
        shop(51.04,57.98,5);
        railing(13.847,-57.89,-43.61,.125);
        steps(-42.);
        railing(13.847,-40.39,-20.95,.125);
        pier(-15.,true);
        railing(13.847,-9.05,4.39,.125);
        steps(6.);
        railing(13.847,7.61,25.11,.125);
        pier(29.,false);
        railing(13.847,32.89,57.89,.125);
        for(int i=0;i<15;++i){
            const double y=-55.+7.5*i;
            lamp(y);
            if(i==1||i==2||i==5||i==6||i==9||i==10||i==12||i==13)
                festoon(11.14,y,y+7.5,3.026,.574,17);
        }
        for(double y:{-51.4,-35.8,-13.4,-6.19,9.14,21.96,34.68,48.14})
            tree(y,true,rng.range(4.43,6.59));
        for(double y:{-44.89,-28.24,-20.31,2.33,29.01,40.54,54.73})
            tree(y,false,rng.range(3.06,4.16));
        for(double y:{-48.93,-39.19,-32.19,-17.26,-9.04,-2.98,6.62,15.47,26.61,38.26,51.86})
            bench(11.48,y);
        if(includeCars)for(int i=0;i<CarCount;++i){
            const Vec p=QuayCarPosition(i,0.);
            car(p.x,p.y,i);
        }
        // Preserve the original crowd independently of which car meshes were emitted.
        rng.seed=2161056146u;
        // Couples and small family groups keep the full path clear around benches and tree wells.
        for(int i=0;i<31;++i){
            const double y=-56.1+3.71*i+rng.range(-.84,.93),side=rng.next()<.5?1.:-1.;
            const double heading=side*90.+rng.range(-19.,19.);
            person(12.36+rng.range(-.123,.118),y,.105,heading);
            if(rng.next()<.68)person(13.037,y+rng.range(-.61,.61),.105,heading+rng.range(-31.,31.),i%6==2);
            if(i%3==1)person(5.82,y+.622,.105,-heading);
        }
        for(double y:{-19.28,-18.14,-16.52,-13.45,-12.71,-10.94}){
            person(17.994,y,.104,rng.range(-78.,78.));
            person(14.73,y-.21,.104,rng.range(-112.,112.));
        }
        for(int i=0;i<7;++i)person(rng.range(16.38,17.24),26.37+i*.85,.104,rng.range(-65.,73.),i==4);
    }
};
} // namespace promenade

void AddPromenade(Geometry& g)
{
    AddPromenade(g,true);
}

void AddPromenade(Geometry& g,bool includeCars)
{
    promenade::Waterfront scene{g,{}};
    scene.build(includeCars);
}

void AddQuayCar(Geometry& g,int index)
{
    if(index<0||index>=promenade::CarCount)return;
    promenade::Waterfront scene{g,{}};
    scene.car(0.,0.,index);
}

Vec QuayCarPosition(int index,double seconds)
{
    if(index<0||index>=promenade::CarCount)return {};
    // Equal speeds within each lane preserve the initial headways across the seam.
    // Keep 2.3 m at each end for the longest vehicle's overhang.
    constexpr double length=111.4;
    const bool reverse=index<promenade::FirstOutbound;
    const double y=promenade::CarStart[index]+seconds*(reverse?-5.35:5.95);
    return {reverse?7.374:9.63,y-length*std::floor((y+length*.5)/length),0.};
}
} // namespace TMQ
