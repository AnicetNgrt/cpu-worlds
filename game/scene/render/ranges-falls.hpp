#pragma once
// Included by terrain.hpp in namespace peri::geo after brook.hpp. The brooks of new land come from the older solver, which lets water cling to the
// steepest wall and never calls it a fall. Here such a reach gets what the one waterfall rule (nappe.hpp, whitewater.hpp) reads:
// speed of the drop, water per metre of width, time since the lip. How it looks, strands, air, wet rock, foam at the foot, is that rule alone.
namespace newland {
struct Poured {
    std::optional<Intersection> own;const Intersection* at;
    const Intersection& hit()const{return *at;}
    Poured(const Frame& f,const Intersection& h,V n):at(&h){
        if(shelter.lands.empty())return;
        const auto& s=h.field;
        // Do not inject a second discharge or overwrite the flight time
        // of a solved local jet. Keep every lane independent.
        const auto brook=(s.riverCover>0.f)&(s.bankSpan>0.f)&(s.trunk<.00001f)
            &(sel((s.filmDischarge>0.f)|(s.jet>0.f),F(0.f),F(1.f))>0.f);
        if(!any(brook))return;
        const F in=mask(iced(n),brook);
        if(!any(in>0.f))return;
        V stream=s.stream-n*dot(n,s.stream),along=stream*(1.f/hi(1.e-6f,len(stream)));
        const F descent=hi(0.f,-dot(along,s.normal));
        V broad=s.bedGradient-n*dot(n,s.bedGradient);
        // A brook that crosses a wall sideways does not stay a brook: what counts is how steep the wall is, not the way the bed takes across it.
        const F over=in*smooth(.95f,1.7f,hi(descent,.92f*len(broad)*smooth(.10f,.35f,descent+.12f*len(broad)))),foot=in*smooth(.80f,.40f,descent)*smooth(.75f,1.3f,len(broad));
        if(!any((over>0.f)|(foot>0.f)))return;
        own.emplace(h);at=&*own;auto& q=own->field;
        // Read in the solid rock: the same wall throws the water out here and gathers it there.
        const V solid=h.dp+h.up*(s.raw-f.low);
        const F ledge=brook::cell(f,8,solid,0x2f6a11c9u),step=brook::cell(f,9,solid,0x71b3e04du);
        const F speed=hi(6.f,13.f+5.f*ledge+3.f*step),pour=.10f+.09f*s.bankSpan;
        q.jet=hi(q.jet,over*speed);
        q.filmDischarge=hi(q.filmDischarge,over*pour);
        // A wall film with no traced lip gets the ballistic age implied
        // by its downward speed. Altitude is unrelated to drop height.
        q.filmTransit=hi(q.filmTransit,(over*pour)*(q.jet*(1.f/9.81f)));
        q.plunge=hi(q.plunge,foot*9.f);
    }
};
}
