#include "../Source/TMQCity/Geometry/Architecture.h"
#include "../Source/TMQCity/Geometry/Geometry.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace {
using namespace TMQ;

bool same(Vec a, Vec b) { return a.x==b.x && a.y==b.y && a.z==b.z; }
Vec delta(Vec a,Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
double areaSquared(const Face& f) {
    const Vec u=delta(f.b,f.a),v=delta(f.c,f.a);
    const double x=u.y*v.z-u.z*v.y,y=u.z*v.x-u.x*v.z,z=u.x*v.y-u.y*v.x;
    return .25*(x*x+y*y+z*z);
}
bool valid(const Geometry& g, const Geometry& repeat) {
    if(g.faces.size()<100 || g.faces.size()!=repeat.faces.size()) return false;
    double height=0;
    for(std::size_t i=0;i<g.faces.size();++i) {
        const auto& f=g.faces[i];
        const auto& other=repeat.faces[i];
        const unsigned material=f.color>>24;
        if(material!=0u && material!=1u && material!=2u && material!=0x10u && material!=0x20u && material!=0x40u) return false;
        if(!same(f.a,other.a) || !same(f.b,other.b) || !same(f.c,other.c) ||
           f.color!=other.color || areaSquared(f)<1e-14) return false;
        for(Vec p:{f.a,f.b,f.c}) {
            if(!std::isfinite(p.x+p.y+p.z) || std::abs(p.x)>4.95 || std::abs(p.y)>4.95 ||
               p.z<-.05 || p.z>35) {
                std::cerr<<"Vertex outside lot: "<<p.x<<", "<<p.y<<", "<<p.z<<"\n";
                return false;
            }
            height=std::max(height,p.z);
        }
    }
    return height>=1.6;
}
}

int main() {
    unsigned count=0;
    std::size_t worst=0;
    for(const std::string type:{"house","shop","hall","factory","arsenal","farm","power",
                                "water","park","clinic","school","lab","barracks","airbase"}) {
        for(int level=1;level<=3;++level) {
            for(int seed=-16;seed<32;++seed) {
                TMQ::Geometry g,repeat;
                TMQ::AddBuilding(g,type,level,seed);
                TMQ::AddBuilding(repeat,type,level,seed);
                if(!valid(g,repeat)) {
                    std::cerr<<"Invalid architecture: "<<type<<" level "<<level<<" seed "<<seed<<"\n";
                    return 1;
                }
                if(type=="shop" && level>1) {
                    const auto has=[&](TMQ::Color tag) {
                        return std::any_of(g.faces.begin(),g.faces.end(),[&](const auto& f){return f.color==tag;});
                    };
                    if(!has(TMQ::TowerRim)||!has(TMQ::TowerFin)||!has(TMQ::TowerCrown)||
                       !has(TMQ::TowerCove)||has(TMQ::TowerBeacon)!=(level==3)) {
                        std::cerr<<"Lost tower fixtures at level "<<level<<" seed "<<seed<<"\n";
                        return 1;
                    }
                }
                worst=std::max(worst,g.faces.size());
                ++count;
            }
        }
    }
    TMQ::Geometry road;
    TMQ::AddBuilding(road,"road",1,0);
    if(!road.faces.empty()) return 1;
    std::cout<<"Architecture: "<<count<<" deterministic models, max "<<worst<<" triangles per lot.\n";
    return 0;
}
