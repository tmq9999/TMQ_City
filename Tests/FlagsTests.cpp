#include "../Source/TMQCity/Geometry/Flags.h"
#include "../Source/TMQCity/Model/CitySim.h"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {
using namespace TMQ;
bool close(double a,double b) { return std::abs(a-b)<1.e-8; }
Vec difference(Vec a,Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
double dot(Vec a,Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec cross(Vec a,Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
bool gold(const FlagVertex& v) { return ((v.color>>8)&255u)>150u; }
}

int main() {
    using namespace TMQ;
    const auto sites=FlagSites({{-1,0,"hall"},{0,0,"road"},{-1,-1,"road"},
                                {2,3,"arsenal"},{2,4,"bridge"},{0,5,"school"},
                                {-1,5,"road"},{5,7,"barracks"},{5,6,"road"}});
    assert(sites.size()==4);
    assert(close(sites[0].hoist.x,-10.52) && close(sites[0].hoist.y,0.) && close(sites[0].hoist.z,12.88));
    assert(close(sites[1].hoist.x,23.45) && close(sites[1].hoist.y,32.04));
    assert(close(sites[2].hoist.x,-1.04) && close(sites[2].hoist.y,48.06));
    assert(close(sites[3].hoist.x,46.81) && close(sites[3].hoist.y,68.05));
    FlagMesh mesh;
    UpdateVietnamFlags(mesh,{sites[0]},0.);
    const auto topology=mesh.indices;
    assert(!topology.empty() && topology.size()%3==0);
    double area=0.,star=0.;
    for(std::size_t i=0;i<topology.size();i+=3) {
        const auto& a=mesh.vertices.at(topology[i]);
        const auto& b=mesh.vertices.at(topology[i+1]);
        const auto& c=mesh.vertices.at(topology[i+2]);
        const double tri=.5*((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u));
        assert(tri>1.e-12);
        assert(gold(a)==gold(b) && gold(b)==gold(c));
        area+=tri;
        if(gold(a)) star+=tri;
    }
    assert(close(area,1.));
    assert(close(star,5.*.2*.2*.38196601125010515*std::sin(3.141592653589793/5.)*1.5));
    double maxFly=-1.e9,minFly=1.e9;
    for(int frame=0;frame<=300;++frame) {
        UpdateVietnamFlags(mesh,{sites[0]},frame*.067);
        assert(topology==mesh.indices);
        for(const auto& v:mesh.vertices) {
            assert(close(dot(v.normal,v.normal),1.) && close(dot(v.tangent,v.tangent),1.));
            assert(close(dot(v.normal,v.tangent),0.));
            if(v.u==0.) {
                assert(close(v.position.x,sites[0].hoist.x) && close(v.position.y,sites[0].hoist.y));
                assert(close(v.position.z,sites[0].hoist.z-1.44*v.v));
            }
            if(v.u==1. && v.v==0.) {
                minFly=std::min(minFly,v.position.y);
                maxFly=std::max(maxFly,v.position.y);
            }
        }
        for(std::size_t i=0;i<topology.size();i+=3) {
            const auto& a=mesh.vertices[topology[i]];
            const auto& b=mesh.vertices[topology[i+1]];
            const auto& c=mesh.vertices[topology[i+2]];
            const auto n=cross(difference(b.position,a.position),difference(c.position,a.position));
            assert(dot(n,a.normal)>0.);
        }
    }
    assert(maxFly-minFly>.19);
    const auto vertices=mesh.vertices.size();
    UpdateVietnamFlags(mesh,sites,1.);
    assert(mesh.vertices.size()==vertices*4 && mesh.indices.size()==topology.size()*4);
    for(auto i:mesh.indices) assert(i<mesh.vertices.size());
    UpdateVietnamFlags(mesh,{},0.);
    assert(mesh.vertices.empty() && mesh.indices.empty());
    std::cout<<"Flags: "<<vertices<<" indexed vertices, "<<topology.size()/3
             <<" triangles per flag. Checked seams, star, hoist, normals and wind for 301 frames.\n";
}
