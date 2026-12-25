#include "../Source/TMQCity/Geometry/Skyline.h"
#include "../Source/TMQCity/Geometry/Landmarks.h"
#include "../Source/TMQCity/Geometry/DinnerCruise.h"
#include "../Source/TMQCity/Geometry/Promenade.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>

namespace {
using namespace TMQ;

struct Model {
    const char* name;
    void (*add)(Geometry&);
    std::size_t minFaces,maxFaces;
    Vec lower,upper,minSpan;
};

bool same(Vec a,Vec b) { return a.x==b.x && a.y==b.y && a.z==b.z; }
bool finite(Vec p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
Vec difference(Vec a,Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
double areaSquared(Vec u,Vec v) {
    const double x=u.y*v.z-u.z*v.y,y=u.z*v.x-u.x*v.z,z=u.x*v.y-u.y*v.x;
    return .25*(x*x+y*y+z*z);
}

bool check(const Model& model) {
    const auto fail=[&](const char* message) {
        std::cerr<<model.name<<": "<<message<<'\n';
        return false;
    };
    Geometry mesh,repeat;
    model.add(mesh);
    // Composition with other scenery must preserve the existing mesh and
    // must not change the procedural choices made by this generator.
    repeat.triangle({0,0,0},{1,0,0},{0,1,0},0x123456);
    model.add(repeat);
    const auto count=mesh.faces.size();
    if(count<model.minFaces || count>model.maxFaces) {
        std::cerr<<model.name<<": unexpected triangle count "<<count<<'\n';
        return false;
    }
    if(repeat.faces.size()!=count+1 || repeat.faces[0].color!=0x123456 ||
       repeat.sprigs.size()!=mesh.sprigs.size()) return fail("geometry was overwritten or changed size");
    Vec lo=model.upper,hi=model.lower;
    std::size_t lights=0,leds=0,opaque=0,collapsed=0;
    bool flag=false,ribbon=false,crown=false;
    for(std::size_t i=0;i<count;++i) {
        const auto& face=mesh.faces[i];
        const auto& other=repeat.faces[i+1];
        for(Vec p:{face.a,face.b,face.c}) {
            if(!finite(p)) return fail("non-finite triangle coordinate");
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        if(face.color!=other.color || !same(face.a,other.a) || !same(face.b,other.b) || !same(face.c,other.c))
            return fail("different triangles on repeat generation");
        // Converging hull courses can close to a point. Count loss of
        // usable surface without outlawing coincident tips or reversed faces.
        if(areaSquared(difference(face.b,face.a),difference(face.c,face.a))<1e-20) {
            ++collapsed;
            continue;
        }
        const auto tag=face.color>>24;
        const bool hasColor=(face.color&0xffffffu)!=0;
        if(tag==0) ++opaque;
        if(tag==2 && hasColor) ++lights;
        if(tag==3 && hasColor) ++leds;
        flag|=face.color==MediaFlag;
        ribbon|=face.color==MediaRibbon;
        crown|=face.color==MediaCrown;
    }
    if(collapsed>count/100) return fail("more than 1% of the surfaces collapsed");
    if(opaque<count/10 || lights<100 || leds<12) return fail("missing solid surfaces, room lights or LED fixtures");
    if(model.add==AddLandmarks && !(flag && ribbon && crown)) return fail("missing animated media channels");
    const Vec span=difference(hi,lo);
    if(lo.x<model.lower.x || lo.y<model.lower.y || lo.z<model.lower.z ||
       hi.x>model.upper.x || hi.y>model.upper.y || hi.z>model.upper.z ||
       span.x<model.minSpan.x || span.y<model.minSpan.y || span.z<model.minSpan.z) {
        std::cerr<<model.name<<": bounds ("<<lo.x<<", "<<lo.y<<", "<<lo.z<<") to ("
                 <<hi.x<<", "<<hi.y<<", "<<hi.z<<") outside the expected envelope\n";
        return false;
    }
    if(model.add==AddDinnerCruise && !(lo.z<0 && hi.z>0)) return fail("hull no longer crosses the waterline");
    for(std::size_t i=0;i<mesh.sprigs.size();++i) {
        const auto& a=mesh.sprigs[i];
        const auto& b=repeat.sprigs[i];
        if(!finite(a.root) || !finite(a.tip) || !finite(a.halfWidth) ||
           areaSquared(difference(a.tip,a.root),a.halfWidth)==0) return fail("invalid leaf card");
        if(!same(a.root,b.root) || !same(a.tip,b.tip) || !same(a.halfWidth,b.halfWidth) || a.tint!=b.tint)
            return fail("different foliage on repeat generation");
    }
    std::cout<<model.name<<": "<<count<<" triangles, "<<lights<<" lit, "<<leds<<" LED, "
             <<mesh.sprigs.size()<<" leaf cards.\n";
    return true;
}

bool checkQuayTraffic() {
    constexpr int cars=25;
    constexpr double loop=111.4,dt=.1;
    std::array<Vec,cars> previous{},positions{};
    std::array<double,cars> halfLength{},halfWidth{};
    std::array<int,cars> crossings{};
    std::size_t carFaces=0;
    const auto fail=[](int index,const char* message) {
        std::cerr<<"Quay car "<<index<<": "<<message<<'\n';
        return false;
    };
    for(int i:{-1,cars}) {
        Geometry invalid;
        AddQuayCar(invalid,i);
        if(!invalid.faces.empty() || !same(QuayCarPosition(i,1.),{})) return fail(i,"unexpected out-of-range car");
    }
    for(int i=0;i<cars;++i) {
        Geometry car;
        AddQuayCar(car,i);
        carFaces+=car.faces.size();
        double height=0;
        bool headlamps=false,taillamps=false;
        for(const Face& face:car.faces) {
            for(Vec p:{face.a,face.b,face.c}) {
                if(!finite(p)) return fail(i,"non-finite local geometry");
                halfWidth[i]=std::max(halfWidth[i],std::abs(p.x));
                halfLength[i]=std::max(halfLength[i],std::abs(p.y));
                height=std::max(height,p.z);
            }
            // Identify white headlights and red rear lights by hue. The
            // meshes are already facing their travel direction at the origin.
            if((face.color>>24)==3 && (face.color&0xff0000u)>=0xc00000u) {
                const double forward=(i<13?-1.:1.)*face.a.y;
                if(forward>1. && (face.color&255u)>140u) headlamps=true;
                if(forward< -1. && (face.color&255u)<120u) taillamps=true;
            }
        }
        if(halfLength[i]<1.6 || halfLength[i]>2.55 || halfWidth[i]<.65 || halfWidth[i]>1.11 ||
           height<1. || height>2.3) return fail(i,"unexpected size or non-local origin");
        if(!(headlamps && taillamps)) return fail(i,"missing lights or reversed body");
    }
    Geometry fixed,emptyRoad;
    AddPromenade(fixed,true);
    AddPromenade(emptyRoad,false);
    if(emptyRoad.faces.empty() || fixed.faces.size()!=emptyRoad.faces.size()+carFaces ||
       fixed.sprigs.size()!=emptyRoad.sprigs.size()) {
        std::cerr<<"Promenade: omitting static traffic should remove just the 25 cars.\n";
        return false;
    }
    // Follow each vehicle for over two full laps. Compare separations on
    // the closed lane as well as across it, including the frame of a wrap.
    for(int tick=0;tick<=500;++tick) {
        for(int i=0;i<cars;++i) {
            const double seconds=tick*dt;
            const Vec p=QuayCarPosition(i,seconds);
            positions[i]=p;
            if(!finite(p) || std::abs(p.z)>1e-8 || std::abs(p.y)>loop*.5+1e-6 ||
               std::abs(p.x-(i<13?7.374:9.63))>.1) return fail(i,"position off the quay lane");
            if(tick) {
                const double dy=p.y-previous[i].y;
                if(std::abs(dy)>loop*.5) ++crossings[i];
                const double speed=std::remainder(dy,loop)/dt;
                if(std::abs(speed-(i<13?-5.35:5.95))>.1) return fail(i,"stopped, reversed or jumped");
            }
            for(int j=0;j<i;++j) {
                const double dx=std::abs(p.x-positions[j].x);
                const double dy=std::abs(std::remainder(p.y-positions[j].y,loop));
                if(dx<halfWidth[i]+halfWidth[j] && dy<halfLength[i]+halfLength[j])
                    return fail(i,"overlapping vehicles");
            }
        }
        previous=positions;
    }
    for(int i=0;i<cars;++i) if(crossings[i]<2) return fail(i,"did not complete two laps");
    std::cout<<"Quay traffic: 25 cars, two lanes, 50 seconds including loop crossings.\n";
    return true;
}
}

int main() {
    // Loose budgets and bounding envelopes catch missing districts and
    // accidental units changes without locking artistic detail to one mesh.
    const Model models[]={
        {"Skyline",AddSkylineBackdrop,30000,400000,{-140,-100,-3},{-26,100,55},{60,140,24}},
        {"Landmarks",AddLandmarks,10000,300000,{-45,-75,-3},{5,75,70},{12,67,36}},
        {"Dinner cruise",AddDinnerCruise,3000,140000,{-7,-2.5,-1.5},{7,2.5,8},{11,2.8,3.5}},
        {"Promenade",AddPromenade,12000,400000,{-10,-70,-4},{28,70,28},{15,100,7}}
    };
    for(const auto& model:models) if(!check(model)) return 1;
    return checkQuayTraffic()?0:1;
}
