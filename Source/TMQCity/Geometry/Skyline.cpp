#include "Skyline.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace TMQ {
namespace skyline {

constexpr Color Room=0x02000000u, Led=0x03000000u;
constexpr double Pi=3.14159265358979323846;

// u runs right along the quay in the west-facing view. t is perpendicular
// to the quay and increases towards the river. The slight changes in yaw
// follow the side streets and expose different sides of adjacent towers.
struct Plan {
    double u,t;
};
struct Footprint {
    double u,t,width,depth;
};
enum Kind { Arcade, Hotel, Suites, Ribbon, Screen, Terraces, Oval, Lantern, Spandrel };
struct Site {
    double distance,along,width,depth,height,angle;
    Kind kind;
    int theme;
    const char* name=nullptr;
};
struct Palette {
    Color pier,glass,slab,accent,edge;
};
// The individual panes supply most of the colour. Only a few select roofs
// and lines on the elevations use the higher-output LED material.
constexpr Palette finishes[]={
    {0x929ba3,0x21394d,0x6c7c88,0x71ccee,0x9bc0ce},
    {0xd5c2a3,0x3a424d,0xb3a287,0xffbd64,0xf4c787},
    {0x4a6175,0x182e43,0x364f64,0x5eaded,0x99c9dd},
    {0x657078,0x2d3946,0x51606a,0xe67652,0xf1b493},
    {0xa1aaac,0x273d4f,0x76828a,0xa2ceeb,0xe2e4d8},
    {0x61596a,0x272d42,0x4d4d61,0xd35286,0xe88bb2},
    {0x657e83,0x213e4b,0x466171,0x5ac4cb,0xa1d6d7},
    {0xc1b6aa,0x353b49,0x8e8981,0xf29751,0xffd797},
    {0x767177,0x2c354c,0x535568,0x838fef,0xb2b7e5}
};
Color tint(Color a,Color b,double t) {
    Color out=0;
    for(int shift:{0,8,16}) {
        const double x=(a>>shift)&255u,y=(b>>shift)&255u;
        out|=static_cast<Color>(std::clamp(x+(y-x)*t,0.,255.))<<shift;
    }
    return out;
}
struct Street {
    Geometry& g;
    const Site& site;
    const Palette& colors;
    double co,si;
    std::uint32_t state;
    Street(Geometry& mesh,const Site& plot,std::uint32_t seed):
        g(mesh),site(plot),colors(finishes[plot.theme]),
        co(std::cos(plot.angle*Pi/180)),si(std::sin(plot.angle*Pi/180)),state(seed) {}
    std::uint32_t next() {
        state=state*1664525u+1013904223u;
        return state>>8;
    }
    double unit() { return next()/16777216.; }
    Vec point(double u,double t,double z) const {
        return {-site.distance+t*co+u*si,-site.along+t*si-u*co,z};
    }
    void mass(double u,double t,double z,double width,double depth,double h,Color color) {
        g.box(point(u,t,z+h*.5),{depth,width,h},color,site.angle);
    }
    struct Front {
        Street& street;
        double u,t,du,dt,len;
        Front(Street& owner,Plan start,Plan end):street(owner),u(start.u),t(start.t),
            du(end.u-start.u),dt(end.t-start.t),len(std::hypot(du,dt)) {
            du/=len; dt/=len;
        }
        Vec at(double a,double z,double offset) const {
            return street.point(u+du*a-dt*offset,t+dt*a+du*offset,z);
        }
        bool visible() const {
            const Vec a=at(0,0,0),b=at(0,0,1);
            return (64.-a.x)*(b.x-a.x)-a.y*(b.y-a.y)>.7;
        }
        void pane(double a,double b,double lo,double hi,double inset,Color col) const {
            street.g.quad(at(a,lo,inset),at(a,hi,inset),at(b,hi,inset),at(b,lo,inset),col);
        }
        // Real slab lips catch the light at the corners of hotel balconies.
        void sill(double z,double depth,double thickness,Color col) const {
            pane(0,len,z-thickness,z,depth,col);
            street.g.quad(at(0,z,0),at(len,z,0),at(len,z,depth),at(0,z,depth),col);
        }
    };

    // A compact single-stroke typeface for the small rooftop place names.
    // Work on the actual face plane, including roofs on rotated blocks.
    void sign(const Front& f,double base,double height,Color color) {
        const char* words=site.name;
        if(!words) return;
        int count=0;
        while(words[count]) ++count;
        const double size=std::min(height,(f.len-.46)/(.78*count));
        for(int i=0;i<count;++i) {
            const double left=(f.len-size*(count*.78-.21))*.5+i*size*.78;
            auto stroke=[&](double x0,double y0,double x1,double y1) {
                const double x=left+x0*size*.095,z=base+y0*size*.125;
                const double dx=(x1-x0)*size*.095,dz=(y1-y0)*size*.125;
                const double scale=size*.056/std::hypot(dx,dz),a=dz*scale,b=-dx*scale;
                const auto p=[&](double t,double s) {return f.at(x+dx*t+s*a,z+dz*t+s*b,.087);};
                g.quad(p(-scale*.5,1),p(-scale*.5,-1),p(1+scale*.5,-1),p(1+scale*.5,1),color);
            };
            const auto path=[&](const char* seq) {
                for(const char* q=seq;q[2];q+=2) stroke(q[0]-'0',q[1]-'0',q[2]-'0',q[3]-'0');
            };
            switch(words[i]) {
                case 'A':path("003860");path("1353");break;
                case 'B':path("000848675404");path("5453614000");break;
                case 'C':path("6758180701105061");break;
                case 'E':path("68080060");path("0454");break;
                case 'G':path("67581807011050616434");break;
                case 'H':path("0008");path("0464");path("6068");break;
                case 'I':path("3038");break;
                case 'L':path("080060");break;
                case 'M':path("0008336860");break;
                case 'N':path("00086068");break;
                case 'O':path("100107185867615010");break;
                case 'P':path("00085867655404");break;
                case 'R':path("00085867655404");path("3460");break;
                case 'S':path("675818070514546361401000");break;
                case 'T':path("0868");path("3830");break;
                case 'U':path("080110506168");break;
                case 'V':path("083068");break;
                case 'Y':path("083468");path("3430");break;
                default:break;
            }
        }
    }

    Color glazing(bool lit,bool warm,Color dark,double occupied) {
        if(!lit) return tint(dark,unit()<.18?0x7295a7:0x0a1928,.07+unit()*.22);
        constexpr Color amber[]={0xf4cc90,0xe1b578,0xefce9e,0xffebc2,0xffb860,0xe5ad69};
        constexpr Color sky[]={0x9bbfd4,0x96c7de,0xc5d9dc,0xbbcacc,0xe5dfca,0xbfe2eb};
        const Color lamp=warm?amber[next()%6]:sky[next()%6];
        // Dim curtains and the occasional bright task lamp break up runs
        // of occupied rooms without turning every elevation into confetti.
        const double power=(unit()<.11?.98:.56+unit()*.31)*occupied;
        return Room|tint(0x192838,lamp,power);
    }

    void elevation(const Front& f,double base,double top,Kind kind,int floors,bool narrow) {
        const bool home=kind==Suites || kind==Hotel || kind==Arcade;
        const bool bands=kind==Ribbon || kind==Terraces || kind==Oval;
        const bool detailed=site.distance<88.;
        const double floor=(top-base)/floors;
        const double module=kind==Arcade?.865:home?.716:kind==Screen?.547:.606;
        const int bays=std::max(1,int(f.len/module+.5));
        const double pitch=f.len/bays;
        const double ambient=kind==Arcade?.67:home?.38:kind==Screen?.27:.31;
        const double warmth=kind==Arcade?.87:home?.74:site.theme==1?.65:.31;
        const bool gallery=kind==Suites || kind==Hotel;
        const Color surround=home?colors.pier:tint(colors.glass,colors.pier,.28);
        f.pane(0,f.len,base,top,0,surround);
        for(int row=0;row<floors;++row) {
            const double low=base+row*floor,high=low+floor;
            const double progress=low/site.height;
            const bool lounge=row==0 || (row==floors-1 && kind==Hotel);
            const bool technical=!home && row>0 && row%13==0;
            const double chance=technical?.025:lounge?.78:ambient*(.47+unit()*.97);
            const double intensity=site.distance>90?.81:1.;
            const Color dark=tint(colors.glass,0x6893ab,.033+progress*.227+unit()*.075);
            const double bottom=low+floor*(home?.208:.113),head=high-floor*(home?.169:.107);
            if(home) f.pane(.012,f.len-.012,bottom-.028,head+.028,.016,0x3a434a);
            bool warm=unit()<warmth,on=unit()<chance;
            for(int k=0;k<bays;++k) {
                if(k==0 || home || unit()<.49) {
                    on=unit()<chance;
                    warm=unit()<warmth;
                }
                const double w=pitch*(kind==Arcade?.65:gallery?.762:bands?.919:.858);
                const double a=(k+.5)*pitch-w*.5;
                const Color color=glazing(on,warm,dark,intensity);
                f.pane(a,a+w,bottom,head,.035,color);
                if(on && detailed && !narrow && w>.38 && unit()<.32) {
                    const double gap=.12+unit()*.26;
                    f.pane(a,a+w*gap,bottom,head,.043,tint(dark,0x9d8a78,.48));
                }
            }
            if(gallery && !narrow) {
                const double reach=kind==Suites?.157:.094;
                f.sill(low+.089,reach,.077,colors.slab);
                f.pane(0,f.len,low+.096,low+.227,reach-.013,tint(dark,colors.slab,.42));
                f.pane(0,f.len,low+.226,low+.258,reach,colors.pier);
            } else if(bands || kind==Spandrel) {
                const bool trim=(kind==Ribbon && row%4==0) || (kind==Terraces && row==floors-1);
                f.pane(0,f.len,high-.067,high,.062,trim?Room|tint(colors.edge,0x385167,.41):colors.slab);
            }
            if(lounge && kind!=Oval) f.pane(0,f.len,high-.057,high,.072,Room|tint(colors.edge,0x997850,.36));
        }
        if(narrow) return;
        if(kind==Screen || kind==Lantern || kind==Spandrel || home) {
            const int step=kind==Screen?2:kind==Suites?3:kind==Hotel?4:kind==Arcade?2:5;
            for(int j=0;j<=bays;j+=step) {
                const double center=std::clamp(j*pitch,.061,f.len-.061);
                const double half=home?.058:.036;
                f.pane(center-half,center+half,base,top,home?.167:.083,colors.pier);
                if(kind==Screen && site.distance<85. && j%4==0) {
                    // Fins fade from indigo at street level into the roof wash.
                    for(int k=0;k<7;++k) {
                        const double strip=(top-base)/7;
                        const Color col=tint(0x383c76,colors.accent,.18+k*.119);
                        f.pane(center-.027,center+.027,base+k*strip,base+(k+1)*strip,.091,Room|col);
                    }
                }
            }
        }
    }

    void section(Footprint shape,double base,double top,Kind kind) {
        const double w=shape.width*.5,d=shape.depth*.5;
        const double chamfer=kind==Terraces?.66:kind==Lantern?.89:kind==Screen?.37:0.;
        std::array<Plan,20> corners{};
        int n=0;
        auto add=[&](double u,double t) { corners[n++]={shape.u+u,shape.t+t}; };
        if(kind==Oval) {
            for(int k=0;k<20;++k) {
                const double a=(k-.5)*Pi/10;
                add(w*std::sin(a),d*std::cos(a));
            }
        } else {
            add(-w+chamfer,d);add(w-chamfer,d);
            if(chamfer) add(w,d-chamfer);
            add(w,-d+chamfer);
            if(chamfer) add(w-chamfer,-d);
            add(-w+chamfer,-d);
            if(chamfer) add(-w,-d+chamfer);
            add(-w,d-chamfer);
            if(!chamfer) --n;
        }
        const double storey=kind==Arcade?1.107:kind==Hotel?.873:kind==Suites?.897:.963;
        const int floors=std::max(1,int((top-base)/storey+.5));
        const Vec center=point(shape.u,shape.t,top);
        for(int k=0;k<n;++k) {
            const Front f{*this,corners[k],corners[(k+1)%n]};
            const bool narrow=f.len<1.75;
            if(f.visible()) {
                elevation(f,base,top,kind,floors,narrow);
                f.sill(top+.038,.102,.123,colors.slab);
                if(kind==Lantern || kind==Oval || kind==Terraces)
                    f.pane(0,f.len,top-.092,top-.023,.117,Room|colors.edge);
            } else f.pane(0,f.len,base,top,0,colors.slab);
            g.triangle(center,f.at(f.len,top,0),f.at(0,top,0),0x626d70);
        }
    }

    void roof(Footprint plan,double z);
    void build();
};

void Street::roof(Footprint plan,double z) {
    const double w=plan.width,d=plan.depth,u=plan.u,t=plan.t;
    const bool square=site.kind!=Oval;
    const bool grand=site.kind==Lantern;
    const bool signboard=site.name!=nullptr;
    const bool beacon=site.height>22. && next()%3!=0;
    const double capH=signboard?1.23:grand?1.74:.411+unit()*.717;
    const double capW=w*(signboard?.746:grand?.672:.294+unit()*.326);
    const double capD=d*(grand?.67:signboard?.51:.37);
    const double capU=u+(signboard || grand?0:(unit()-.5)*w*.21);
    const double capT=t+(signboard && square?d*.157:-.123);
    const double nearEdge=capT+capD*.5;
    const Color cap=signboard?0x303a47:grand?colors.glass:tint(colors.slab,0x666863,.34);
    mass(capU,capT,z,capW,capD,capH,cap);
    mass(capU,capT,z+capH,capW+.117,capD+.115,.102,colors.slab);
    const Front face{*this,{capU-capW*.5,nearEdge},{capU+capW*.5,nearEdge}};
    if(signboard) {
        sign(face,z+.271,.632,Led|colors.accent);
        face.pane(0,capW,z+.029,z+.099,.102,Room|colors.edge);
    } else if(grand) {
        for(int j=0;j<9;++j) {
            const double pitch=capW/9.;
            face.pane(j*pitch+.065,(j+1)*pitch-.065,z+.172,z+capH-.146,.023,
                      j%3?Room|tint(colors.edge,0x294256,.54):colors.pier);
        }
    } else {
        for(int i=0;i<3;++i) face.pane(.12,capW-.12,z+capH*(.24+i*.214),z+capH*(.33+i*.214),.016,0x384753);
    }
    if(grand || site.kind==Screen || signboard) {
        mass(capU,capT,z+capH+.102,capW+.134,capD+.14,.065,
             (grand?Led:Room)|tint(colors.accent,0x667687,.19));
    }
    if(square && site.kind!=Lantern) {
        const int units=1+int(next()%4);
        for(int i=0;i<units;++i) {
            const double a=u+(i-(units-1)*.5)*.769;
            const double depth=t-d*.386;
            mass(a,depth,z,.642,.694,.362,0x777f80);
            mass(a,depth,z+.359,.508,.563,.054,0x394854);
        }
    }
    if(beacon) {
        const double pole=std::min(36.96-z-capH-.215,.765+unit()*1.848);
        if(pole>.2) {
            const double a=capU+capW*.265;
            mass(a,capT,z+capH+.109,.063,.063,pole,0x717676);
            mass(a,capT,z+capH+.109+pole,.108,.108,.092,Led|0xd95139);
        }
    }
    if(site.kind==Suites || site.kind==Arcade) {
        // Canopy and open bays over the planted roof terrace.
        const double line=t+d*.398;
        for(int i=0;i<6;++i) mass(u+w*(i*.171-.426),line,z,.081,.091,.697,colors.pier);
        mass(u,line,z+.691,w*.917,.455,.074,colors.slab);
        const Front terrace{*this,{u-w*.456,line+.232},{u+w*.456,line+.232}};
        terrace.pane(0,terrace.len,z+.646,z+.696,.015,Room|0xcd9c62);
    }
}

void Street::build() {
    Footprint plan{0,0,site.width,site.depth};
    double base=0;
    const double top=site.height;
    if(site.kind==Terraces || site.kind==Screen || site.kind==Lantern) {
        // Recessed glass lobbies under a wider plinth. The larger buildings
        // occupy a full block at grade, then step away from the pavement.
        base=std::min(5.24,top*.27);
        section(plan,0,base,Ribbon);
        plan.width-=.846;
        plan.depth-=.752;
    }
    if(site.kind==Terraces) {
        const double hi=top-(top-base)*.254;
        section(plan,base,hi,Terraces);
        plan.width*=.837;plan.depth*=.839;
        plan.u+=.267;plan.t-=.217;
        section(plan,hi,top,Terraces);
    } else if(site.kind==Lantern) {
        const double hi=top-2.77;
        section(plan,base,hi,Lantern);
        plan.width-=1.19;plan.depth-=1.14;
        section(plan,hi,top,Ribbon);
        for(int s:{-1,1}) {
            const double a=plan.u+s*(plan.width*.5-.061);
            mass(a,plan.t+plan.depth*.5+.053,hi,.088,.111,top-hi,Led|colors.accent);
        }
    } else if(site.kind==Spandrel) {
        // Paired vertical wings share a deep central service spine.
        const double wing=plan.width*.359;
        const double low=top-1.876;
        section({-wing*.5,0,plan.width-wing,plan.depth},base,top,Spandrel);
        section({(plan.width-wing)*.5,-.26,wing,plan.depth-.698},base,low,Ribbon);
        plan.width-=wing;
        plan.u=-wing*.5;
        mass(wing*-.5+plan.width*.5-.115,plan.depth*.5+.079,.1,.143,.177,top-.068,colors.pier);
    } else {
        section(plan,base,top,site.kind);
    }
    roof(plan,top);
}

// The positions are composed in perspective, not distributed uniformly.
// At (64,0), the hero silhouettes lie near u/depth -0.34, +0.05 and +0.40.
// Lower roofs backing those axes leave clear sky beside the three crowns.
constexpr Site riverBlocks[]={
    {45,-79.5,8.55,7.2,16.6,-6,Suites,0},
    {44,-69.3,9.37,6.9,10.7,-2,Arcade,7},
    {45,-58.7,9.83,7.7,13.2,3,Hotel,1,"SEN"},
    {44,-48.4,8.55,6.7,9.4,4,Arcade,4},
    {45,-38.2,9.16,7.4,10.7,0,Ribbon,2},
    {44,-27.3,10.82,7.3,16.5,-3,Hotel,1,"MARINA"},
    {46,-16.9,8.39,7.8,12.4,-4,Spandrel,3},
    {44,-6.6,10.23,6.6,10.1,2,Arcade,7},
    {44,5.9,12.13,6.8,9.1,0,Arcade,1,"VINH AN"},
    {45,17.7,9.41,7.8,13.1,4,Terraces,6},
    {44,28.5,10.67,7.1,10.6,-3,Arcade,1},
    {45,39.6,9.65,7.7,9.35,3,Hotel,7},
    {44,51.4,11.33,7.2,12.1,1,Arcade,4},
    {45,62.9,9.71,7.8,15.4,-5,Suites,1},
    {44,73.4,9.39,6.7,9.9,-3,Arcade,7,"LOTUS"},
    {45,81.4,5.25,6.2,11.6,2,Ribbon,0}
};
constexpr Site landmarks[]={
    {58,-78.6,9.2,9.18,28.3,-7,Ribbon,2},
    {58,-67.4,9.44,8.74,23.5,-5,Spandrel,4},
    {58,-56.1,8.13,7.43,18.7,9,Lantern,0},
    {57,-45.8,9.41,7.52,12.6,5,Suites,3},
    {58,-34.5,9.55,8.31,17.4,-4,Hotel,7},
    {57,-23.5,8.14,8.38,23.91,4,Suites,1},
    {58,-12.7,9.56,8.49,30.6,8,Screen,5,"OPAL"},
    {58,-1.9,8.71,8.51,17.1,-5,Ribbon,3},
    {57,8.9,9.77,7.69,14.6,-4,Spandrel,0},
    {58,19.6,8.3,8.37,22.4,7,Oval,2},
    {58,30.2,9.27,8.7,31.8,-6,Terraces,2},
    {57,40.9,8.9,7.79,15.4,-4,Ribbon,6},
    {58,51.4,9.69,9.26,14.4,3,Spandrel,3},
    {57,62.6,9.47,8.39,20.3,8,Hotel,0,"BAY"},
    {58,73.6,9.01,8.63,23.5,-6,Lantern,7},
    {58,81.8,5.12,7.77,16.3,2,Spandrel,4}
};
constexpr Site highStreet[]={
    {72,-79.2,8.75,8.36,27.2,4,Screen,6},
    {72,-67.9,9.31,10.61,32.7,-9,Terraces,4},
    {72,-56.3,9.64,9.18,17.1,1,Suites,0},
    {73,-44.6,10.24,8.44,18.3,7,Ribbon,0},
    {72,-32.7,9.13,8.55,24.2,-8,Oval,6},
    {71,-22.4,8.27,9.41,27.3,2,Spandrel,2},
    {72,-11.9,8.68,9.43,20.1,-9,Ribbon,0},
    {72,-1.3,9.9,8.74,23.7,-1,Hotel,4},
    {73,10.4,9.38,9.44,17.7,6,Screen,2},
    {72,21.98,9.48,8.52,28.45,7,Lantern,6},
    {72,33.3,9.58,9.46,28.83,-5,Spandrel,8},
    {73,44.7,9.27,8.94,22.7,-3,Ribbon,2},
    {72,55.4,9.37,9.44,16.8,7,Hotel,0},
    {72,66.3,9.16,8.72,22.9,1,Suites,4},
    {72,78.4,10.61,9.22,27.3,-7,Oval,6}
};

} // namespace skyline

void AddSkylineBackdrop(Geometry& g) {
    using namespace skyline;
    std::uint32_t seed=548117u;
    const auto draw=[&](const Site& plot) {
        seed=seed*1664525u+1013904223u;
        Street{g,plot,seed}.build();
    };
    for(const Site& plot:riverBlocks) draw(plot);
    for(const Site& plot:landmarks) draw(plot);
    for(const Site& plot:highStreet) draw(plot);
    // The far districts are a staggered mix of smaller apartment blocks,
    // service cores and a few isolated office crowns. Recesses in the roof
    // line allow distant lit shoulders to show through the front streets.
    constexpr double heights[3][16]={
        {23,31,28,19,21,27,34,24,22,27,33,24,20,25,31,24},
        {31,30,21,24,29,34,27,30,17,23,29,35,29,24,34,26},
        {30,27,32,25,31,29,31,20,27,22,33,27,32,24,31,33}
    };
    constexpr Kind kinds[]={Suites,Ribbon,Spandrel,Hotel,Terraces,Ribbon,Screen,Suites};
    constexpr int themes[]={0,2,3,4,6,7,8};
    for(int row=0;row<3;++row) for(int j=0;j<16;++j) {
        const int mix=row*19+j*7+j*j*3;
        const double along=-78.6+j*10.446+((row+j)%3-1)*.53;
        const double distance=87.1+row*14.94+((j+3*row)%4-1.5)*.69;
        const double w=7.55+(mix%7)*.196;
        const double d=7.97+((j+row)%4)*.531;
        const double angle=(mix%17)-8.;
        draw({distance,along,w,d,heights[row][j],angle,kinds[(mix+row+j)%8],themes[(mix+j)%7]});
    }
}

} // namespace TMQ
