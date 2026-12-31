#pragma once
// The long lines of Glacia: ridges and dirty bands along cracks of the simulated ice, up to 7,000 km long. planets/live/glacia_lines.cpp makes the file.
// The planet is an octahedron folded open into n x n cells. A cell holds its two longest lines, each in one word: where the line comes in,
// where it leaves (64 places on each side of the cell), its width, dirt and height.
namespace lineae {
struct Store {
    const uint32_t* cells=nullptr;unsigned n=0,stride=0;
    Store(){
#ifndef PERI_EROSION_BAKE
        const char* path=std::getenv("PERI_GLACIA_LINES");
        if(!path||!*path)return;
        const int fd=open(path,O_RDONLY|O_CLOEXEC);struct stat s{};
        if(fd<0||fstat(fd,&s)||s.st_size<128)throw std::runtime_error("cannot read the lines of Glacia");
        const size_t bytes=size_t(s.st_size);void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("cannot read the lines of Glacia");
        const auto* h=static_cast<const uint32_t*>(p);n=h[2];stride=h[3];
        if(h[0]!=0x4e494c47u||h[1]!=1||stride!=n+2||size_t(h[4])*4!=bytes||bytes!=128+size_t(stride)*stride*8||plates::check(h+32,bytes/4-32)!=h[5])throw std::runtime_error("not the lines of Glacia");
        cells=h+32;
#endif
    }
};
inline const Store store;
struct Ribbon {
    F damage=0,rim=0,stain=0,open=0;
    V rise=V(0);
};
inline F bits(I word,int from,int count){return toF(shr(muli(word,int(1u<<(32-from-count))),32-count));}
inline V point(F x,F y){  // from the unfolded square, in cells, back to the sphere
    const F u=x*(2.f/store.n)-1.f,v=y*(2.f/store.n)-1.f,au=absF(u),av=absF(v),up=absF(1.f-au)+absF(1.f-av)-1.f;
    const Mask south=up<0.f;
    const V p(sel(south,sel(u<0.f,av-1.f,1.f-av),u),up,sel(south,sel(v<0.f,au-1.f,1.f-au),v));
    return p*(1.f/sqrtF(dot(p,p)));
}
// n: direction from the middle of the planet. width: size of a pixel on the ground, m.
inline Ribbon trace(float radius,V n,F width){
    Ribbon out;
    if(!store.cells)return out;
    const F fold=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),pad=hi(0.f,-n.y);
    const F x=((n.x+sel(n.x<0.f,-pad,pad))*fold+1.f)*(.5f*store.n)+.5f,y=((n.z+sel(n.z<0.f,-pad,pad))*fold+1.f)*(.5f*store.n)+.5f;
    const F i=floorF(x),j=floorF(y);  // the four nearest cells: this one and the next in x and y
    const F blur=.6f*width,seen=smooth(90000.f,30000.f,width);
    if(!any(seen>0.f))return out;
    for(int k=0;k<8;k++){
        const int a=k>>1&1,b=k>>2;
        const I word=paleo::fetch(addi(muli(addi(toI(i),muli(toI(j),int(store.stride))),2),ivec(2*(a+b*int(store.stride))+(k&1))),store.cells);
        const F from=bits(word,0,8),to=bits(word,8,8);
        const Mask there=absF(from-to)>.5f;
        if(!any(there))continue;
        const F cx=i+float(a-1),cy=j+float(b-1);
        auto end=[&](F p){
            const F side=floorF(p*(1.f/64.f)),t=(p-side*64.f+.5f)*(1.f/64.f);const Mask low=side<.5f,right=side<1.5f,top=side<2.5f;
            return point(cx+sel(low,t,sel(right,F(1.f),sel(top,t,F(0.f)))),cy+sel(low,F(0.f),sel(right,t,sel(top,F(1.f),t))));
        };
        const V p=end(from),way=end(to)-p,off=n-p;
        const F length2=hi(1.e-12f,dot(way,way)),along=dot(off,way)/length2,on=sat(along);
        const V away=off-way*on;const F d=sqrtF(dot(away,away))*radius;
        // Past its end the next piece goes on. Without this both would draw a round cap there, and the ridges would look like a zip. A bend leaves a small gap on its outside, so each goes on a little.
        const Mask own=there&(absF(along-on)*sqrtF(length2)*radius<60.f+.2f*d);
        F half=50.f+.25f*sq(bits(word,16,8));
        const F dirt=lo(1.f,1.6f/15.f*bits(word,24,4)),tall=10.f*bits(word,28,4);
        auto stripe=[&](F at,F size){const F wide=sqrtF(sq(size)+sq(blur));return sel(own,bell((d-at)/wide)*(size/wide),F(0.f));};
        const F shoulder=.55f*half,crest=stripe(shoulder,.4f*half)*sat(tall*.02f);
        out.stain=hi(out.stain,dirt*stripe(0.f,half+4000.f));
        out.open=hi(out.open,stripe(0.f,.22f*half)*dirt);
        // Two ridges with a trough between them light up on one side of the sun. Lit as if three times as steep: the ground under them is still flat.
        const F size=sqrtF(sq(.4f*half)+sq(blur)),z=(d-shoulder)/size;
        out.rise=sel(crest>out.rim,away*(radius/hi(1.f,d)*crest*z*(-6.f*tall/size)),out.rise);out.rim=hi(out.rim,crest);
    }
    out.rise=out.rise*seen;out.stain=out.stain*seen;out.rim=out.rim*seen;out.open=out.open*seen;out.damage=hi(out.open,.3f*out.stain);
    return out;
}
} // namespace lineae
