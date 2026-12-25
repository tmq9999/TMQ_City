#include "FootTraffic.h"
#include "Geometry.h"
#include "../Model/CitySim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace TMQ
{
namespace
{
constexpr double FootPi = 3.14159265358979323846;

unsigned MixWalker(unsigned key)
{
    key = (key ^ (key >> 16)) * 0x7feb352du;
    key = (key ^ (key >> 15)) * 0x846ca68bu;
    return key ^ (key >> 16);
}

// A frontage is one continuous stretch of pavement, with no side street to cross.
struct Frontage
{
    int axis, side, row;
    double begin, end;
    int activity;
    unsigned order;
};

int FrontageActivity(const std::string& type)
{
    if (type == "shop" || type == "park" || type == "school" || type == "hall") return 4;
    if (type == "clinic" || type == "lab") return 3;
    if (type == "house") return 2;
    return type.empty() ? 0 : 1;
}

struct Section
{
    double x, y, z, depth, breadth;
};

// Rings give the head, upper body and limbs tapered elliptical cross-sections.
// The low-poly silhouettes are small enough to upload once per pedestrian.
template<int N>
void Shape(Geometry& g, const Section& low, const Section& high, Color tint, bool closeTop = false)
{
    static const std::array<Vec, N> circle = [] {
        std::array<Vec, N> pts{};
        for (int i = 0; i < N; ++i)
        {
            const double a = 2 * FootPi * i / N;
            pts[i] = {std::cos(a), std::sin(a), 0};
        }
        return pts;
    }();
    auto point = [](const Section& r, int index) {
        return Vec{r.x + r.depth * circle[index].x, r.y + r.breadth * circle[index].y, r.z};
    };
    for (int i = 0; i < N; ++i)
    {
        const int j = (i + 1) % N;
        const Vec a = point(high, i), b = point(high, j);
        g.quad(point(low, i), point(low, j), b, a, tint);
        if (closeTop) g.triangle(a, b, {high.x, high.y, high.z + .002}, tint);
    }
}

Color ClothShade(Color base, Color other, unsigned percent)
{
    Color result=0;
    for (unsigned shift : {0u,8u,16u})
    {
        const unsigned a=(base>>shift)&255u, b=(other>>shift)&255u;
        result|=((a*(100-percent)+b*percent)/100)<<shift;
    }
    return result;
}

void Portrait(Geometry& g, Color skin, Color hair, Color hat, unsigned style)
{
    const bool longHair=(style%5)==2, cap=(style%9)==1, tied=!cap && style%7==3;
    const Color shadow=ClothShade(skin,0x5b372a,26);
    const Color lip=ClothShade(skin,0x8e392f,61);
    const Color browColor=ClothShade(hair,0x33221b,45);
    const Color shine=ClothShade(hair,0xba9272,14);
    // A chin set forward of the neck, wide cheekbones and a recessed eye line.
    const Section chin{.034,0,.785,.021,.021}, jaw{.021,0,.799,.041,.039};
    const Section cheek{.012,0,.825,.055,.049}, orbit{.009,0,.846,.055,.051};
    const Section brow{.009,0,.857,.059,.052}, forehead{.006,0,.883,.057,.051};
    Shape<14>(g,chin,jaw,skin);
    Shape<14>(g,jaw,cheek,skin);
    Shape<14>(g,cheek,orbit,skin);
    Shape<14>(g,orbit,brow,skin);
    Shape<14>(g,brow,forehead,skin);
    Shape<10>(g,{.018,0,.775,.028,.029},chin,shadow);
    // Nose bridge and alar wings have real depth in profile.
    const Vec bridge{.068,0,.853}, tip{.078,0,.826}, nostril{.067,0,.822};
    for (double side : {-1.,1.})
    {
        const auto tri=[&](Vec a,Vec b,Vec c,Color tone){
            if(side>0)g.triangle(a,b,c,tone);else g.triangle(c,b,a,tone);
        };
        const auto patch=[&](Vec a,Vec b,Vec c,Vec d,Color tone){
            if(side>0)g.quad(a,b,c,d,tone);else g.quad(d,c,b,a,tone);
        };
        const Vec wing{.067,side*.009,.825};
        tri(tip,wing,bridge,skin);
        tri(nostril,wing,tip,shadow);
        const Vec mouth{.065,0,.809}, corner{.061,side*.013,.810};
        tri(mouth,corner,{.065,0,.8115},lip);
        tri({.064,0,.807},corner,mouth,lip);
        // Almond-shaped eyelids wrap around each side of the orbital ridge.
        const Vec inner{.065,side*.009,.844}, outer{.055,side*.031,.846};
        const Vec upper{.063,side*.019,.849}, lower{.063,side*.019,.841};
        patch(inner,lower,outer,upper,0xc5b6a4);
        patch({.065,side*.014,.842},{.061,side*.023,.842},
              {.061,side*.023,.848},{.065,side*.014,.848},0x322722);
        tri(inner,upper,{.063,side*.019,.851},browColor);
        tri(upper,outer,{.063,side*.019,.851},browColor);
        patch({.069,side*.008,.853},{.065,side*.021,.856},
              {.065,side*.021,.861},{.069,side*.008,.858},browColor);
        tri({.065,side*.021,.856},{.053,side*.036,.854},
            {.065,side*.021,.861},browColor);
        Shape<6>(g,{-.003,side*.049,.817,.006,.005},
            {.001,side*.05,.843,.011,.009},skin,true);
    }
    // Asymmetric fringe, sideburns, crown and nape share a curved hairline.
    constexpr int N=16;
    std::array<Vec,N> fringe{}, crown{}, part{}, roots{};
    const double sweep=(style&16u)?1.:-1.;
    const double bang=(style%3)*.004;
    for(int i=0;i<N;++i)
    {
        const double phi=2*FootPi*i/N, co=std::cos(phi), si=std::sin(phi);
        const double line=.848+.032*std::clamp(co*1.45,0.,1.)+.042*std::min(0.,co)
            +sweep*.006*si-bang*std::cos(phi*3.)*std::max(0.,co);
        const double nape=.006*std::min(0.,co);
        fringe[i]={.006+(.059+.005*co)*co+nape,.054*si,line};
        roots[i]={.008+.05*co,.046*si,line+.006};
        crown[i]={.002+.063*co,.056*si,.889+.005*si*sweep};
        part[i]={.001+.042*co,.039*si+sweep*.004,.916+.005*co};
    }
    for(int i=0;i<N;++i)
    {
        const int j=(i+1)%N;
        g.quad(roots[i],roots[j],fringe[j],fringe[i],hair);
        g.quad(fringe[i],fringe[j],crown[j],crown[i],hair);
        g.quad(crown[i],crown[j],part[j],part[i],i%5==2?shine:hair);
        g.triangle(part[i],part[j],{.002,.008*sweep,.929},shine);
    }
    if(tied)
    {
        const Section tie{-.056,0,.833,.021,.022}, lock{-.078,0,.798,.022,.027};
        Shape<8>(g,tie,{-.054,0,.865,.022,.025},hair,true);
        Shape<8>(g,lock,tie,hat);
        Shape<8>(g,{-.089,.009*sweep,.721,.012,.015},lock,hair);
    }
    else if(longHair)
    {
        // Sweep the hair into the crown and taper separate locks over the
        // collar. Following the hairline avoids a straight cut at the nape.
        for(int i=3;i<13;++i)
        {
            const auto lock=[&](int index){
                const double phi=2*FootPi*index/N, co=std::cos(phi), si=std::sin(phi);
                const double length=.708+.043*si*si+.012*std::cos(5.*phi+.81*sweep);
                return std::array<Vec,3>{{
                    {-.024+.05*co-.006*sweep*si,.057*si,length},
                    {-.009+.058*co,.059*si,.789+.013*si*si},fringe[index]
                }};
            };
            const auto a=lock(i), b=lock(i+1);
            const Color strand=i%4==1?ClothShade(hair,shine,35):hair;
            g.quad(a[0],b[0],b[1],a[1],strand);
            g.quad(a[1],b[1],b[2],a[2],strand);
        }
    }
    if(cap)
    {
        Shape<10>(g,{.004,0,.876,.072,.065},{.001,0,.917,.059,.055},hat);
        Shape<10>(g,{.001,0,.917,.059,.055},{.001,0,.934,.029,.028},hat,true);
        Shape<8>(g,{.06,0,.87,.052,.055},{.06,0,.877,.049,.054},hat,true);
    }
}

// A draped hem meets the trousers at different heights. The three shallow
// ripples are strongest near the hips and disappear at the shoulder blades.
void ShirtDrape(Geometry& g, Section low, Section high, Color outer, Color seam, double variation)
{
    constexpr int N=12;
    const auto pleat=[&](int i) {
        const double angle=2.*FootPi*i/N, co=std::cos(angle),si=std::sin(angle);
        const double tuck=.0035*std::sin(3.*angle+variation)+.002*std::sin(5.*angle-variation);
        const double drop=.009*co*co+.006*si+.002*std::cos(4*angle+variation);
        return std::array<Vec,4>{{
            {low.x+(low.depth+tuck)*co,low.y+(low.breadth+tuck)*si,low.z-drop},
            {low.x+(low.depth+tuck+.001)*co,low.y+(low.breadth+tuck+.001)*si,low.z-drop+.009},
            {low.x+(low.depth+1.8*tuck-.002)*co,low.y+(low.breadth+1.7*tuck-.003)*si,low.z+.034+2.*tuck},
            {high.x+high.depth*co,high.y+high.breadth*si,high.z}
        }};
    };
    auto prev=pleat(0);
    for(int i=1;i<=N;++i)
    {
        const auto next=pleat(i%N);
        for(int j=0;j<3;++j)g.quad(prev[j],next[j],next[j+1],prev[j+1],j==0?seam:outer);
        prev=next;
    }
}

void Hood(Geometry& g, Color fabric, Color lining)
{
    // The doubled collar folds down against the back rather than floating
    // above the shoulders. The inner rim frames the opening at the neck.
    const Section bottom{-.055,0,.636,.018,.031}, folds{-.062,0,.695,.037,.077};
    const Section rim{-.025,0,.745,.056,.074}, inner{-.021,0,.747,.04,.05};
    Shape<10>(g,bottom,folds,fabric);
    Shape<10>(g,folds,rim,fabric);
    Shape<10>(g,rim,inner,lining);
    for(double sign : {-1.,1.})
        g.beam({.052,.027*sign,.735},{.077,.031*sign,.644+sign*.009},.004,lining);
}

void Rucksack(Geometry& g, double bulk, Color pack, Color trim)
{
    const Section base{-.082,0,.501,.033,.059}, back{-.083,0,.536,.044,.077};
    const Section top{-.075,0,.676,.04,.073};
    Shape<6>(g,base,back,pack);
    Shape<6>(g,back,top,pack);
    Shape<6>(g,top,{-.069,0,.698,.027,.045},trim,true);
    Shape<6>(g,{-.121,0,.531,.014,.047},{-.117,0,.592,.021,.058},trim,true);
    for(double side:{-1.,1.})
    {
        // Shoulder webbing tapers back into the pack at the natural waist.
        const double y=.064*side*bulk;
        const Vec a{-.074,y,.666}, b{-.006,y,.735}, c{.062,y,.676};
        const Vec d{.048,y*.97,.562}, e{-.063,y,.533};
        const auto webbing=[&](Vec p,Vec q){
            g.quad({p.x,p.y-.009,p.z},{q.x,q.y-.009,q.z},
                   {q.x,q.y+.009,q.z},{p.x,p.y+.009,p.z},trim);
        };
        webbing(a,b);
        webbing(b,c);
        webbing(c,d);
        webbing(d,e);
    }
}
}

void FootTraffic::rebuild(const std::vector<Building>& buildings)
{
    using Lot = std::pair<int, int>;
    std::map<Lot, std::string> lots;
    int demand = 0;
    for (const auto& b : buildings)
    {
        lots[{b.x,b.z}] = b.type;
        if (b.type != "road" && b.type != "bridge")
            demand += FrontageActivity(b.type) + (b.level - 1);
    }
    routes.clear();
    poses.clear();
    if (!demand) return;

    const std::string empty;
    const auto type = [&](int axis, int along, int row) -> const std::string& {
        const auto it = lots.find(axis ? Lot{row,along} : Lot{along,row});
        return it == lots.end() ? empty : it->second;
    };
    const auto street = [](const std::string& id) { return id == "road" || id == "bridge"; };
    std::vector<Frontage> blocks;
    for (int axis : {0,1}) for (int side : {-1,1})
    {
        const auto sidewalk = [&](int x, int row) {
            return type(axis,x,row) == "road" && !street(type(axis,x,row+side)) &&
                (street(type(axis,x-1,row)) || street(type(axis,x+1,row)));
        };
        for (const auto& pair : lots)
        {
            if (pair.second != "road") continue;
            const int start = axis ? pair.first.second : pair.first.first;
            const int row = axis ? pair.first.first : pair.first.second;
            if (!sidewalk(start,row) || sidewalk(start-1,row)) continue;
            int finish = start, activity = 0;
            do
            {
                activity += FrontageActivity(type(axis,finish,row+side));
                ++finish;
            } while (sidewalk(finish,row));
            --finish;
            if (!activity) continue;
            // At a blind end the sidewalk wraps around the asphalt at 2.52 m.
            // At a through end stop before the next junction or bridge tile.
            const double first = start*10. - (street(type(axis,start-1,row)) ? 4.23 : 1.78);
            const double last = finish*10. + (street(type(axis,finish+1,row)) ? 4.23 : 1.78);
            const unsigned key = MixWalker(unsigned(start)*0xa161caa9u ^ unsigned(row)*0x9a34e1b5u
                ^ unsigned(axis*2+(side+1)/2)*0x7eb610d9u);
            blocks.push_back({axis,side,row,first,last,activity,key});
        }
    }
    // Keep active shops and civic frontages populated first, then residential streets.
    std::sort(blocks.begin(),blocks.end(),[](const Frontage& a,const Frontage& b) {
        if (a.activity != b.activity) return a.activity > b.activity;
        return a.order < b.order;
    });
    const int target = std::clamp((demand+3)/4,1,80);
    for (int pass = 0; pass < 6 && int(routes.size()) < target; ++pass)
    {
        for (const auto& block : blocks)
        {
            if (int(routes.size()) >= target) break;
            const double length = block.end - block.begin;
            const int count = std::clamp(int(length/8.),1,std::min(6,block.activity));
            if (pass >= count) continue;
            const unsigned hash = MixWalker(block.order + (pass+1)*0xc94f64abu);
            // Independent stretches do not overlap, even when two people reverse.
            const double segment = length / count;
            const double a = block.begin + segment*pass + .25 + (hash%87)*.009;
            const double b = block.begin + segment*(pass+1) - .25 - ((hash>>7)%83)*.008;
            const double across = block.row*10. + block.side*(2.875 + ((hash>>16)%100)*.0013);
            const double duration = (b-a)/(.52 + (hash%27)*.01);
            const double pause = .32 + ((hash>>3)%14)*.065;
            const double phase = (duration+pause)*2.*((hash>>8)%1000)*.001;
            const int seed = int(hash & 0x7fffffffu);
            routes.push_back({block.axis?across:a,block.axis?a:across,
                block.axis?across:b,block.axis?b:across,duration,pause,phase,seed});
        }
    }
    poses.resize(routes.size());
    update(0.);
}

void FootTraffic::update(double dt)
{
    if (dt > 0 && std::isfinite(dt)) clockSeconds += dt;
    for (std::size_t i = 0; i < routes.size(); ++i)
    {
        const auto& r = routes[i];
        const double half = r.duration+r.pause;
        const double cycle = std::fmod(clockSeconds+r.phase,2.*half);
        const bool returning = cycle >= half;
        const double t = returning ? cycle-half : cycle;
        // Integrate a linear speed ramp at each endpoint. The middle of the
        // walk is constant-speed so the material's stride stays consistent.
        const double ramp = std::min(.42,r.duration*.18);
        double d = 1.;
        if (t < ramp) d = t*t/(2.*ramp*(r.duration-ramp));
        else if (t < r.duration-ramp) d = (t-.5*ramp)/(r.duration-ramp);
        else if (t < r.duration)
        {
            const double remain = r.duration-t;
            d -= remain*remain/(2.*ramp*(r.duration-ramp));
        }
        if (returning) d = 1.-d;
        const double turn = std::clamp((t-r.duration)/r.pause,0.,1.);
        const double facing = (r.x0 == r.x1 ? 90. : 0.) + (returning?180.:0.)
            + 180.*turn*turn*(3.-2.*turn);
        poses[i] = {r.x0+(r.x1-r.x0)*d,r.y0+(r.y1-r.y0)*d,
            facing>180.?facing-360.:facing,r.seed};
    }
}

void AddWalker(Geometry& g, int seed)
{
    constexpr Color shirts[] = {0x4b7a85,0x747a68,0xb26248,0xd8dad4,0x4d6582,0xa39579,
        0xac8154,0x6d5667,0x46625a,0x6c94aa,0xc7ad82,0x875455};
    constexpr Color bottoms[] = {0x343f52,0x384c5d,0x555653,0x827566,0x3a3a40,0x55677b};
    constexpr Color complexions[] = {0xd8a37f,0xa86f4d,0xbb855f,0xe6b28a,0xc48b68,0x976444};
    constexpr Color hairColors[] = {0x2c2929,0x48342b,0x34302c,0x292825,0x5c4432,0x82766b};
    const unsigned v = MixWalker(unsigned(seed));
    const bool office = (v%5)==0, coat = !office && (v%6)==2, pack = ((v>>8)%5)==2;
    const bool jacket = coat || (office && (v&1u)) || v%7==3;
    const bool hood = !office && !jacket && !pack && (v>>16)%4==1;
    const bool longSleeves = office || jacket || hood || (v>>12)%5==0;
    const bool tucked = office || (!coat && !hood && (v%4)==1);
    const bool sneakers = !office && (v>>17)%3!=0;
    const bool wideLeg = !office && (v>>19)%4==2;
    const Color shirt = office?0xe3e7dc:shirts[(v>>4)%12];
    const Color pants = office?0x343b46:bottoms[(v>>9)%6];
    const Color skin = complexions[(v>>13)%6], hair = hairColors[(v>>17)%6];
    const Color shoes = !office && ((v>>11)%4==0)?0xd2ccbb:0x372f2a;
    const Color outer = jacket ? (office?pants:ClothShade(shirt,0x2c3441,38)) : shirt;
    const Color edging = ClothShade(outer,0x1c252f,31);
    const Color collarTone = jacket?ClothShade(outer,0xc4c8c0,23):ClothShade(shirt,0x292c30,14);
    const double bulk = .92 + .01*((v>>21)%16);
    const double waistFit = (jacket||hood?.091:.081)+.0008*((v>>13)%10);
    const double hipWidth = .091+.0007*((v>>18)%11);
    const double sleeveDrop = longSleeves?.59:.58+.004*((v>>12)%11);
    const double elbowFlex = .008*((v>>26)%5);
    const double depth = (.0008*((v>>16)%10))+(hood?.009:0.);
    const double hem = coat?.369:hood?.432:jacket?.424:.433+.002*((v>>17)%10);
    const auto first = g.faces.size();

    const Section hip{-.004,0,.45,.066,hipWidth*bulk}, waist{-.003,0,.53,.059+depth,waistFit*bulk};
    const Section rib{.001,0,.603,.066+.53*depth,.094*bulk}, chest{.004,0,.661,.069+.45*depth,.102*bulk};
    const Section shoulderLine{.003,0,.704,.059,.105*bulk}, collar{.006,0,.744,.041,.052};
    if(tucked)Shape<12>(g,hip,waist,outer);
    else ShirtDrape(g,{-.005,0,hem,.071+depth,(hipWidth+(coat?.012:.004))*bulk},
                      waist,outer,ClothShade(outer,edging,46),double(v%31)*.23);
    Shape<10>(g,{-.008,0,.409,.052,.078*bulk},hip,pants);
    Shape<12>(g,waist,rib,outer);
    Shape<12>(g,rib,chest,outer);
    Shape<12>(g,chest,shoulderLine,outer);
    Shape<12>(g,shoulderLine,collar,outer,true);
    if(tucked)
    {
        Shape<10>(g,{-.004,0,.448,.069,(hipWidth+.003)*bulk},{-.004,0,.464,.069,(hipWidth+.003)*bulk},0x48362d);
        g.box({.065,0,.456},{.006,.028,.015},0xa8a394);
    }
    Shape<10>(g,{.006,0,.734,.034,.036},{.012,0,.792,.028,.03},skin);
    Shape<10>(g,{.005,0,.737,.046,.054},{.007,0,.749,.037,.041},collarTone);
    if(hood)Hood(g,outer,edging);
    if(jacket || office)
    {
        const Vec knot{.057,0,.744}, vneck{.077,0,.622};
        for(double side:{-1.,1.})
        {
            const Vec outerCollar{.051,side*.043,.723}, lapel{.071,side*.048,.67};
            const Vec innerCollar{.066,side*.022,.702}, shirtEdge{.077,side*.024,.67};
            const auto panel=[&](Vec a,Vec b,Vec c,Color tone){
                if(side>0)g.triangle(a,b,c,tone);else g.triangle(c,b,a,tone);
            };
            panel(knot,vneck,shirtEdge,shirt);
            panel(knot,shirtEdge,innerCollar,shirt);
            panel(knot,innerCollar,outerCollar,0xe6e1d7);
            if(jacket)
            {
                panel(outerCollar,innerCollar,lapel,collarTone);
                panel(lapel,innerCollar,{.062,0,.543},edging);
                panel({.062,0,.543},shirtEdge,lapel,collarTone);
            }
        }
        if (office)
        {
            g.quad({.08,-.009,.641},{.08,.009,.641},{.063,.006,.739},{.063,-.006,.739},0x81423b);
            g.triangle({.072,0,.588},{.08,.009,.641},{.08,-.009,.641},0x643239);
        }
    }
    else if((v>>3)%3==0 && !hood)
    {
        Shape<12>(g,{.004,0,.63,.071+.5*depth,.103*bulk},{.004,0,.652,.072+.5*depth,.104*bulk},collarTone);
        Shape<12>(g,{.004,0,.617,.07+.5*depth,.1*bulk},{.004,0,.623,.071+.5*depth,.101*bulk},edging);
    }
    const auto headStart=g.faces.size();
    Portrait(g,skin,hair,pants,v>>3);
    // A small, persistent glance and natural forward head carriage keep
    // adjacent walkers from sharing precisely the same mannequin posture.
    const double look=(int((v>>11)%25)-12)*.014;
    const double c=std::cos(look),s=std::sin(look);
    for(auto i=headStart;i<g.faces.size();++i)
    {
        auto& face=g.faces[i];
        for(auto* p:{&face.a,&face.b,&face.c})
        {
            const double x=p->x-.01, y=p->y;
            p->x=.016+c*x-s*y;
            p->y=s*x+c*y;
            p->z-=.003+.034*x;
        }
    }
    if(pack) Rucksack(g,bulk,pants,ClothShade(pants,0x1d272e,37));

    for (double sign : {-1.,1.})
    {
        const Color leg = sign>0 ? 0x40000000u : 0x80000000u;
        const Color arm = sign>0 ? 0x80000000u : 0x40000000u;
        const Section ankle{-.004,sign*.05,.047,wideLeg?.044:.031,wideLeg?.04:.03};
        const Section calf{-.009,sign*.049,.15,wideLeg?.046:.038,wideLeg?.041:.035};
        const Section knee{.009,sign*.047,.24,wideLeg?.044:.036,wideLeg?.04:.034};
        const Section thigh{.001,sign*.045,.371,.048,.042*bulk};
        const Section seat{-.006,sign*.04,.452,.049,.041*bulk};
        Shape<8>(g,ankle,calf,pants|leg);
        Shape<8>(g,calf,knee,pants|leg);
        Shape<8>(g,knee,thigh,pants|leg);
        Shape<8>(g,thigh,seat,pants|leg,true);
        const Section sole{.022,sign*.05,0,.071,.035}, welt{.022,sign*.05,.014,.071,.035};
        const Section vamp{.018,sign*.05,.036,.066,.032};
        Shape<8>(g,sole,welt,(sneakers?0xcac9bf:0x282a2b)|leg);
        Shape<8>(g,welt,vamp,shoes|leg);
        Shape<8>(g,vamp,{-.004,sign*.05,.061,.037,.03},shoes|leg,true);
        const Section shoulder{.003,sign*.085*bulk,.711,.039,.032};
        const Section upperArm{-.003,sign*.099*bulk,.675,.044,.036};
        const Section cuff{-.014,sign*.115*bulk,sleeveDrop,.033,.032};
        const Section elbow{-.021,sign*.12*bulk,.555,.029,.027};
        const Section forearm{-.008+elbowFlex*.32,sign*.124*bulk,.508,.029,.025};
        const Section wrist{.023+elbowFlex,sign*.124*bulk,.427+elbowFlex*.34,.019,.017};
        const Color sleeve=(longSleeves?outer:skin)|arm;
        Shape<8>(g,shoulder,{.003,sign*.069*bulk,.728,.025,.021},outer|arm,true);
        Shape<8>(g,upperArm,shoulder,outer|arm);
        Shape<8>(g,cuff,upperArm,outer|arm);
        Shape<6>(g,elbow,cuff,sleeve);
        Shape<6>(g,forearm,elbow,sleeve);
        Shape<6>(g,wrist,forearm,sleeve);
        if(longSleeves)
            Shape<7>(g,{wrist.x,sign*.124*bulk,wrist.z-.002,.022,.021},
                {wrist.x-.007,sign*.124*bulk,wrist.z+.019,.023,.022},edging|arm);
        else
            Shape<6>(g,{-.014,cuff.y,cuff.z-.006,.035,.034},
                {-.013,cuff.y,cuff.z+.007,.036,.034},edging|arm);
        const Section knuckles{wrist.x+.008,sign*.124*bulk,wrist.z-.036,.023,.016};
        Shape<7>(g,{wrist.x+.006,sign*.124*bulk,wrist.z-.067,.011,.011},knuckles,skin|arm);
        Shape<7>(g,knuckles,wrist,skin|arm);
        Shape<5>(g,{wrist.x+.035,sign*.115*bulk,wrist.z-.044,.006,.006},
            {wrist.x+.012,sign*.119*bulk,wrist.z-.017,.011,.009},skin|arm,true);
    }
    const double scale = .945+.001*((v>>7)%111);
    for (auto i=first;i<g.faces.size();++i)
    {
        auto& face = g.faces[i];
        for (auto* p : {&face.a,&face.b,&face.c})
        {
            p->x*=scale;
            p->y*=scale;
            p->z*=scale;
        }
    }
}
}
