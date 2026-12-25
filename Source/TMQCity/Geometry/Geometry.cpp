#include "Geometry.h"
#include <cmath>
#include <algorithm>

namespace TMQ
{
namespace
{
constexpr double PiGeo = 3.14159265358979323846;
Vec plusV(Vec a,Vec b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec scaleV(Vec a,double s) {return {a.x*s,a.y*s,a.z*s};}
Vec crossV(Vec a,Vec b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double lengthV(Vec a) {return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
}
void Geometry::triangle(Vec a,Vec b,Vec c,Color color)
{
    faces.push_back({a,b,c,color});
}
void Geometry::quad(Vec a,Vec b,Vec c,Vec d,Color color)
{
    triangle(a,b,c,color);
    triangle(a,c,d,color);
}
static void prism(Geometry& g, Vec p,Vec x,Vec y,Vec z,Color color)
{
    Vec points[8];
    for(int i=0;i<8;++i)
        points[i]=plusV(p,plusV(scaleV(x,(i&1)?1:-1),plusV(scaleV(y,(i&2)?1:-1),scaleV(z,(i&4)?1:-1))));
    auto side=[&](int a,int b,int c,int d){g.quad(points[a],points[b],points[c],points[d],color);};
    side(0,2,3,1); side(4,5,7,6); side(0,1,5,4); side(3,2,6,7); side(1,3,7,5); side(2,0,4,6);
}
void Geometry::box(Vec p, Vec size, Color color, double yaw)
{
    const double a=yaw*PiGeo/180, c=std::cos(a)*.5,s=std::sin(a)*.5;
    prism(*this,p,{c*size.x,s*size.x,0},{-s*size.y,c*size.y,0},{0,0,.5*size.z},color);
}
void Geometry::beam(Vec a,Vec b,double w,Color color)
{
    Vec z=scaleV(plusV(b,scaleV(a,-1)),.5);
    const double l=lengthV(z);
    if(l<1.e-7) return;
    Vec x=crossV(std::abs(z.z)>.95*l?Vec{0,1,0}:Vec{0,0,1},z);
    x=scaleV(x,.5*w/lengthV(x));
    prism(*this,scaleV(plusV(a,b),.5),x,scaleV(crossV(z,x),1/l),z,color);
}
void Geometry::cylinder(Vec p,double r,double h,Color color,int sides,double rt)
{
    sides=std::max(3,sides);
    if(rt<0) rt=r;
    Vec lo={p.x,p.y,p.z-h*.5}, hi={p.x,p.y,p.z+h*.5};
    Vec a={p.x+r,p.y,lo.z}, b={p.x+rt,p.y,hi.z};
    for(int i=1;i<=sides;++i){
        double phi=i*2*PiGeo/sides, co=std::cos(phi),si=std::sin(phi);
        Vec c={p.x+r*co,p.y+r*si,lo.z}, d={p.x+rt*co,p.y+rt*si,hi.z};
        if(r>0){triangle(lo,c,a,color);triangle(a,c,d,color);}
        if(rt>0){triangle(hi,b,d,color);triangle(a,d,b,color);}
        a=c;b=d;
    }
}
void Geometry::sphere(Vec p,Vec r,Color color,int n)
{
    n=std::max(4,n);
    const int rows=std::max(3,n/2);
    auto pt=[&](int i,int j){
        double a=i*2*PiGeo/n,b=PiGeo*(double(j)/rows-.5);
        return Vec{p.x+r.x*std::cos(b)*std::cos(a),p.y+r.y*std::cos(b)*std::sin(a),p.z+r.z*std::sin(b)};
    };
    for(int i=0;i<n;++i)for(int j=0;j<rows;++j){
        Vec a=pt(i,j),b=pt(i+1,j),c=pt(i+1,j+1),d=pt(i,j+1);
        if(j>0)triangle(a,b,c,color);
        if(j<rows-1)triangle(a,c,d,color);
    }
}
void Geometry::append(const Geometry& source, Vec offset, double yawDegrees)
{
    double a=yawDegrees*PiGeo/180,c=std::cos(a),s=std::sin(a);
    auto movePoint=[&](Vec v){return Vec{offset.x+v.x*c-v.y*s,offset.y+v.x*s+v.y*c,offset.z+v.z};};
    for(const Face& f:source.faces)triangle(movePoint(f.a),movePoint(f.b),movePoint(f.c),f.color);
    for(const auto& spray:source.sprigs) {
        // Half-width is a displacement, not a position.
        const Vec w=spray.halfWidth;
        sprigs.push_back({movePoint(spray.root),movePoint(spray.tip),
                          {w.x*c-w.y*s,w.x*s+w.y*c,w.z},spray.tint});
    }
}
}
