#pragma once
namespace peri::metropolis {
// Use a single material chart for both colour and relief. A paving run
// uses as many pieces from one handling batch as fit in a course. Small
// isolated terraces carry just a bedding phase and retain the standard
// half bond. A pressure floor separates larger insulated plates.
struct Courses {
    F width,height,lead,row,edge,lengthwise,gap;
    Courses(F x,F z,bool wet,F origin){
        F indexed=mask(1.f,(frac(origin)>.25f)&(origin>6029311.f)&(origin<6291456.f));
        F style=floorF((origin-6029312.f)*(1.f/32768.f));
        auto roll=[](F a,F b){return rand(addi(muli(toI(a),871921),toI(b)));};
        F site=roll(style,123.f);
        height=wet?mix(.5f,F(.388f)+.143f*site,indexed):
                   mix(2.f,F(1.51f)+.66f*site,indexed);
        row=floorF(z/height);
        F dress=roll(row,style+7.f);
        F size=sel(dress<.23f,F(1.46f),sel(dress<.63f,F(1.93f),F(2.42f)));
        width=wet?mix(1.f,height*size,indexed):mix(4.f,height*1.871f,indexed);
        F half=frac(.5f*row);
        lead=wet?mix(half,.27f+.46f*dress,indexed):F(0.f);
        lengthwise=x+lead*width;
        edge=mask(indexed,dress<.23f);
        gap=wet?.0081f+.0037f*edge:F(.023f);
    }
};

}
