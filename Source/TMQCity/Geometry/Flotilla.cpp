#include "Flotilla.h"
#include "Geometry.h"
#include "Valley.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace TMQ {
namespace flotilla {

constexpr Color White=0xe2e3da, Cream=0xc4c9c2, Steel=0x77848a, Bright=0xadb6b9;
constexpr Color Navy=0x243d49, Dark=0x242f34, Rubber=0x191e21, Tint=0x253b49;
constexpr Color Timber=0x9b7553, Vermilion=0xd6502e, Brass=0xc8964a;
constexpr double Pi=3.14159265358979323846;

// Each section describes the sheer at the deck edge. Both boats have a
// rounded transom, a parallel middle body and progressively finer entries.
struct Station { double x, freighter, cruiser, rise; };
constexpr Station Stations[]={
    {-1.,.660,.612,.043},{-.996,.752,.698,.039},{-.984,.827,.774,.032},
    {-.964,.896,.844,.024},{-.935,.950,.899,.016},{-.893,.984,.943,.009},
    {-.844,.998,.975,.003},{-.766,1.,.996,0.},{-.62,1.,1.,0.},
    {-.46,1.,1.,0.},{-.30,1.,1.,0.},{-.14,1.,1.,0.},{.02,1.,1.,0.},
    {.18,1.,.995,0.},{.34,1.,.98,0.},{.49,.998,.949,.005},
    {.612,.989,.895,.020},{.707,.965,.823,.047},{.786,.919,.714,.086},
    {.853,.832,.583,.13},{.908,.703,.423,.176},{.948,.542,.283,.209},
    {.976,.359,.166,.233},{.992,.183,.073,.248},{1.,.026,.014,.259}
};
constexpr int StationCount=int(sizeof(Stations)/sizeof(Stations[0]));
Vec mix(Vec a,Vec b,double t) {
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
struct Launch {
    Geometry& g;
    unsigned seed;
    bool cargo;
    double halfLength,halfWidth,deck;

    void block(double x,double y,double z,double w,double d,double h,Color col) {
        g.box({x,y,z+.5*h},{w,d,h},col);
    }
    void post(double x,double y,double z,double h,double radius,Color col,int n=10) {
        g.cylinder({x,y,z+h*.5},radius,h,col,n);
    }
    Vec sheer(int i,int side) const {
        const auto& s=Stations[i];
        return {s.x*halfLength,side*halfWidth*(cargo?s.freighter:s.cruiser),deck+s.rise*(cargo?1.:.78)};
    }
    Vec edge(double x,int side) const {
        for(int j=1;j<StationCount;++j) {
            const Vec a=sheer(j-1,side),b=sheer(j,side);
            if(x<=b.x)return mix(a,b,(x-a.x)/(b.x-a.x));
        }
        return sheer(StationCount-1,side);
    }
    void hull() {
        // From the flat keel through the turn of the bilge to the flared
        // shoulders. The upper strake, rubber rubbing strip and cap rail
        // have true relief, including around the stem.
        struct Section { double width, rake, z; Color finish; };
        const Color enamel=cargo?(seed%3==2?0x294c4d:Navy):White;
        const Color boot=cargo?0x863e32:0x23617a;
        const Color sole=cargo?0x63766f:Timber;
        const Color piping=cargo?0xc3cbc2:0x27748a;
        const Section shell[]={
            {.56,.155,-.36,boot},{.786,.116,-.271,boot},{.894,.091,-.151,boot},
            {.94,.069,-.050,boot},{.962,.049,.065,0x472f2c},
            {.966,.046,.086,enamel},{.986,.023,-.202,enamel},
            {.992,.013,-.164,piping},{.995,.01,-.139,enamel},
            {.998,.007,-.111,Rubber},{1.012,.004,-.093,0x303a3c},
            {1.012,.002,-.054,Rubber},{1.,0.,-.037,cargo?Steel:Cream},
            {1.002,0.,0.,sole}
        };
        constexpr int top=int(sizeof(shell)/sizeof(shell[0]))-1;
        const auto at=[&](int i,int side,int layer) {
            const auto p=sheer(i,side);
            const auto& q=shell[layer];
            const double rake=p.x>0?std::pow(p.x/halfLength,3.):(layer<3?p.x*.08:0.);
            return Vec{p.x-rake*halfLength*q.rake,p.y*q.width,layer<6?q.z:p.z+q.z};
        };
        for(int i=1;i<StationCount;++i) {
            for(int side : {-1,1}) {
                for(int k=0;k<top;++k) {
                    const Vec a=at(i-1,side,k),b=at(i,side,k);
                    const Vec c=at(i,side,k+1),d=at(i-1,side,k+1);
                    if(side>0)g.quad(a,d,c,b,shell[k].finish);
                    else g.quad(a,b,c,d,shell[k].finish);
                }
            }
            g.quad(at(i-1,-1,top),at(i,-1,top),at(i,1,top),at(i-1,1,top),sole);
            g.quad(at(i-1,1,0),at(i,1,0),at(i,-1,0),at(i-1,-1,0),boot);
        }
        for(int end : {-1,1}) {
            const int i=end>0?StationCount-1:0;
            for(int k=0;k<top;++k)
                g.quad(at(i,-end,k),at(i,end,k),at(i,end,k+1),at(i,-end,k+1),shell[k].finish);
        }
        // Slender double lifelines follow the sheer up to the bow. Leave
        // the stern ladder outboard of the centre rail.
        for(int side : {-1,1}) {
            const auto rail=[&](int j,double height) {
                auto v=sheer(j,side);
                v.y*=.966;v.x*=.991;v.z+=height;
                return v;
            };
            for(int j=0;j<StationCount;++j) {
                const double height=cargo?.362:.385;
                if((j>=6&&j<=18)||j==0||j==3||j==20||j==22||j==24)
                    g.beam(rail(j,-.009),rail(j,height),.021,cargo?Cream:Bright);
                if(j==0)continue;
                g.beam(rail(j-1,height),rail(j,height),.024,cargo?Cream:Bright);
                g.beam(rail(j-1,.178),rail(j,.178),.013,Steel);
            }
            const Vec aft=rail(0,0.);
            for(double h : {.178,cargo?.362:.385})
                g.beam({aft.x,aft.y,aft.z+h},{aft.x,0.,aft.z+h},h<.2?.013:.024,h<.2?Steel:Cream);
            const auto bow=rail(StationCount-1,0.);
            g.beam({bow.x,bow.y,bow.z+(cargo?.362:.385)},{bow.x,0.,bow.z+(cargo?.362:.385)},.023,Bright);
        }
        const auto aft=sheer(0,1);
        post(aft.x*.991,0,aft.z-.004,cargo?.366:.389,.014,Cream,8);
        // Draught ticks painted on the straight sections of both sides.
        for(int s : {-1,1})for(double x : {-.692*halfLength,.295*halfLength}) {
            for(int k=0;k<6;++k) {
                const double z=.108+.031*k;
                const auto mark=[&](double u,double h) {
                    const double t=(h-.086)/(deck-.202-.086);
                    return Vec{x+u,s*(halfWidth*(.966+.020*t)+.003),h};
                };
                const double w=k%2?.046:.083;
                g.quad(mark(0,z),mark(-s*w,z),mark(-s*w,z+.009),mark(0,z+.009),cargo?White:Navy);
            }
        }
    }
    // An elliptical-section torus. Lifebuoys use four reflective bands;
    // tyres have a dark tread and a softer shoulder.
    void ring(double x,double y,double z,double radius,double tube,bool buoy) {
        constexpr int segments=24,sides=6;
        const auto p=[&](int i,int j) {
            const double u=2*Pi*(i%segments)/segments,v=2*Pi*(j%sides)/sides;
            const double r=radius+tube*std::cos(v);
            return Vec{x+r*std::cos(u),y+tube*std::sin(v)*(buoy?.84:1.19),z+r*std::sin(u)};
        };
        for(int i=0;i<segments;++i)for(int j=0;j<sides;++j) {
            const Color col=buoy?(i%6==0?White:Vermilion):(j==0||j==5?Rubber:0x282e30);
            g.quad(p(i,j),p(i,j+1),p(i+1,j+1),p(i+1,j),col);
        }
    }
    void fenders() {
        for(int s : {-1,1})for(double t : {-.645,-.047,.533}) {
            const double x=t*halfLength;
            const Vec top=edge(x,s);
            const double y=top.y+s*.047,z=top.z-.261;
            ring(x,y,z,.134,.051,false);
            for(int k : {-1,1})
                g.beam({x+k*.10,top.y*.956,top.z+.024},{x+k*.042,y+s*.052,z+.128},.016,0x937c5a);
        }
    }
    using Loop=std::array<Vec,8>;
    Loop surround(double rear,double front,double w,double cut,double z) const {
        return {{{rear,-w+cut,z},{rear+cut,-w,z},{front-cut,-w,z},{front,-w+cut,z},
                 {front,w-cut,z},{front-cut,w,z},{rear+cut,w,z},{rear,w-cut,z}}};
    }
    void join(const Loop& a,const Loop& b,Color col) {
        for(int i=0;i<8;++i)g.quad(a[i],a[(i+1)%8],b[(i+1)%8],b[i],col);
    }
    void lid(const Loop& line,Color col,bool reverse=false) {
        const Vec p=mix(line[0],line[4],.5);
        for(int i=0;i<8;++i) {
            if(reverse)g.triangle(p,line[(i+1)%8],line[i],col);
            else g.triangle(p,line[i],line[(i+1)%8],col);
        }
    }
    void wheelhouse(double x,double length,double width,double base,double height) {
        const double roof=base+height;
        const double rear=x-.5*length,front=x+.5*length,w=.5*width;
        const auto heel=surround(rear+.025,front-.036,w-.026,.146,base);
        const auto sill=surround(rear,front,w,.156,base+height*.36);
        const auto glass=surround(rear+.016,front-.014,w-.014,.157,base+height*.395);
        const auto head=surround(rear-.042,front+.094,w+.012,.178,roof-.055);
        const auto brow=surround(rear-.062,front+.115,w+.034,.179,roof);
        join(heel,sill,White);join(sill,glass,Cream);join(head,brow,White);
        for(int i=0;i<8;++i) {
            const int next=(i+1)%8;
            const int count=i%2==0?1:(i==1||i==5)?(cargo?3:5):4;
            const auto p=[&](double u,double h){
                return mix(mix(glass[i],glass[next],u),mix(head[i],head[next],u),h);
            };
            for(int j=0;j<count;++j) {
                const auto panel=[&](double a,double b,double lo,double hi,Color col){
                    a=(a+j)/count;b=(b+j)/count;
                    g.quad(p(a,lo),p(b,lo),p(b,hi),p(a,hi),col);
                };
                const double l=i%2==0?.094:.042;
                panel(0.,l,0.,1.,White);panel(1.-l,1.,0.,1.,White);
                panel(l,l+.028,0.,1.,Dark);panel(1.-l-.028,1.-l,0.,1.,Dark);
                panel(l+.028,1.-l-.028,0.,.031,Dark);
                panel(l+.028,1.-l-.028,.968,1.,Dark);
                panel(l+.028,1.-l-.028,.031,.968,i==3?0x314e60:i%2==0?0x3c5766:Tint);
                if(i==3) {
                    auto wiper=[&](double t,double v){
                        Vec a=p((j+t)/count,v);a.x+=.012;return a;
                    };
                    g.beam(wiper(.55,.995),wiper(.27,.25),.014,Dark);
                    g.beam(wiper(.22,.115),wiper(.47,.72),.018,Rubber);
                }
            }
        }
        // Overhanging rolled visor with a shaded underside, dark drip lip
        // and an inset non-slip roof. The front windscreen leans outward.
        const auto fascia=surround(rear-.152,front+.248,w+.119,.219,roof+.006);
        const auto rim=surround(rear-.159,front+.257,w+.125,.221,roof+.07);
        const auto cap=surround(rear-.139,front+.227,w+.105,.205,roof+.103);
        const auto inset=surround(rear-.079,front+.152,w+.044,.176,roof+.108);
        join(brow,fascia,Cream);join(fascia,rim,White);join(rim,cap,cargo?Navy:Steel);
        join(cap,inset,White);lid(inset,cargo?0x637a7b:0xd4d9d3);
        const double top=roof+.11,mx=rear+length*.34;
        post(mx,0,top,.068,.114,Steel);
        g.cylinder({mx,0,top+.349},.044,.584,White,10,.025);
        for(int side : {-1,1}) {
            g.beam({mx-.099,side*.248,top},{mx,0,top+.39},.022,Steel);
            const double y=side*(w-.016);
            block(front-.13,y,top,.184,.103,.042,Navy);
            post(front-.105,y,top+.042,.061,.04,side>0?0x368d65:0xc43a2a);
            post(front-.105,y,top+.103,.013,.043,Dark);
        }
        block(mx,0,top+.451,.068,.63,.026,Steel);
        post(mx,0,top+.639,.081,.039,0xfff4d9,8);
        post(mx,0,top+.720,.026,.044,Steel,8);
        g.beam({mx,-.274,top+.463},{mx-.042,-.274,top+.918},.012,Dark);
        // A scanner and low ventilator distinguish the roof silhouette.
        post(front-.37,.042,top,.075,.091,Steel);
        post(front-.37,.042,top+.075,.092,.127,White,14);
        block(front-.37,.042,top+.168,.085,.718,.053,White);
        block(mx-.148,.452,top,.35,.31,.081,Cream);
        for(int j=-2;j<=2;++j)block(mx-.148+.055*j,.452,top+.081,.024,.238,.008,Steel);
    }
    void numbers() {
        // Home port code and numeric registration on the transom.
        const double x=-halfLength-.005,z=cargo?.291:.161;
        const double k=cargo?.151:.098;
        const auto line=[&](double a,double b,double c,double d) {
            g.beam({x,k*(a-2.16),z+k*b},{x,k*(c-2.16),z+k*d},k*.113,cargo?White:Navy);
        };
        line(0,1,.32,0);line(.32,0,.64,1);
        line(.86,0,1.18,1);line(1.18,1,1.50,0);line(1,.39,1.36,.39);
        line(1.77,.48,2.16,.48);
        constexpr unsigned digits[]={63,6,91,79,102,109,125,7,127,111};
        constexpr double strokes[][4]={{0,1,.60,1},{.60,1,.60,.5},{.60,.5,.60,0},{.60,0,0,0},
                                        {0,0,0,.5},{0,.5,0,1},{0,.5,.60,.5}};
        for(int j=0;j<2;++j) {
            const unsigned n=j==0?2:(seed+1)%10;
            for(int b=0;b<7;++b)if(digits[n]&(1u<<b)) {
                const auto& v=strokes[b];
                const double y=2.52+.89*j;
                line(y+v[0],v[1],y+v[2],v[3]);
            }
        }
    }
    void bitt(double x,double y,double z) {
        block(x,y,z-.017,.266,.137,.044,Dark);
        for(int t : {-1,1}) {
            post(x+t*.074,y,z+.027,.095,.039,Steel,8);
            post(x+t*.074,y,z+.122,.023,.052,Dark,8);
        }
    }
    void foredeck() {
        const double x=cargo?3.434:2.321;
        const double h=edge(x,1).z;
        for(int s : {-1,1})bitt(x,s*(cargo?.628:.461),h);
        if(cargo) {
            // Horizontal anchor windlass on a welded foundation, twin
            // drums and chain running forward to the roller fairleads.
            block(x,0,h-.036,.45,.77,.102,0x415557);
            for(int s : {-1,1}) {
                const double y=s*.21;
                block(x,y,h+.057,.237,.255,.134,Steel);
                for(int j=0;j<12;++j) {
                    const auto end=[&](int i,double v,double r) {
                        const double a=2*Pi*(i%12)/12.;
                        return Vec{x+r*std::sin(a),v,h+.19+r*std::cos(a)};
                    };
                    g.quad(end(j,y-.096,.109),end(j+1,y-.096,.109),
                           end(j+1,y+.096,.109),end(j,y+.096,.109),0x665a48);
                    for(int side : {-1,1}) {
                        const double v=y+side*.096;
                        g.triangle(end(j,v,.137),end(j+side,v,.137),end(0,v,0.),Dark);
                    }
                }
                const auto lead=edge(3.991,s);
                post(3.991,y,lead.z-.01,.059,.073,Steel);
                g.beam({x,y,h+.295},{3.991,y,lead.z+.056},.032,Dark);
            }
        }
        const double fx=halfLength*.95,base=edge(fx,1).z;
        post(fx,0,base-.016,.073,.08,Steel);
        post(fx,0,base+.056,cargo?.556:.355,.018,Bright);
        post(fx,0,base+(cargo?.61:.409),.039,.03,White);
    }
    void engineRoom() {
        const double rear=-3.59,front=-1.643,w=.947;
        const double roof=deck+.681;
        const auto lower=surround(rear,front,w,.132,deck);
        const auto skirting=surround(rear,front,w,.132,deck+.069);
        const auto upper=surround(rear,front,w,.132,roof-.046);
        const auto trim=surround(rear-.036,front+.026,w+.069,.149,roof-.036);
        const auto landing=surround(rear-.036,front+.026,w+.069,.149,roof);
        join(lower,skirting,Navy);join(skirting,upper,White);
        join(upper,trim,Steel);join(trim,landing,Cream);lid(landing,0x53696a);
        for(int s : {-1,1}) {
            const double y=s*w;
            // Paired recessed engine intakes with overlapping louvres.
            for(double x : {-3.102,-2.576}) {
                block(x,y,deck+.172,.449,.038,.291,Steel);
                block(x,y+s*.023,deck+.187,.42,.015,.261,Dark);
                for(int i=0;i<6;++i)
                    block(x,y+s*.038,deck+.201+i*.041,.425,.027,.014,0x788889);
            }
            block(-2.052,y+s*.018,deck+.079,.415,.036,.477,Cream);
            block(-2.052,y+s*.039,deck+.097,.372,.015,.442,White);
            ring(-2.045,y+s*.103,deck+.33,.143,.042,true);
            g.beam({-2.179,y+s*.071,deck+.512},{-1.911,y+s*.071,deck+.512},.018,Steel);
            // Recessed side passage and the handrail above the air grilles.
            g.beam({-3.413,y+s*.043,roof-.115},{-2.322,y+s*.043,roof-.115},.021,Steel);
            for(double px : {-3.398,-2.335})
                g.beam({px,y,roof-.115},{px,y+s*.051,roof-.115},.02,Steel);
        }
        // Seal, raised plate, hinges and round scuttle of the aft door.
        const double cy=.008;
        block(rear-.011,cy,deck+.059,.029,.379,.551,Steel);
        block(rear-.029,cy,deck+.078,.021,.338,.515,Cream);
        block(rear-.043,cy,deck+.097,.014,.302,.479,White);
        for(double z : {.173,.478})block(rear-.059,cy-.17,deck+z,.026,.038,.079,Steel);
        block(rear-.061,cy+.121,deck+.292,.033,.088,.027,Dark);
        const auto port=[&](double r,int j,double depth) {
            const double a=-2*Pi*(j%16)/16.;
            return Vec{rear-depth,cy+r*std::cos(a),deck+.436+r*std::sin(a)};
        };
        for(int j=0;j<16;++j) {
            g.quad(port(.10,j,.052),port(.10,j+1,.052),port(.081,j+1,.066),port(.081,j,.066),Steel);
            g.triangle(port(.081,j,.066),port(.081,j+1,.066),port(0,0,.066),Tint);
        }
        // Boarding ladder, grab rails and a ventilated exhaust casing.
        for(double y : {.432,.668}) {
            g.beam({-3.703,y,deck+.052},{-3.703,y,roof+.201},.021,Bright);
            g.beam({-3.703,y,roof+.201},{-3.555,y,roof+.201},.021,Bright);
            g.beam({-3.555,y,roof+.201},{-3.555,y,roof-.005},.021,Bright);
            for(double h : {deck+.128,roof-.096})
                g.beam({-3.703,y,h},{rear,y,h},.022,Steel);
        }
        for(int i=0;i<5;++i)g.beam({-3.703,.432,deck+.118+i*.126},{-3.703,.668,deck+.118+i*.126},.021,Steel);
        const double x=-3.793,y=-.569;
        block(x,y,deck,.296,.361,.365,0x4e6466);
        post(x,y,deck+.354,1.092,.124,Navy,14);
        for(double h : {.481,1.108,1.359})post(x,y,deck+h,.046,.135,Steel,14);
        post(x,y,deck+1.446,.139,.124,0xb84c30,14);
        post(x,y,deck+1.585,.061,.124,Dark,14);
        post(x,y,deck+1.646,.102,.091,Rubber,12);
        post(x,y,deck+1.748,.018,.106,0x414a4c,12);
        post(x,y,deck+1.766,.005,.079,0x13191a,12);
        g.beam({x,y,deck+1.127},{-3.28,y,deck+1.127},.043,Steel);
    }
    void container(double x,double y,double bottom,Color paint,bool forward) {
        constexpr double a=1.063,w=.461,h=.918;
        const double z0=bottom+.049,z1=bottom+h-.049;
        const Color shade=paint-0x0a0908,band=paint+0x0d0b09;
        // Trapezoidal steel folds continue across the shallow roof. They
        // share vertices with adjacent troughs instead of overlapping boxes.
        constexpr double dist[]={0.,.19,.325,.675,.81,1.};
        constexpr double depth[]={0.,0.,1.,1.,0.,0.};
        constexpr int folds=14;
        for(int j=0;j<folds;++j) {
            for(int k=0;k<5;++k) {
                const auto px=[&](int m){return x+(a-.036)*(2.*(j+dist[m])/folds-1.);};
                const Color tint=k==0||k==4?shade:paint;
                for(int s : {-1,1}) {
                    const auto wall=[&](int m,double z){
                        return Vec{px(m),y+s*(w-.021+.023*depth[m]),z};
                    };
                    const int l=s>0?k+1:k,r=s>0?k:k+1;
                    g.quad(wall(l,z0),wall(r,z0),wall(r,z1),wall(l,z1),tint);
                }
                const auto cap=[&](int m,int side){
                    return Vec{px(m),y+side*(w-.023),bottom+h-.017+.013*depth[m]};
                };
                g.quad(cap(k,-1),cap(k+1,-1),cap(k+1,1),cap(k,1),k==2?band:paint);
            }
        }
        for(int s : {-1,1}) {
            const double side=y+s*(w-.019);
            for(double z : {bottom,z1})
                block(x,side,z,2*a-.021,.065,.049,band);
            for(int end : {-1,1}) {
                const double corner=x+end*(a-.024);
                block(corner,side,z0,.069,.071,z1-z0,band);
                for(double z : {bottom,bottom+h-.057})
                    block(corner,side,z,.078,.082,.057,0x636863);
                block(corner,side,bottom+h,.042,.018,.004,0x323939);
            }
            // An inspection plate and a small yellow handling placard.
            block(x+(forward?1:-1)*.843,y+s*(w+.004),z1-.177,.196,.008,.125,Cream);
            for(int line=0;line<3;++line)
                block(x+(forward?1:-1)*.843,y+s*(w+.009),z1-.151+.031*line,.149,.004,.011,Dark);
            const double u=x+(forward?1:-1)*.603,v=y+s*(w+.007),z=z1-.119;
            g.quad({u,v,z-.061},{u-s*.061,v,z},{u,v,z+.061},{u+s*.061,v,z},0xd9ab44);
        }
        const int end=forward?1:-1;
        const double door=x+end*a;
        block(x-end*(a-.021),y,bottom,.041,2*w-.032,h,shade);
        block(door-end*.021,y,bottom,.041,2*w-.032,h,Dark);
        for(int s : {-1,1}) {
            const double cy=y+s*.216;
            block(door+end*.004,cy,z0,.017,.414,z1-z0,paint);
            for(double dz : {.057,.716})block(door+end*.017,cy,z0+dz,.027,.415,.044,band);
            for(int t : {-1,1}) {
                const double cy2=cy+t*.117;
                block(door+end*.031,cy2,z0-.019,.025,.021,z1-z0+.038,Steel);
                for(double dz : {.037,.692})block(door+end*.036,cy2,z0+dz,.027,.052,.047,Bright);
                block(door+end*.051,cy2-.045*s,z0+.309,.022,.115,.021,Bright);
            }
        }
    }
    void freighter() {
        engineRoom();
        wheelhouse(-2.575,1.555,1.68,deck+.681,.829);
        fenders();
        for(int side : {-1,1})bitt(-4.042,side*.649,edge(-4.042,side).z);
        constexpr Color palette[]={0xa3523a,0x365d74,0x55766d,0xb57c37,0x963f32,0x9caba6};
        block(.692,0,deck,4.539,2.048,.104,0x414f50);
        for(int s : {-1,1}) {
            block(.692,s*1.018,deck+.093,4.572,.053,.065,Steel);
            for(int i=0;i<2;++i) {
                const double x=-.445+i*2.273,y=s*.498;
                container(x,y,deck+.104,palette[(seed*2+i*2+(s==1?1:0))%6u],i==1);
            }
        }
    }
    void cruiser() {
        wheelhouse(-.067,2.661,1.626,deck,.894);
        // A cambered canvas sunshade sits on four tubular uprights. The
        // aft seating well remains open to the river on all three sides.
        const Color fabric=seed%3?0x356778:0xb58b52;
        for(int s : {-1,1}) {
            for(double x : {-2.753,-1.584})
                g.beam({x,s*.732,edge(x,s).z},{x,s*.766,deck+.935},.025,Bright);
            block(-2.125,s*.657,deck,1.032,.291,.192,Cream);
            block(-2.125,s*.657,deck+.192,1.048,.30,.078,0x52797d);
            block(-2.125,s*.787,deck+.257,1.047,.069,.181,0x456b75);
            for(int i=0;i<3;++i)
                block(-2.436+.312*i,s*.808,deck+.079,.234,.018,.078,Navy);
            ring(-.998,s*.872,deck+.244,.139,.037,true);
        }
        const auto canopy=[&](int i,double x){
            const double t=i/4.-1.;
            return Vec{x,.842*t,deck+.928+.104*(1.-t*t)};
        };
        for(int i=0;i<8;++i) {
            const Vec a=canopy(i,-2.845),b=canopy(i,-1.449);
            const Vec c=canopy(i+1,-1.449),d=canopy(i+1,-2.845);
            g.quad(a,b,c,d,fabric);g.quad(d,c,b,a,0x435c5c);
            for(double x : {-2.845,-1.449})g.beam(canopy(i,x),canopy(i+1,x),.026,Bright);
        }
        for(int i : {0,8})g.beam(canopy(i,-2.845),canopy(i,-1.449),.037,fabric);
        // Raised hatch with a gasket, recessed smoked glass and hinges.
        const auto tray=surround(1.39,2.154,.564,.125,deck+.008);
        const auto coaming=surround(1.421,2.135,.537,.118,deck+.169);
        const auto frame=surround(1.479,2.076,.484,.106,deck+.187);
        join(tray,coaming,White);join(coaming,frame,Steel);lid(frame,0x314e60);
        for(int s : {-1,1})block(1.443,s*.27,deck+.177,.046,.127,.027,Bright);
        for(int i=-4;i<=4;++i)
            block(-2.213,i*.103,deck+.031,1.343,.094,.017,i%2?0xb18c65:0xa9845d);
    }
};
} // namespace flotilla

void AddRiverBoat(Geometry& geometry,int seed) {
    const auto size=RiverBoatDimensions(seed);
    const bool cargo=(seed&1)==0;
    flotilla::Launch boat{geometry,static_cast<unsigned>(seed),cargo,
                          size.halfLength,size.halfWidth,size.deck};
    boat.hull();
    boat.numbers();
    boat.foredeck();
    if(cargo)boat.freighter();else boat.cruiser();
}

namespace flotilla {
constexpr double TurnRadius = 7.8;
constexpr double TurnLength = TurnRadius * 3.14159265358979323846;
double loopLength(double lo, double hi) { return 2*(hi-lo-2*TurnRadius+TurnLength); }
}

void RiverTraffic::rebuild(const std::vector<Building>& buildings) {
    using namespace flotilla;
    std::vector<int> rows;
    for (const auto& b : buildings) if (b.type == "bridge") rows.push_back(b.z);
    std::sort(rows.begin(),rows.end());
    rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
    if (!routes.empty() && rows == crossings) return;
    crossings = std::move(rows);

    // A bridge spans five metres on either side of its centre line. Nine more
    // metres leave room for the longest hull and its entire visible wake.
    struct Reach { double lo, hi; int boats = 0; };
    std::vector<Reach> reaches;
    const double limit = (MapRadius + 9) * 10.;
    double start = -limit;
    auto add = [&](double end) {
        if (end-start >= 26.) reaches.push_back({start,end});
    };
    for (int row : crossings) {
        add(row*10.-14.);
        start = row*10.+14.;
    }
    add(limit);
    routes.clear();
    if (!reaches.empty()) {
        for (int i=0; i<5; ++i) {
            auto best = std::max_element(reaches.begin(),reaches.end(),[](const Reach& a, const Reach& b) {
                return (a.hi-a.lo)/(a.boats+1) < (b.hi-b.lo)/(b.boats+1);
            });
            ++best->boats;
        }
    }
    for (const auto& reach : reaches) {
        const double length = loopLength(reach.lo,reach.hi);
        const double middle = (reach.lo+reach.hi)*.5;
        const double initial = reach.lo < 0 && reach.hi > 0 && std::abs(middle)<40.
            ? std::clamp(-reach.lo-TurnRadius,0.,reach.hi-reach.lo-2*TurnRadius)
            : middle<0 ? std::max(0.,reach.hi-reach.lo-2*TurnRadius-27.) : length-TurnLength*.5;
        for (int i=0; i<reach.boats; ++i)
            routes.push_back({reach.lo,reach.hi,initial+i*length/reach.boats});
    }
    poses.resize(routes.size());
    update(0);
}

void RiverTraffic::update(double dt) {
    using namespace flotilla;
    for (std::size_t i=0; i<routes.size(); ++i) {
        auto& route = routes[i];
        const double length = loopLength(route.lo,route.hi);
        route.position = std::fmod(route.position+std::max(0.,dt)*2.3,length);
        const double straight = route.hi-route.lo-2*TurnRadius;
        const bool returning = route.position >= length*.5;
        const double s = route.position - (returning ? length*.5 : 0.);
        const double sign = returning ? -1. : 1.;
        double lateral, y, dx, dy;
        if (s < straight) {
            lateral = sign*TurnRadius;
            y = returning ? route.hi-TurnRadius-s : route.lo+TurnRadius+s;
            dx = 0;
            dy = sign;
        } else {
            const double angle = (s-straight)/TurnRadius;
            lateral = sign*TurnRadius*std::cos(angle);
            y = (returning ? route.lo+TurnRadius : route.hi-TurnRadius) + sign*TurnRadius*std::sin(angle);
            dx = -sign*std::sin(angle);
            dy = sign*std::cos(angle);
        }
        dx += dy*(RiverCenter(y+.1)-RiverCenter(y-.1))*5.;
        poses[i] = {RiverCenter(y)+lateral,y,std::atan2(dy,dx)*57.29577951308232,int(i)};
    }
}
}
