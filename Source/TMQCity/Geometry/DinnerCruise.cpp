#include "DinnerCruise.h"
#include "Geometry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace TMQ
{
namespace dinner
{
constexpr double Pi=3.14159265358979323846;
constexpr double Main=.735, Promenade=2.025, Roof=3.282;
constexpr Color Ivory=0xe9e4d5, Steel=0xadb6b9, Brass=0xb78952, Gold=0xe2bc76;
constexpr Color Navy=0x132939, Ink=0x17252e, Teak=0x81543a, Glass=0x253b49;
constexpr Color Midnight=0x192026, Velvet=0x764132;
constexpr Color Lamp=0x02ffdb9du, Candle=0x02ffad52u, Amber=0x03ffb14du;
constexpr Color Azure=0x033068f6u, Aqua=0x0353c6f7u, Silk=0x02e9b66du;

Vec blend(Vec a,Vec b,double f)
{
    return {a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f};
}

struct Launch
{
    Geometry& g;
    void box(double x,double y,double bottom,double length,double width,double height,Color tint)
    {
        g.box({x,y,bottom+height*.5},{length,width,height},tint);
    }
    void post(double x,double y,double bottom,double height,double r,Color tint)
    {
        g.cylinder({x,y,bottom+.5*height},r,height,tint,8);
    }
    void globe(Vec p,double radius,Color tint)
    {
        // Tiny opal bulbs need a round outline, even against a dark bank.
        const auto at=[&](int i){
            const double a=Pi*(i%6)/3.;
            return Vec{p.x+radius*std::cos(a),p.y+radius*std::sin(a),p.z};
        };
        for(int i=0;i<6;++i)
        {
            g.triangle(at(i),at(i+1),{p.x,p.y,p.z+radius},tint);
            g.triangle(at(i+1),at(i),{p.x,p.y,p.z-radius},tint);
        }
    }

    struct Station { double x,beam,rise; };
    static constexpr Station Lines[]={
        {-6.,1.023,.048},{-5.977,1.163,.043},{-5.898,1.303,.034},
        {-5.794,1.399,.026},{-5.631,1.469,.017},{-5.448,1.517,.010},
        {-5.116,1.542,.004},{-4.80,1.55,0.},{-4.2,1.55,0.},{-3.60,1.55,0.},
        {-3.,1.55,0.},{-2.4,1.55,0.},{-1.8,1.55,0.},{-1.2,1.55,0.},
        {-.6,1.55,0.},{0.,1.55,0.},{.6,1.55,0.},{1.2,1.55,0.},{1.8,1.55,0.},
        {2.4,1.55,0.},{3.,1.55,0.},{3.60,1.546,.004},{3.98,1.527,.014},
        {4.28,1.49,.033},{4.54,1.433,.060},{4.805,1.348,.096},
        {5.03,1.231,.132},{5.225,1.098,.163},{5.402,.951,.204},
        {5.561,.792,.239},{5.69,.625,.273},{5.802,.441,.303},
        {5.893,.273,.331},{5.958,.132,.354},{6.,.022,.371}
    };
    static constexpr int Count=int(sizeof(Lines)/sizeof(Lines[0]));
    static Vec edge(int j,int side,double z)
    {
        const auto& s=Lines[j];
        return {s.x,s.beam*side,z+s.rise};
    }
    static Vec atX(double x,int side,double z)
    {
        for(int i=1;i<Count;++i)
        {
            if(x>Lines[i].x)continue;
            return blend(edge(i-1,side,z),edge(i,side,z),(x-Lines[i-1].x)/(Lines[i].x-Lines[i-1].x));
        }
        return edge(Count-1,side,z);
    }
    // A flared clipper bow with a shallow turn of bilge and a stepped
    // champagne sheer. The waterline remains contiguous around the stern.
    void hull()
    {
        struct Course { double z, width, rake, sheer; Color tint; };
        constexpr Course shell[]={
            {-.385,.623,.723,0.,0x4a2724},{-.272,.833,.584,0.,0x602927},
            {-.115,.912,.418,0.,0x722d27},{.035,.941,.303,0.,0x422d29},
            {.087,.953,.234,.02,0x132331},{.132,.962,.176,.11,Brass},
            {.155,.964,.159,.14,Navy},{.232,.971,.119,.26,Navy},
            {.492,.982,.079,.66,Navy},{.577,.988,.055,.80,0x284050},
            {.61,.993,.037,.865,Gold},{.646,.995,.022,.91,Ink},
            {.681,1.,.009,.962,0x26414d},{.703,1.,.004,.984,Amber},
            {.719,1.,.001,.993,Brass},{Main,.994,0.,1.,Teak}
        };
        constexpr int top=int(sizeof(shell)/sizeof(shell[0]))-1;
        const auto vertex=[&](int j,int s,int k) {
            const auto& l=Lines[j];
            const auto& q=shell[k];
            const double bow=std::max(0.,l.x/6.);
            const double aft=std::max(0.,-l.x/6.);
            return Vec{l.x-q.rake*(bow*bow*bow-.24*aft*aft*aft),s*l.beam*q.width,q.z+l.rise*q.sheer};
        };
        for(int j=1;j<Count;++j)
        {
            for(int s : {-1,1})
            {
                for(int k=0;k<top;++k)
                {
                    const auto a=vertex(j-1,s,k),b=vertex(j,s,k),c=vertex(j,s,k+1),d=vertex(j-1,s,k+1);
                    if(s>0)g.quad(a,d,c,b,shell[k].tint);else g.quad(a,b,c,d,shell[k].tint);
                }
            }
            g.quad(vertex(j-1,-1,top),vertex(j,-1,top),vertex(j,1,top),vertex(j-1,1,top),Teak);
            g.quad(vertex(j-1,1,0),vertex(j,1,0),vertex(j,-1,0),vertex(j-1,-1,0),0x4a2724);
        }
        for(int s : {-1,1})
        {
            const int j=s<0?0:Count-1;
            for(int k=0;k<top;++k)
                g.quad(vertex(j,-s,k),vertex(j,s,k),vertex(j,s,k+1),vertex(j,-s,k+1),shell[k].tint);
        }
        for(int s : {-1,1})
        {
            for(int i=0;i<13;++i)
            {
                const double x=-4.458+.665*i;
                const auto rim=[&](int n,double r,double offset){
                    const double angle=-s*2.*Pi*(n%12)/12.;
                    const double z=.386+r*std::sin(angle);
                    return Vec{x+r*std::cos(angle),s*(1.515+.066*(z-.386)+offset),z};
                };
                for(int k=0;k<12;++k)
                {
                    g.quad(rim(k,.097,.003),rim(k+1,.097,.003),rim(k+1,.076,.015),rim(k,.076,.015),Brass);
                    const Color port=i%5==0?Glass:i%3==0?0x02c68d50u:0x0287582eu;
                    g.triangle(rim(k,.076,.014),rim(k+1,.076,.014),rim(0,0.,.014),port);
                }
            }
            // Narrow satin-gold stripes sweep upward under the bow rails.
            for(int j=24;j<Count;++j)
                for(int k : {7,9})
                {
                    auto p=vertex(j-1,s,k),q=vertex(j,s,k);
                    p.y+=s*.008;q.y+=s*.008;
                    g.beam(p,q,k==7?.018:.024,k==7?Candle:Gold);
                }
        }
    }

    // Rounded deck edges and recessed fascias use concentric loops. The same
    // path carries the light coves around the ends with no corner gaps.
    static constexpr int Segments=6, Quarter=Segments+1, N=4*Quarter;
    using Loop=std::array<Vec,N>;
    static Loop path(double rear,double front,double width,double radius,double z)
    {
        Loop p{};
        for(int arc=0;arc<4;++arc)for(int j=0;j<Quarter;++j)
        {
            const double a=(arc+2.+double(j)/Segments)*Pi*.5;
            const double x=arc==0||arc==3?rear+radius:front-radius;
            const double y=arc<2?-width+radius:width-radius;
            p[arc*Quarter+j]={x+radius*std::cos(a),y+radius*std::sin(a),z};
        }
        return p;
    }
    void fascia(const Loop& a,const Loop& b,Color tint)
    {
        for(int i=0;i<N;++i)g.quad(a[i],a[(i+1)%N],b[(i+1)%N],b[i],tint);
    }
    void fill(const Loop& ring,Color tint,bool down=false)
    {
        const Vec c=blend(ring[0],ring[2*Quarter],.5);
        for(int i=0;i<N;++i)
        {
            if(down)g.triangle(c,ring[(i+1)%N],ring[i],tint);
            else g.triangle(c,ring[i],ring[(i+1)%N],tint);
        }
    }
    void deck(double rear,double front,double width,double radius,double z,bool crown)
    {
        const auto at=[&](double inset,double dz){
            return path(rear+inset,front-inset,width-inset,radius-inset,z+dz);
        };
        const auto under=at(.128,-.171),drip=at(.038,-.135),lip=at(0.,-.099);
        const auto cove=at(.003,-.071),band=at(.008,-.041),cap=at(.024,-.016),sole=at(.047,0.);
        fill(under,0x493121,true);
        fascia(under,drip,Brass);fascia(drip,lip,crown?Azure:Amber);
        fascia(lip,cove,crown?Azure:Amber);fascia(cove,band,Ink);
        fascia(band,cap,Gold);fascia(cap,sole,Teak);fill(sole,crown?0x4d4236:Teak);
    }
    void rail(Vec a,Vec b,int bays,double height,bool lit)
    {
        const auto p=[&](int i,double rise){
            Vec v=blend(a,b,double(i)/bays);v.z+=rise;return v;
        };
        for(int i=0;i<bays;++i)
        {
            g.beam(p(i,-.006),p(i,height),.018,Steel);
            if(lit&&i%2==0)globe(p(i,height+.022),.026,Lamp);
        }
        for(double t : {.31,.642,1.})
            g.beam(p(0,height*t),p(bays,height*t),t==1.?.026:.009,t==1.?Gold:Steel);
    }
    void lifelines()
    {
        for(int s : {-1,1})
        {
            const auto p=[&](int i){
                Vec v=edge(i,s,Main);
                v.y*=.969;v.x*=.993;v.z-=.008;
                return v;
            };
            for(int j : {1,2,3,4,5,6,7,22,23})
            {
                const auto a=p(j-1),b=p(j);
                const auto lift=[](Vec v,double height){v.z+=height;return v;};
                for(double z : {.164,.337,.475})
                    g.beam(lift(a,z),lift(b,z),z>.4?.028:.011,z>.4?Brass:Steel);
                if(j%2==1||j==6||j==22)
                {
                    g.beam(b,lift(b,.475),.017,Steel);
                    if(j>22)globe(lift(b,.508),.032,Candle);
                }
            }
            rail(p(0),{-5.958,0.,Main+.040},3,.475,true);
            g.beam(p(21),{p(21).x,p(21).y,p(21).z+.475},.017,Steel);
            for(double x : {-5.44,4.68})
            {
                const double y=s*(x<0?.953:.682),z=atX(x,s,Main).z;
                box(x,y,z-.007,.315,.152,.049,Ink);
                for(double t : {-1.,1.})
                {
                    post(x+t*.089,y,z+.042,.123,.042,Steel);
                    post(x+t*.089,y,z+.165,.027,.057,Brass);
                }
            }
        }
        // The open stern terrace is separated from the salon by a glass
        // windbreak. The rail follows both of the rounded after corners.
        const auto r=path(-5.30,4.028,1.417,.684,Promenade);
        for(int i=0;i<Segments;++i)
        {
            for(int j : {i,3*Quarter+i})
            {
                rail(r[j],r[j+1],1,.424,false);
                if(i%2==0)globe({r[j].x,r[j].y,Promenade+.447},.023,Lamp);
            }
        }
        rail(r[N-1],r[0],4,.424,true);
        for(int s : {-1,1})
            rail({-4.616,s*1.417,Promenade},{-2.81,s*1.417,Promenade},5,.424,true);
    }
    // Small posed diners use the same proportions as the footpath figures.
    // Face the guests into each table and vary the angle of their near arm.
    void guest(double x,double y,double floor,int look,int variation,bool seated)
    {
        constexpr Color cloth[]={0x562d30,0x223546,0xa99272,0x342b3c,0x21565b,0x373c39};
        constexpr Color skin[]={0xc48e6e,0x986247,0xdfad8a,0xb98664};
        const Color coat=cloth[variation%6],face=skin[variation%4];
        const double seat=seated?.264:.448;
        const double height=seat+.307+.013*(variation%3),lean=seated?.037:.009;
        const auto p=[&](double a,double b,double z){return Vec{x+look*a,y+b,floor+z};};
        if(seated)
        {
            box(x-look*.068,y,floor+.067,.225,.281,.175,Velvet);
            box(x-look*.16,y,floor+.213,.062,.276,.226,0x55322b);
        }
        for(int s : {-1,1})
        {
            const auto hip=p(0,s*.049,seat),knee=p(seated?.182:.019,s*.047,seated?.211:.238);
            const auto shoe=p(seated?.151:s*.064,s*.056,.037);
            g.beam(hip,knee,.078,Midnight);g.beam(knee,shoe,.058,Midnight);
            g.box(shoe,{.119,.064,.053},Ink);
        }
        const auto torso=[&](int k,double z,double r,double dx){
            const double a=Pi*.25*(k%8);
            return Vec{x+look*dx+.78*r*std::cos(a),y+r*std::sin(a),floor+z};
        };
        for(int k=0;k<8;++k)
        {
            const auto a=torso(k,height-.046,.111,lean),b=torso(k+1,height-.046,.111,lean);
            g.quad(torso(k,seat-.047,.093,0),torso(k+1,seat-.047,.093,0),b,a,coat);
            g.quad(a,b,torso(k+1,height+.009,.054,lean),torso(k,height+.009,.054,lean),coat);
        }
        post(x+look*lean,y,floor+height,.055,.034,face);
        g.sphere(p(lean+.009,0,height+.106),{.064,.055,.082},face,8);
        g.sphere(p(lean-.005,0,height+.139),{.069,.061,.059},variation%3?0x2e211c:0x654531,8);
        for(int s : {-1,1})
        {
            const bool toast=seated&&s==1&&variation%4==1;
            const auto elbow=p(.092,s*.136,height-.172);
            const auto hand=p(toast?.144:.207,s*.098,height+(toast?.011:seated?-.121:-.218));
            g.beam(p(lean,s*.099,height-.047),elbow,.063,coat);
            g.beam(elbow,hand,.047,coat);
            g.sphere(hand,{.025,.022,.025},face,5);
        }
    }
    void dinner(double x,double y,double floor,int j)
    {
        const double top=floor+.424;
        post(x,y,floor,.031,.142,Brass);
        post(x,y,floor+.031,.369,.028,Brass);
        g.cylinder({x,y,top-.014},.206,.036,0xcca87a,12);
        g.cylinder({x,y,top+.008},.209,.012,0xe4d7b9,12);
        for(int s : {-1,1})
        {
            g.cylinder({x+s*.127,y,top+.021},.058,.012,Ivory,8);
            post(x+s*.079,y+.102,top+.014,.077,.009,Steel);
            globe({x+s*.079,y+.102,top+.092},.022,0x02dbb174u);
        }
        post(x,y,top+.014,.058,.024,Brass);
        globe({x,y,top+.108},.043,Lamp);
        guest(x-.311,y,floor,1,j,true);
        if(j%4!=0)guest(x+.311,y,floor,-1,j+3,true);
    }
    void curtainWall(double rear,double front,double width,double floor,double ceiling,int count)
    {
        const double length=front-rear,pitch=length/count,center=(rear+front)*.5;
        const double low=floor+.156,high=ceiling-.201;
        const bool upper=floor>1.;
        // Deep window reveals, separated dining alcoves and a backlit teak
        // service wall give each bay genuine parallax from the riverbank.
        for(int s : {-1,1})
        {
            box(center,s*(width-.026),floor,length,.052,.147,Navy);
            box(center,s*(width-.026),low-.014,length,.064,.024,Gold);
        }
        box(center,0.,high-.056,length,2.*width,.064,Ink);
        box(center,0.,high-.066,length,2.*width+.013,.012,Brass);
        for(int s : {-1,1})
        {
            const double railY=s*width;
            const double wallY=s*(width-.815);
            const auto uplight=[&](double z,double h,Color tint){
                box(center,railY,z,length,.023,h,tint);
            };
            uplight(high-.057,.039,upper?Lamp:Amber);
            uplight(low+.718,.031,Ink);
            uplight(low+.749,.009,Gold);
            for(int i=0;i<=count;++i)
            {
                const double x=rear+pitch*i;
                box(x,railY,low,.064,.073,high-low,Ink);
                box(x,railY+s*.039,low+.005,.017,.018,high-low-.01,Brass);
                if(i==count)continue;
                const double c=x+.5*pitch;
                const int j=2*i+(s==1?3:1)+(upper?7:0);
                constexpr Color shades[]={0x02d5964bu,0x02ffb554u,0x02cc873au,0x02f8b973u,0x02c8915au};
                const Color warmth=shades[j%5];
                box(c,wallY,floor,pitch,.041,high-floor,warmth);
                box(c,wallY+s*.029,floor+.069,pitch,.026,.254,Teak);
                box(c,wallY+s*.029,high-.138,pitch,.031,.118,0x02d49450u);
                box(x,wallY+s*.132,floor,.047,.313,high-floor,Teak);
                for(int k : {-1,1})
                {
                    box(c+k*pitch*.397,wallY+s*.032,low,.021,.04,high-low,Brass);
                    box(c+k*pitch*.453,railY-s*.042,low+.109,.058,.053,high-low-.139,
                        k==1?0x028a5738u:0x02584132u);
                }
                // The high transoms are dark marine glass. The open lower
                // sash frames sightlines to tables, guests and pendant lamps.
                box(c,railY,low+.759,pitch-.063,.022,high-low-.818,i%2?Glass:0x3c5766);
                const double lampY=s*(width-.356);
                const double drop=j%3==0?.185:.121;
                post(c,lampY,high-drop,drop,.008,Ink);
                g.cylinder({c,lampY,high-drop-.031},.090,.072,Gold,10,.037);
                globe({c,lampY,high-drop-.069},.055,j%3?Lamp:Candle);
                dinner(c,s*(width-.387),floor+.009,j);
            }
        }
    }
    void endLounge(double end,double width,double floor,double top,int sign,bool bridge)
    {
        const double sill=floor+(bridge?.274:.155),head=top-.185;
        const double lean=bridge?.205:.023;
        box(end,0.,floor,.117,2.*width,sill-floor,bridge?Ivory:Navy);
        for(int i=0;i<6;++i)
        {
            const auto at=[&](double u,double v,double shift) {
                return Vec{end+sign*(lean*v+shift),sign*width*((i+u)/3.-1.),sill+v*(head-sill)};
            };
            const auto panel=[&](double l,double r,double lo,double hi,Color tint) {
                g.quad(at(l,lo,0),at(r,lo,0),at(r,hi,0),at(l,hi,0),tint);
            };
            panel(0.,.061,0.,1.,Ink);panel(.939,1.,0.,1.,Ink);
            panel(.061,.939,0.,.044,Brass);panel(.061,.939,.955,1.,Brass);
            const bool door=i==2||i==3;
            panel(.061,.939,.044,.955,bridge?(door?0x314e60:Glass):door?0x026b432bu:0x02b27d45u);
            g.beam(at(.018,.012,.013),at(.018,.994,.013),.017,Gold);
            if(bridge)
            {
                g.beam(at(.638,.979,.018),at(.371,.341,.018),.013,Midnight);
                g.beam(at(.310,.160,.021),at(.507,.736,.021),.017,Ink);
            }
            else
            {
                g.beam(at(.063,.714,.014),at(.947,.714,.014),.021,Ink);
                if(door)g.beam(at(.76,.321,.025),at(.76,.537,.025),.019,Gold);
            }
        }
        box(end+sign*lean,0.,head-.018,.135,2.*width,.062,Ink);
        if(bridge)
        {
            for(int s : {-1,1})
            {
                const double y=s*width;
                const Vec a{end,y,sill},b{end+lean,y,head},c{end,y,head};
                if(s>0)g.triangle(a,c,b,0x2b404d);else g.triangle(a,b,c,0x2b404d);
                g.beam(a,b,.044,Gold);
                post(end-.085,s*(width-.046),head+.166,.049,.057,Ink);
                globe({end-.085,s*(width-.046),top+.071},.045,s>0?0x030de083u:0x03fa3729u);
            }
        }
    }
    void terrace()
    {
        // After dining garden on the upper deck. The center aisle remains
        // clear between the banquettes and the double doors to the lounge.
        for(int s : {-1,1})
        {
            dinner(-3.93,s*.825,Promenade+.012,s>0?5:11);
            guest(-3.175,s*.493,Promenade+.005,-1,s>0?4:2,false);
            const auto planter=[&](double x,double y){
                g.cylinder({x,y,Promenade+.126},.112,.249,0x79523a,10,.154);
                post(x,y,Promenade+.253,.024,.163,Gold);
                for(int i=0;i<9;++i)
                {
                    const double a=i*2.39996,d=.121+.023*(i%4);
                    const Vec base{x,y,Promenade+.273};
                    const Vec tip{x+d*std::cos(a),y+d*std::sin(a),base.z+.185+.04*(i%3)};
                    const Vec mid=blend(base,tip,.62);
                    const Vec l{mid.x+.042*std::sin(a),mid.y-.042*std::cos(a),mid.z+.051};
                    const Vec r{mid.x-.042*std::sin(a),mid.y+.042*std::cos(a),mid.z+.051};
                    g.quad(base,l,tip,r,i%2?0x4d7453:0x335749);
                    g.quad(r,tip,l,base,0x253f34);
                }
            };
            planter(-4.903,s*.587);
            planter(-3.133,s*1.126);
        }
        for(int j=-4;j<=4;++j)
            box(-4.03,j*.099,Promenade+.001,2.231,.093,.006,j%2?0x99704e:0x855c41);
        // Warm recessed boarding steps to the lower salon.
        for(int i=0;i<3;++i)
        {
            const double x=-5.025+.148*i;
            box(x,0.,Main,.152,.653,.047*(i+1),Teak);
            box(x-.078,0.,Main+.047*(i+1)-.019,.011,.567,.011,Silk);
        }
    }
    void stringLights(Vec a,Vec b,double sag,int count)
    {
        const auto p=[&](int i){
            const double t=double(i)/count;
            Vec v=blend(a,b,t);v.z-=4.*sag*t*(1.-t);return v;
        };
        for(int j=0;j<count;++j)
        {
            g.beam(p(j),p(j+1),.009,Ink);
            if(j==0)continue;
            auto v=p(j);
            g.beam(v,{v.x,v.y,v.z-.043},.012,Brass);v.z-=.063;
            globe(v,j%3?.031:.039,j%4?Lamp:Amber);
        }
    }
    void canopy()
    {
        // Twin fan-shaped profiles rise from the aft salon corners. Each
        // ruled silk panel bends across the boat towards a central spine.
        const auto sail=[](double t,double u,int side){
            const double reach=(1.-t)*(1.-t);
            const double arch=4.*t*(1.-t);
            const double x=-4.894+2.522*t+.379*u*reach;
            const double y=side*(.162+1.052*u)*(.745+.255*t);
            const double z=Roof+.053+.656*reach+.291*arch+.168*std::sin(Pi*u)-.124*u;
            return Vec{x,y,z};
        };
        for(int s : {-1,1})
        {
            for(int i=0;i<12;++i)
            {
                const double a=i/12.,b=(i+1)/12.;
                for(int j=0;j<6;++j)
                {
                    const double l=j/6.,r=(j+1)/6.;
                    const auto p=sail(a,l,s),q=sail(b,l,s),v=sail(b,r,s),w=sail(a,r,s);
                    const Color tint=j%2?0x02c6883eu:0x02ae7235u;
                    if(s>0){g.quad(p,q,v,w,tint);g.quad(w,v,q,p,0x0276532eu);}
                    else {g.quad(p,w,v,q,tint);g.quad(q,v,w,p,0x0276532eu);}
                }
                for(double u : {0.,.333,.667,1.})
                    g.beam(sail(a,u,s),sail(b,u,s),u==1.?.039:.024,u==1.?Amber:Gold);
            }
            const auto mast=sail(0.,1.,s);
            g.beam({-4.674,s*1.193,Promenade},mast,.046,Brass);
            g.beam({-3.097,s*1.217,Promenade},sail(.71,1.,s),.041,Brass);
            g.beam({-4.674,s*1.218,Promenade+.055},{mast.x,mast.y+s*.025,mast.z-.033},.018,Silk);
            const Vec cable=blend(Vec{-4.674,s*1.193,Promenade},mast,.78);
            stringLights(cable,{-2.749,s*1.302,Roof-.056},.211,10);
        }
        stringLights(blend(Vec{-4.674,-1.193,Promenade},sail(0.,1.,-1),.78),
                     blend(Vec{-4.674,1.193,Promenade},sail(0.,1.,1),.78),.178,11);
        for(double t : {0.,.5,1.})
        {
            g.beam(sail(t,0.,-1),sail(t,0.,1),.026,Gold);
            for(int s : {-1,1})for(int j=0;j<6;++j)
                g.beam(sail(t,j/6.,s),sail(t,(j+1)/6.,s),.021,t==0.?Lamp:Gold);
        }
    }
    void rooftop()
    {
        // Three illuminated skylights separated by individual brass ribs.
        for(int j=0;j<3;++j)
        {
            const double x=-1.612+j*1.42;
            box(x,0.,Roof,1.31,1.943,.047,Ink);
            box(x,0.,Roof+.047,1.23,1.861,.033,0x314e60);
            for(int s : {-1,1})
            {
                box(x,s*.916,Roof+.080,1.237,.029,.018,Silk);
                box(x+s*.609,0.,Roof+.080,.024,1.861,.015,Brass);
            }
            for(int k=-2;k<=2;++k)
            {
                box(x+k*.221,0.,Roof+.083,.027,1.856,.027,Brass);
                for(int s : {-1,1})
                    box(x+k*.221+.025,s*.414,Roof+.089,.018,.673,.014,k%2?0x029b693bu:0x02e9b85du);
            }
        }
        // Inclined radar arch, scanner bar, masthead lantern and two aerials.
        const double x=2.416;
        for(int s : {-1,1})
        {
            const Vec heel{x+.341,s*.804,Roof+.007},head{x,s*.494,Roof+.584};
            g.beam(heel,head,.084,Ivory);
            g.beam({x-.023,s*.816,Roof},head,.038,Steel);
            g.beam({heel.x+.039,heel.y,heel.z},{head.x+.038,head.y,head.z},.016,Aqua);
        }
        box(x,0.,Roof+.558,.154,1.123,.084,Ivory);
        post(x,0.,Roof+.642,.103,.098,Steel);
        box(x,0.,Roof+.745,.101,.798,.061,Ivory);
        post(x-.038,.306,Roof+.798,.265,.016,Brass);
        globe({x-.038,.306,Roof+1.071},.039,Lamp);
        g.beam({x,-.354,Roof+.794},{x-.117,-.354,Roof+1.124},.009,Steel);
        for(int s : {-1,1})
        {
            for(int i=0;i<8;++i)
            {
                const double u=-2.516+i*.792;
                post(u,s*1.264,Roof,.063,.027,Brass);
                globe({u,s*1.264,Roof+.081},.024,i%3?Lamp:Aqua);
            }
        }
    }
    void prow()
    {
        // Curved midnight-blue bulwark with an inlaid five-petal lotus.
        // The graphics follow the actual turn of the bow on both sides.
        for(int s : {-1,1})
        {
            const auto skin=[&](double x,double t,double outward){
                Vec v=atX(x,s,Main);
                const double f=(x-4.28)/1.72;
                v.y=v.y*(.989-.051*t)+s*outward;
                v.x+=outward*f;
                v.z+=t*(.406+.119*f)-.004;
                return v;
            };
            for(int j=24;j<Count;++j)
            {
                const double a=Lines[j-1].x,b=Lines[j].x;
                const auto panel=[&](double low,double high,Color tint){
                    const auto p=skin(a,low,0.),q=skin(b,low,0.),r=skin(b,high,0.),w=skin(a,high,0.);
                    if(s>0){g.quad(p,w,r,q,tint);g.quad(q,r,w,p,Teak);}
                    else {g.quad(p,q,r,w,tint);g.quad(w,r,q,p,Teak);}
                };
                panel(0.,.094,Brass);panel(.094,.908,Navy);
                panel(.908,.958,Azure);panel(.958,1.,Gold);
                for(int band=0;band<2;++band)
                {
                    const auto arc=[&](double x){
                        const double f=std::clamp((x-4.28)/1.72,0.,1.);
                        return skin(x,.15+.11*band+.381*f*f,.017);
                    };
                    g.beam(arc(a),arc(b),.011,band?Gold:Silk);
                }
            }
            for(int k=-2;k<=2;++k)
            {
                const auto petal=[&](double t,int edgeSide){
                    const double x=4.906+.16*k*t+edgeSide*.043*std::sin(Pi*t);
                    return skin(x,.312+(.556-.091*std::abs(k))*t,.033);
                };
                for(int i=0;i<5;++i)
                    for(int u : {-1,1})
                        g.beam(petal(i*.2,u),petal((i+1)*.2,u),.015,k==0?Lamp:Amber);
            }
        }
        post(5.566,0.,Main+.238,.677,.024,Steel);
        globe({5.566,0.,Main+.946},.044,Lamp);
    }
    void build()
    {
        hull();
        deck(-5.347,4.544,1.513,.731,Promenade,false);
        deck(-2.989,4.031,1.394,.508,Roof,true);
        curtainWall(-4.568,4.042,1.327,Main,Promenade,9);
        curtainWall(-2.774,3.312,1.179,Promenade,Roof,6);
        endLounge(-4.568,1.327,Main,Promenade,-1,false);
        endLounge(4.042,1.327,Main,Promenade,1,false);
        endLounge(-2.774,1.179,Promenade,Roof,-1,false);
        endLounge(3.312,1.179,Promenade,Roof,1,true);
        lifelines();
        terrace();
        canopy();
        rooftop();
        prow();
    }
};
} // namespace dinner

void AddDinnerCruise(Geometry& geometry)
{
    dinner::Launch{geometry}.build();
}
} // namespace TMQ
