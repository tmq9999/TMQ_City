#include "Flags.h"
#include "Architecture.h"
#include "../Model/CitySim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace TMQ {
namespace cloth {
constexpr double Pi=3.14159265358979323846;
constexpr double Ratio=2./3.;
constexpr double Eps=1.e-8;

Vec add(Vec a,Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec sub(Vec a,Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec mul(Vec a,double k) { return {a.x*k,a.y*k,a.z*k}; }
Vec lerpV(Vec a,Vec b,double t) { return add(a,mul(sub(b,a),t)); }
Vec unit(Vec a) { return mul(a,1./std::sqrt(std::max(1.e-24,a.x*a.x+a.y*a.y+a.z*a.z))); }
Vec cross(Vec a,Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }

struct UV { double u,v; };
struct Edge { double left,right; };
enum class Dye { Crimson,Gold,Hem,Binding };

Color pigment(Dye dye,double u,double v) {
    const Color fabric=dye==Dye::Gold?0xffdf24u:
        dye==Dye::Binding?0xc21921u:dye==Dye::Hem?0xd0161cu:0xe31b21u;
    // Slightly darker near the stitched binding. All large-scale shading is
    // left to the fabric shader and the actual curvature of the moving mesh.
    const double value=.974+.017*u+.009*std::cos(v*Pi);
    Color result=0;
    for(int shift:{0,8,16})
        result|=static_cast<Color>(std::round(((fabric>>shift)&255u)*value))<<shift;
    return result;
}

// Triangulate the complete pattern once. Each star edge is an actual edge of
// the cloth. Adjacent colours duplicate only their boundary vertices so the
// gold insignia is crisp on both faces, even when a fold passes through it.
FlagMesh makePattern() {
    FlagMesh mesh;
    constexpr int Columns=38,Rows=19;
    constexpr double TopSeam=.014,Binding=.019,FlySeam=.989;
    std::array<UV,10> star{};
    std::vector<double> us{0.,Binding,FlySeam,1.};
    for(int i=1;i<Columns;++i) us.push_back(double(i)/Columns);
    for(int i=0;i<10;++i) {
        const double t=i*Pi/5.;
        // One point straight up, tips on a circle of radius 1/5 the fly.
        const double r=.2*(i%2?.38196601125010515:1.);
        star[i]={.5+r*std::sin(t),.5-r*std::cos(t)/Ratio};
        us.push_back(star[i].u);
    }
    auto sortUnique=[](std::vector<double>& values) {
        std::sort(values.begin(),values.end());
        values.erase(std::unique(values.begin(),values.end(),
                     [](double a,double b){return std::abs(a-b)<Eps;}),values.end());
    };
    sortUnique(us);
    auto cut=[](UV a,UV b,double x) {
        return a.v+(x-a.u)*(b.v-a.v)/(b.u-a.u);
    };
    std::vector<std::vector<double>> lines(us.size());
    for(std::size_t column=0;column<us.size();++column) {
        auto& ys=lines[column];
        ys={0.,TopSeam,1.-TopSeam,1.};
        for(int j=1;j<Rows;++j) ys.push_back(double(j)/Rows);
        for(int j=0;j<10;++j) {
            const auto a=star[j],b=star[(j+1)%10];
            if(us[column]>=std::min(a.u,b.u)-Eps && us[column]<=std::max(a.u,b.u)+Eps)
                ys.push_back(cut(a,b,us[column]));
        }
        sortUnique(ys);
    }
    std::map<std::tuple<std::size_t,std::size_t,Dye>,std::uint32_t> vertexIds;
    auto vertex=[&](std::size_t column,std::size_t row,Dye dye) {
        const auto key=std::make_tuple(column,row,dye);
        const auto found=vertexIds.find(key);
        if(found!=vertexIds.end()) return found->second;
        const auto n=static_cast<std::uint32_t>(mesh.vertices.size());
        const double u=us[column],v=lines[column][row];
        mesh.vertices.push_back({{},{},{},u,v,pigment(dye,u,v)});
        vertexIds.emplace(key,n);
        return n;
    };
    auto rowAt=[&](std::size_t col,double v) {
        const auto& line=lines[col];
        return std::size_t(std::lower_bound(line.begin(),line.end(),v-Eps)-line.begin());
    };
    for(std::size_t i=0;i+1<us.size();++i) {
        const double a=us[i],b=us[i+1],mid=.5*(a+b);
        std::vector<Edge> edges{{0.,0.},{TopSeam,TopSeam},{1.-TopSeam,1.-TopSeam},{1.,1.}};
        for(int j=0;j<10;++j) {
            const auto l=star[j],r=star[(j+1)%10];
            if(mid>std::min(l.u,r.u)&&mid<std::max(l.u,r.u))
                edges.push_back({cut(l,r,a),cut(l,r,b)});
        }
        std::sort(edges.begin(),edges.end(),[](Edge x,Edge y){return x.left+x.right<y.left+y.right;});
        for(std::size_t j=0;j+1<edges.size();++j) {
            const auto hi=edges[j],lo=edges[j+1];
            const Dye dye=mid<Binding?Dye::Binding:
                (mid>FlySeam||j==0||j+2==edges.size())?Dye::Hem:(j%2==0?Dye::Gold:Dye::Crimson);
            auto left=rowAt(i,hi.left),right=rowAt(i+1,hi.right);
            const auto lastLeft=rowAt(i,lo.left),lastRight=rowAt(i+1,lo.right);
            // Walk the two columns together. Choose the shorter diagonal so
            // slim star tips and narrow stitched edges stay well conditioned.
            while(left<lastLeft||right<lastRight) {
                const auto ul=vertex(i,left,dye),ur=vertex(i+1,right,dye);
                const bool descendLeft=right==lastRight ||
                    (left<lastLeft && std::abs(lines[i][left+1]-lines[i+1][right])<=
                                      std::abs(lines[i][left]-lines[i+1][right+1]));
                const auto down=descendLeft?vertex(i,++left,dye):vertex(i+1,++right,dye);
                mesh.indices.insert(mesh.indices.end(),{ul,ur,down});
            }
        }
    }
    return mesh;
}

// Integrate the changing tangent along each horizontal strip instead of
// translating vertices sideways. This preserves fabric length as gusts roll
// from the fixed hoist to the free edge, and gives the fly natural foreshortening.
struct Wind {
    static constexpr int Along=42,Down=16;
    Vec grid[Down+1][Along+1];
    Wind(const FlagSite& site,double seconds) {
        const double phase=site.phase;
        const double gust=.5+.29*std::sin(seconds*1.17+phase)+.17*std::sin(seconds*2.03+.54*phase);
        const double heading=-.247+.136*std::sin(.795*seconds)+.047*std::sin(1.82*seconds+phase);
        const double travel=seconds*5.89+.49*std::sin(seconds*1.14)+phase;
        const double scale=site.width/Along;
        const double eddy=1.52*travel+.31*std::sin(2.81*seconds+phase);
        const double crest=.43*std::sin(1.43*seconds+.5*phase);
        for(int j=0;j<=Down;++j) {
            const double v=double(j)/Down;
            const double bias=v-.5;
            const double hem=4.*bias*bias;
            const double lag=.81*v+.31*std::sin(v*3.5+seconds*1.11);
            grid[j][0]=add(site.hoist,{0.,0.,-v*Ratio*site.width});
            for(int i=1;i<=Along;++i) {
                const double u=(i-.5)/Along;
                const double loose=u*u*u,corner=loose*hem;
                const double wave=7.85*u-travel+lag+.44*loose*std::sin(4.46*v+.51*travel);
                // Diagonal creases sweep across the main billow. Farther
                // from the halyard the two unsupported corners shed smaller
                // travelling curls at different times, instead of swinging
                // up and down together as a rigid edge.
                const double diagonal=15.81*u-eddy-4.57*v+.46*std::sin(wave);
                const double flutter=26.9*u-2.17*travel+6.38*v+crest;
                const double twist=9.63*u-.77*travel-4.29*v;
                const double angle=heading+(.18+.396*u+.098*gust)*std::sin(wave)
                    +(.061+.191*u)*std::sin(diagonal)
                    +(.026+.157*u*u)*std::sin(flutter)
                    +(.31*loose+.17*corner)*std::sin(twist)
                    +.128*corner*std::sin(35.3*u-2.436*travel-8.62*v);
                const double slope=-(.173-.117*gust)*(.216+1.24*u)
                    +(.033+.141*u)*std::cos(wave+.51*v)
                    +.112*u*u*std::sin(16.45*u-1.663*travel+v*3.47)
                    +(.054+.049*gust)*std::sin(.81*travel+.84*v)
                    +.19*loose*std::sin(twist+1.62)
                    +.097*corner*std::cos(flutter);
                const double run=scale*std::cos(slope);
                grid[j][i]=add(grid[j][i-1],{run*std::cos(angle),run*std::sin(angle),scale*std::sin(slope)});
            }
        }
        // Constrain the cross-grain as well. Fit each vertical column to
        // its actual arc length, keeping the centre of mass of the column
        // fixed so that the crests do not introduce vertical stretch.
        const double grain=site.width*Ratio/Down;
        for(int i=1;i<=Along;++i) {
            double centre=0.;
            for(int j=0;j<=Down;++j) centre+=grid[j][i].z;
            double fitted=grid[0][i].z;
            for(int j=1;j<=Down;++j) {
                const Vec span=sub(grid[j][i],grid[j-1][i]);
                const double depth=span.x*span.x+span.y*span.y;
                const double vertical=std::sqrt(std::max(.26*grain*grain,grain*grain-depth));
                grid[j][i].z=grid[j-1][i].z-vertical;
                fitted+=grid[j][i].z;
            }
            const double offset=(centre-fitted)/(Down+1);
            for(int j=0;j<=Down;++j) grid[j][i].z+=offset;
        }
    }
    Vec sample(double u,double v) const {
        const double x=std::clamp(u,0.,1.)*Along,y=std::clamp(v,0.,1.)*Down;
        const int i=std::min(Along-1,int(x)),j=std::min(Down-1,int(y));
        return lerpV(lerpV(grid[j][i],grid[j][i+1],x-i),
                     lerpV(grid[j+1][i],grid[j+1][i+1],x-i),y-j);
    }
    void pose(FlagVertex& out) const {
        const double u=out.u,v=out.v;
        out.position=sample(u,v);
        out.tangent=unit(sub(sample(u+.012,v),sample(u-.012,v)));
        const Vec down=sub(sample(u,v+.034),sample(u,v-.034));
        out.normal=unit(cross(out.tangent,down));
    }
};
} // namespace cloth

std::vector<FlagSite> FlagSites(const std::vector<Building>& buildings) {
    std::set<std::pair<int,int>> roads;
    for(const auto& b:buildings) if(b.type=="road"||b.type=="bridge") roads.emplace(b.x,b.z);
    std::vector<FlagSite> result;
    for(const auto& b:buildings) {
        FlagMast mast;
        if(b.type=="hall") mast=HallMast(b.level);
        else if(b.type=="school") mast=SchoolMast;
        else if(b.type=="arsenal") mast=ArsenalMast;
        else if(b.type=="barracks") mast=BarracksMast;
        else continue;
        // Match the street-front priority used by AddDistrict in Valley.cpp.
        auto [x,y,z]=mast.base;
        if(!roads.count({b.x,b.z+1})) {
            if(roads.count({b.x+1,b.z})) { const double t=x;x=y;y=-t; }
            else if(roads.count({b.x-1,b.z})) { const double t=x;x=-y;y=t; }
            else if(roads.count({b.x,b.z-1})) { x=-x;y=-y; }
        }
        const Vec hoist{x+b.x*10.,y+b.z*10.,z+mast.height-MastTopClearance};
        result.push_back({hoist,mast.width,.43*b.x+.83*b.z});
    }
    return result;
}

void UpdateVietnamFlags(FlagMesh& mesh,const std::vector<FlagSite>& sites,double seconds) {
    static const auto pattern=cloth::makePattern();
    const auto nv=pattern.vertices.size(),ni=pattern.indices.size();
    if(mesh.vertices.size()!=nv*sites.size() || mesh.indices.size()!=ni*sites.size()) {
        mesh.vertices.resize(nv*sites.size());
        mesh.indices.resize(ni*sites.size());
        for(std::size_t i=0;i<sites.size();++i) {
            std::copy(pattern.vertices.begin(),pattern.vertices.end(),mesh.vertices.data()+nv*i);
            const auto offset=static_cast<std::uint32_t>(nv*i);
            for(std::size_t j=0;j<ni;++j) mesh.indices[ni*i+j]=offset+pattern.indices[j];
        }
    }
    for(std::size_t i=0;i<sites.size();++i) {
        const cloth::Wind wind(sites[i],seconds);
        for(std::size_t j=0;j<nv;++j) wind.pose(mesh.vertices[i*nv+j]);
    }
}

void AddVietnamFlag(Geometry& g,const FlagSite& site,double seconds) {
    FlagMesh mesh;
    UpdateVietnamFlags(mesh,{site},seconds);
    for(std::size_t i=0;i<mesh.indices.size();i+=3) {
        const auto& a=mesh.vertices[mesh.indices[i]];
        const auto& b=mesh.vertices[mesh.indices[i+1]];
        const auto& c=mesh.vertices[mesh.indices[i+2]];
        g.triangle(a.position,b.position,c.position,a.color);
    }
}
} // namespace TMQ
