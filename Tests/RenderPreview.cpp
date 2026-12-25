// Offline visual regression utility for the same city mesh used by Unreal.
// Link with Geometry, Valley, Transport, Flotilla and Architecture from Source/TMQCity/Geometry.
// RenderPreview [output.png] [width] [supersampling] [eye X Y Z] [target X Y Z] [horizontal FOV]
#include "../Source/TMQCity/Geometry/Geometry.h"
#include "../Source/TMQCity/Geometry/Flotilla.h"
#include "../Source/TMQCity/Geometry/Transport.h"
#include "../Source/TMQCity/Geometry/Valley.h"
#include "../Source/TMQCity/Model/CitySim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>

namespace
{
using TMQ::Vec;
using TMQ::Color;
using Bytes = std::vector<unsigned char>;

Vec operator+(Vec a, Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec operator*(Vec a, double scale) { return {a.x*scale,a.y*scale,a.z*scale}; }
Vec mul(Vec a, Vec b) { return {a.x*b.x,a.y*b.y,a.z*b.z}; }
double dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
Vec unit(Vec a) { return a*(1./std::sqrt(std::max(1e-20,dot(a,a)))); }
Vec mix(Vec a, Vec b, double t) { return a*(1-t)+b*t; }
double sat(double t) { return std::clamp(t,0.,1.); }
Vec rgb(Color c) { return {double((c>>16)&255),double((c>>8)&255),double(c&255)}; }
double noise(double x, double y)
{
    const int i = int(std::floor(x)), j = int(std::floor(y));
    auto value = [](int ix, int iy) {
        unsigned n = unsigned(ix)*0x9e3779b9u+unsigned(iy)*0x6533c1bbu+0xcab47e19u;
        n = (n ^ (n>>15))*0x7feb352du;
        return ((n^(n>>16))&65535)/65535.-.5;
    };
    const double a = x-i, b = y-j;
    const double u = a*a*(3-2*a), v = b*b*(3-2*b);
    return (value(i,j)*(1-u)+value(i+1,j)*u)*(1-v)+(value(i,j+1)*(1-u)+value(i+1,j+1)*u)*v;
}

// Minimal RGB PNG writer with stored DEFLATE blocks. No external image library.
void append32(Bytes& bytes, std::uint32_t n)
{
    for (int bit=24; bit>=0; bit-=8) bytes.push_back(static_cast<unsigned char>(n>>bit));
}
void chunk(Bytes& png, const char* type, const Bytes& data)
{
    append32(png,std::uint32_t(data.size()));
    const auto start = png.size();
    png.insert(png.end(),type,type+4);
    png.insert(png.end(),data.begin(),data.end());
    std::uint32_t crc = ~0u;
    for (auto i = start; i<png.size(); ++i)
    {
        crc ^= png[i];
        for (int j=0; j<8; ++j) crc = (crc>>1) ^ ((crc&1) ? 0xedb88320u : 0);
    }
    append32(png,~crc);
}
bool writePNG(const char* path, int w, int h, const Bytes& scanlines)
{
    Bytes png = {137,80,78,71,13,10,26,10}, ihdr, idat = {0x78,0x01};
    append32(ihdr,w); append32(ihdr,h);
    ihdr.insert(ihdr.end(),{8,2,0,0,0});
    chunk(png,"IHDR",ihdr);
    unsigned a=1,b=0;
    for (std::size_t i=0; i<scanlines.size(); )
    {
        const auto length = std::min<std::size_t>(65535,scanlines.size()-i);
        idat.push_back(i+length == scanlines.size() ? 1 : 0);
        for (auto n : {length,~length}) { idat.push_back(n&255); idat.push_back((n>>8)&255); }
        for (std::size_t k=0; k<length; ++k)
        {
            const auto v = scanlines[i++];
            idat.push_back(v); a = (a+v)%65521; b = (b+a)%65521;
        }
    }
    append32(idat,(b<<16)+a);
    chunk(png,"IDAT",idat); chunk(png,"IEND",{});
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(png.data()),std::streamsize(png.size()));
    return bool(out);
}

// The rasterizer linearly interpolates light depth or reciprocal camera depth.
template<typename Fragment>
void raster(Vec a, Vec b, Vec c, int w, int h, Fragment fragment)
{
    const double det = (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if (std::abs(det)<1e-7) return;
    const int x0 = std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
    const int y0 = std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
    const int x1 = std::min(w-1,int(std::floor(std::max({a.x,b.x,c.x}))));
    const int y1 = std::min(h-1,int(std::floor(std::max({a.y,b.y,c.y}))));
    if (x0>x1 || y0>y1) return;
    const double ux=(c.y-a.y)/det, uy=(a.x-c.x)/det;
    const double vx=(a.y-b.y)/det, vy=(b.x-a.x)/det;
    for (int y=y0; y<=y1; ++y)
    {
        double u = (x0-a.x)*ux+(y-a.y)*uy;
        double v = (x0-a.x)*vx+(y-a.y)*vy;
        for (int x=x0; x<=x1; ++x,u+=ux,v+=vx)
            if (u>=-1e-8 && v>=-1e-8 && u+v<=1.00000001)
                fragment(y*w+x,float(a.z+(b.z-a.z)*u+(c.z-a.z)*v));
    }
}

struct Pixel
{
    float inv = 0, nx = 0, ny = 0, nz = 0;
    Color color = 0;
};

struct Renderer
{
    int width, height, shadowSize;
    Vec eye, forward, right, up;
    const Vec sun = unit({-.78,.46,.92});
    const Vec sr = unit(cross({0,0,1},sun)), su = cross(sun,sr);
    double focal, pixelsPerMetre;
    std::vector<Pixel> pixels;
    std::vector<float> shadow;
    struct Reflection { float inv=0; Color color=0; };
    std::vector<Reflection> reflections;
    std::array<Vec,16> spiral{};

    Renderer(int w, int h, Vec position, Vec target, double fov)
        : width(w), height(h), shadowSize(w<1400 ? 3072 : 6144), eye(position), forward(unit(target-position)),
          right(unit(cross({0,0,1},forward))), up(cross(forward,right)),
          focal(.5*w/std::tan(fov*.00872664626)), pixels(w*h), shadow(shadowSize*shadowSize,-10000), reflections(w*h)
    {
        pixelsPerMetre = shadowSize / 286.;
        for (int i=0; i<16; ++i)
        {
            const double angle = i*2.39996323, r = .1+.9*(i+.5)/16.;
            spiral[i] = {r*std::cos(angle),r*std::sin(angle),0};
        }
    }
    Vec light(Vec p) const
    {
        return {dot(p,sr)*pixelsPerMetre+shadowSize*.5,dot(p,su)*pixelsPerMetre+shadowSize*.5,dot(p,sun)};
    }
    Vec project(Vec p) const
    {
        const Vec q = p-eye;
        const double z = dot(q,forward);
        if (z<=.3) return {0,0,-1};
        return {width*.5-.5+dot(q,right)*focal/z,height*.5-.5-dot(q,up)*focal/z,1/z};
    }
    void draw(const TMQ::Geometry& geometry)
    {
        for (const auto& face : geometry.faces)
        {
            const auto shadowFragment = [&](int i, float z) { if (z>shadow[i]) shadow[i] = z; };
            raster(light(face.a),light(face.b),light(face.c),shadowSize,shadowSize,shadowFragment);
            // Project the reflected mesh into a second depth buffer for the river.
            if (std::max({face.a.z,face.b.z,face.c.z}) > -1.12)
            {
                auto mirror = [&](Vec v) { return project({v.x,v.y,-2.32-v.z}); };
                Vec ra = mirror(face.a), rb = mirror(face.b), rc = mirror(face.c);
                if (ra.z>0 && rb.z>0 && rc.z>0)
                    raster(ra,rb,rc,width,height,[&](int i, float z) {
                        if (z>reflections[i].inv) reflections[i] = {z,face.color};
                    });
            }
            Vec a = project(face.a), b = project(face.b), c = project(face.c);
            if (a.z<0 || b.z<0 || c.z<0) continue;
            Vec n = unit(cross(face.b-face.a,face.c-face.a));
            if (dot(n,eye-face.a)<0) n=n*(-1);
            raster(a,b,c,width,height,[&](int i, float z) {
                if (z>pixels[i].inv) pixels[i] = {z,float(n.x),float(n.y),float(n.z),face.color};
            });
        }
    }
    double sunlight(Vec p, Vec n) const
    {
        const Vec q = light(p+n*.035);
        const int x = int(std::round(q.x)), y = int(std::round(q.y));
        if (x<2 || y<2 || x+2>=shadowSize || y+2>=shadowSize) return 1;
        const double nLight = std::max(.12,dot(n,sun));
        const double slopeX = -dot(n,sr)/(nLight*pixelsPerMetre), slopeY = -dot(n,su)/(nLight*pixelsPerMetre);
        double sum=0, weight=0;
        for (int i=-1; i<=1; ++i) for (int j=-1; j<=1; ++j)
        {
            const double dx=x+i-q.x, dy=y+j-q.y;
            const double limit = q.z+.031+slopeX*dx+slopeY*dy;
            const double w = (1.6-std::abs(dx))*(1.6-std::abs(dy));
            sum += (shadow[(y+j)*shadowSize+x+i] < limit) ? w : 0;
            weight += w;
        }
        return sum/weight;
    }
    Vec ray(int x, int y) const
    {
        return forward+right*((x+.5-width*.5)/focal)+up*((height*.5-y-.5)/focal);
    }
    double occlusion(int x, int y, Vec p, Vec n, double depth) const
    {
        const double radius = std::clamp(2.35*focal/depth,4.,92.);
        double occupied = 0;
        for (const auto v : spiral)
        {
            const int sx=x+int(std::round(radius*v.x)), sy=y+int(std::round(radius*v.y));
            if (sx<0 || sx>=width || sy<0 || sy>=height) continue;
            const float inv = pixels[sy*width+sx].inv;
            if (inv<=0) continue;
            const Vec delta = eye+ray(sx,sy)*(1./inv)-p;
            const double distance = std::sqrt(dot(delta,delta)+.0001);
            occupied += std::max(0.,(dot(n,delta)-.025)/distance-.025)*sat(1-distance/3.6);
        }
        return std::clamp(1-occupied*.105,.58,1.);
    }
    Vec shade(int x, int y) const
    {
        const auto& pixel = pixels[y*width+x];
        const Vec direction = ray(x,y);
        const Vec sky = mix({222,233,232},{117,181,214},sat(direction.z*4+.12));
        if (pixel.inv<=0) return sky;
        const double depth = 1./pixel.inv;
        const Vec n{pixel.nx,pixel.ny,pixel.nz}, p = eye+direction*depth;
        const double cosine = std::max(0.,dot(n,sun));
        const double direct = cosine>0 ? sunlight(p,n)*cosine : 0;
        const double ao = occlusion(x,y,p,n,depth);
        const double ambient = .601+.09*n.z;
        const Vec indirect = Vec{.94,.99,1.13} * ambient;
        const Vec key = Vec{1.105,1.012,.865} * (.566*direct);
        Vec base = rgb(pixel.color);
        if (base.y > base.z*1.28 && base.y > base.x*1.04 && std::abs(p.z)<.035)
            base = base*(1+.115*noise(p.x*.43,p.y*.43)+.135*noise(p.x*3.8,p.y*3.8));
        Vec color = mul(base,indirect+key)*ao;
        if (std::abs(p.z+1.16)<.04 && n.z>.97 && base.z>base.x)
        {
            const double ripple = noise(p.x*.87+p.y*.39,p.y*5.8)+noise(p.x*.43,p.y*1.8)*.65;
            const double sheen = .125 + .11*ripple + .36*std::pow(sat(1+unit(direction).z),3);
            const int rx = std::clamp(x+int(ripple*width*.003),0,width-1);
            const int ry = std::clamp(y+int(ripple*width*.011),0,height-1);
            const auto reflection = reflections[ry*width+rx];
            if (reflection.inv > 0)
            {
                const double hazeFactor = sat((1./reflection.inv-depth)*.005);
                const Vec reflected = mix(rgb(reflection.color)*.68,sky,hazeFactor*.78);
                color = mix(color*.87,reflected,std::min(.55,.22+sheen));
            }
            else color = mix(color,sky,sheen*(.45+.8*direct));
        }
        const double distance = std::max(0.,depth-130.);
        const double haze = 1-std::exp(-.00132*distance-.0000032*distance*distance);
        color = mix(color,{195,218,224},haze);
        const double vignette = 1-.105*(std::pow((x+.5)/width-.5,2)+std::pow((y+.5)/height-.5,2));
        return (color*1.064-Vec{6.5,6.5,6.5})*vignette;
    }
    Bytes resolve(int samples) const
    {
        const int w=width/samples, h=height/samples;
        Bytes pixelsOut((w*3+1)*h,0);
        const int jobs = int(std::clamp(std::thread::hardware_concurrency(),1u,8u));
        auto rows = [&](int job) {
            for (int y=job; y<h; y+=jobs) for (int x=0; x<w; ++x)
            {
                Vec color{};
                for (int u=0; u<samples; ++u) for (int v=0; v<samples; ++v)
                    color = color + shade(x*samples+u,y*samples+v);
                int offset = y*(w*3+1)+1+x*3;
                for (double channel : {color.x,color.y,color.z})
                    pixelsOut[offset++] = static_cast<unsigned char>(std::clamp(channel/(samples*samples)+.5,0.,255.));
            }
        };
        std::vector<std::thread> workers;
        for (int i=1; i<jobs; ++i) workers.emplace_back(rows,i);
        rows(0);
        for (auto& worker : workers) worker.join();
        return pixelsOut;
    }
};
} // namespace

int main(int argc, char** argv)
{
    const auto arg = [&](int i, double fallback) { return i<argc ? std::atof(argv[i]) : fallback; };
    const int width = std::clamp(int(arg(2,1920)),320,3840), height = width*9/16;
    const int samples = std::clamp(int(arg(3,2)),1,3);
    const Vec eye{arg(4,95),arg(5,123),arg(6,72)}, target{arg(7,6),arg(8,4),arg(9,4)};
    const char* output = argc>1 ? argv[1] : "Valley.png";
    const auto buildings = TMQ::InitialTown();
    TMQ::Geometry scene;
    TMQ::AddLandscape(scene);
    TMQ::AddTown(scene,buildings);
    TMQ::AddWoods(scene,buildings);
    TMQ::Traffic traffic;
    traffic.rebuild(buildings);
    for (const auto& p : traffic.poses)
    {
        TMQ::Geometry car;
        TMQ::AddVehicle(car,p.seed);
        scene.append(car,{p.x,p.y,TMQ::RoadHeight+.002},p.yaw);
    }
    TMQ::RiverTraffic river;
    river.rebuild(buildings);
    for (const auto& p : river.poses)
    {
        TMQ::Geometry boat;
        TMQ::AddRiverBoat(boat,p.seed);
        scene.append(boat,{p.x,p.y,-1.16},p.yaw);
    }
    std::cout << scene.faces.size() << " faces, " << traffic.poses.size() << " vehicles.\n";
    Renderer renderer(width*samples,height*samples,eye,target,arg(10,62));
    renderer.draw(scene);
    if (!writePNG(output,width,height,renderer.resolve(samples))) return 1;
    std::cout << "Wrote " << output << " (" << width << "x" << height << ").\n";
}
