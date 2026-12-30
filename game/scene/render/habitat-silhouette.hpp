#pragma once
#include <array>
#include <vector>
#include "habitat-rays.hpp"
#include "metal.hpp"

namespace peri::metropolis {
// Perspective silhouette of a finite blocker on the light itself.
// A point on a segment is p+t*(d+x*u+y*v), x,y in [-1,1]. Dividing
// each local half-space equation by t makes it affine in (1/t,x,y).
// Eliminating 1/t between a front and a rear face gives a straight edge
// on the aperture, independent of the shape or orientation of a pixel.
struct LampSilhouette {
    using Primitive=colonies::Primitive;
    using Mask=decltype(F(0)<F(1));
    struct Plane {F p,w,u,v;};
    struct Edge {F c,x,y;unsigned lanes;};
    // At most ten faces, each with a terminal and nine pair constraints.
    // Two rectangular silhouettes fit the same storage (2 * 6 * 6).
    static constexpr unsigned maxEdges=100;
    Edge edges[maxEdges];
    unsigned count=0;
    F possible=0;
    // The projected panel is a unit square. Most crossings consist of
    // a single silhouette edge, whose area is a trapezoid or a triangle.
    static F fraction(F c,F x,F y,F du,F dv){
        F a=hi(absF(x),absF(y)),b=lo(absF(x),absF(y));
        F m=absF(c),s=hi(0.f,a+b-m);
        F ia=1.f/hi(1.e-17f,a),ib=1.f/hi(1.e-17f,b);
        F triangle=.125f*sq(s)*ia*ib;
        auto tip=m>a-b;
        F tail=sel(tip,triangle,.5f-.5f*m*ia);
        F mx=sel(tip,triangle*(1.f-s*ia*(1.f/3)),.25f*(1.f-(sq(m)+sq(b)*(1.f/3))*sq(ia)));
        F my=sel(tip,triangle*(1.f-s*ib*(1.f/3)),b*ia*(1.f/6));
        auto swap=absF(y)>absF(x);
        F delta=du*signCopy(sel(swap,my,mx),x)+dv*signCopy(sel(swap,mx,my),y);
        return sat(sel(c<0,tail,1.f-tail)+delta);
    }
    bool clip(F c,F x,F y,Mask active){
        F reach=absF(x)+absF(y);
        auto apply=active&(possible>0)&(c<reach);
        if(!any(apply))return true;
        possible=sel(apply&(c+reach<0),F(0),possible);
        if(!any(possible>0))return false;
        auto bits=yard::umbra::Table::bits(apply&(possible>0));
        if(bits&&count<maxEdges)edges[count++]={c,x,y,bits};
        return true;
    }
    // Clip a common polygon topology for neighbouring receivers. The
    // signs of every half-space test are compared against one ray and
    // only agreeing lanes continue together. The same arithmetic clips
    // divergent rays individually. Corners, area and first moments are
    // always evaluated per receiver, including clipped slat ends.
    template<class T>
    __attribute__((noinline)) T polygon(unsigned& cohort,T du,T dv)const{
        struct P {T x,y;};
        P a[maxEdges+4],b[maxEdges+4];
        a[0]={-1,-1};a[1]={1,-1};a[2]={1,1};a[3]={-1,1};
        P *in=a,*out=b;
        int n=4;
        auto bit=cohort&-cohort;
        constexpr bool packet=std::is_same_v<T,F>;
        auto common=[&](unsigned lanes){
            bool use=(lanes&bit)!=0;
            if constexpr(packet)cohort&=use?lanes:~lanes;
            return use;
        };
        auto outside=[&](T d){
            if constexpr(packet)return common(yard::umbra::Table::bits(d<0));
            else return d<0;
        };
        auto read=[&](F value){
            if constexpr(packet)return value;
            else return value.v[__builtin_ctz(bit)];
        };
        for(unsigned i=0;i<count;i++){
            const auto& e=edges[i];
            if(!common(e.lanes))continue;
            T c=read(e.c),x=read(e.x),y=read(e.y);
            auto at=[&](P p){return c+p.x*x+p.y*y;};
            int m=0;
            P last=in[n-1];
            T u=at(last);
            bool prev=outside(u);
            for(int k=0;k<n;k++){
                P cur=in[k];
                T v=at(cur);
                bool next=outside(v);
                if(prev!=next){
                    T t=u/(u-v);
                    out[m++]={last.x+t*(cur.x-last.x),last.y+t*(cur.y-last.y)};
                }
                if(!next)out[m++]=cur;
                last=cur;u=v;prev=next;
            }
            if(m<3)return T(0);
            std::swap(in,out);n=m;
        }
        T sum=0;
        for(int i=0,k=n-1;i<n;k=i++){
            auto a=in[k],b=in[i];
            T weight=a.x*b.y-a.y*b.x;
            sum=sum+weight*(1.f+(du*(a.x+b.x)+dv*(a.y+b.y))*(1.f/3));
        }
        if constexpr(packet)return sat(.125f*sum);
        else return std::clamp(.125f*sum,0.f,1.f);
    }
    F covered(F du,F dv)const{
        if(!count)return possible;
        // Pick the one-edge fast path per lane. A neighbouring lane
        // clipping an extra edge must not change this lane's arithmetic.
        F value=possible;
        unsigned mixed=0,seen=0;
        for(unsigned i=0;i<count;i++){
            mixed|=edges[i].lanes&seen;
            seen|=edges[i].lanes;
        }
        seen&=yard::umbra::Table::bits(possible>0);
        mixed&=seen;
        if(seen!=mixed){
            F c=edges[0].c,x=edges[0].x,y=edges[0].y;
            for(unsigned i=1;i<count;i++){
                auto& e=edges[i];
                unsigned use=e.lanes&seen&~mixed;
                while(use){
                    unsigned j=unsigned(__builtin_ctz(use));use&=use-1;
                    c.v[j]=e.c.v[j];x.v[j]=e.x.v[j];y.v[j]=e.y.v[j];
                }
            }
            F w=fraction(c,x,y,du,dv);
            unsigned write=seen&~mixed;
            if(write==yard::umbra::Table::bits(possible>0))value=mask(w,possible>0);
            else while(write){
                unsigned j=unsigned(__builtin_ctz(write));write&=write-1;
                value.v[j]=w.v[j];
            }
        }
        for(int pass=0;pass<3&&__builtin_popcount(mixed)>=(pass?5:3);++pass){
            unsigned cohort=mixed;
            F w=polygon<F>(cohort,du,dv);
            mixed&=~cohort;
            if(cohort==yard::umbra::Table::bits(possible>0))value=mask(w,possible>0);
            else while(cohort){
                unsigned j=unsigned(__builtin_ctz(cohort));cohort&=cohort-1;
                value.v[j]=w.v[j];
            }
        }
        while(mixed){
            unsigned j=unsigned(__builtin_ctz(mixed));mixed&=mixed-1;
            unsigned lane=1u<<j;
            value.v[j]=polygon<float>(lane,du.v[j],dv.v[j]);
        }
        return value;
    }
    void remember(const LampSilhouette& other,Mask lanes){
        unsigned bits=yard::umbra::Table::bits(lanes);
        for(unsigned i=0;i<other.count;i++){
            auto& out=edges[i];auto& in=other.edges[i];
            if(i>=count)out={in.c,in.x,in.y,in.lanes&bits};
            else{
                out.c=sel(lanes,in.c,out.c);out.x=sel(lanes,in.x,out.x);out.y=sel(lanes,in.y,out.y);
                out.lanes|=in.lanes&bits;
            }
        }
        count=std::max(count,other.count);
    }
    // Both inputs are boxes, with at most six face constraints apiece
    // for each front face. A shared clipped polygon gives the exact
    // overlap of the two projections for the first-moment kernel.
    F intersection(const LampSilhouette& other,Mask lanes,F du,F dv){
        for(unsigned i=0;i<other.count;i++)edges[count++]=other.edges[i];
        possible=mask(1.f,lanes);
        return covered(du,dv);
    }
    bool volume(const Plane* faces,unsigned n,F end,bool envelope=false){
        F outside=envelope?1.f:0.f;
        for(unsigned i=0;i<n;++i){
            auto a=faces[i];
            auto front=(a.p>0.f)&(possible>0.f);
            if(!any(front))continue;
            outside=sel(front,F(1),outside);
            if(!clip(-a.p-end*a.w,-a.u*end,-a.v*end,front))return false;
            for(unsigned j=0;j<n;++j){
                if(i==j)continue;
                auto b=faces[j];
                auto edge=front&(b.p<0.f);
                if(!any(edge))continue;
                if(!clip(b.p*a.w-a.p*b.w,b.p*a.u-a.p*b.u,b.p*a.v-a.p*b.v,edge))return false;
            }
        }
        possible=possible*outside;
        return any(possible>0);
    }
    // Cylinder sides project to their two true tangent lines. The
    // oriented caps and distant end of the segment have already been
    // clipped by the finite slab constraints.
    bool shaft(V p,V d,V u,V v){
        F r=sq(p.x)+sq(p.z);
        F scale=sqrtF(hi(0,r-1.f));
        auto outside=(r>1.f)&(possible>0.f);
        for(float s:{-1.f,1.f}){
            V n(-p.x-s*scale*p.z,0,-p.z+s*scale*p.x);
            if(!clip(dot(n,d),dot(n,u),dot(n,v),outside))return false;
        }
        return true;
    }
    // Great-circle tangent bounds of the normalized ellipsoid. Align
    // them to the surface of the aperture, never the projected pixel.
    bool ellipse(V p,V d,V u,V v){
        F r=dot(p,p);
        possible=mask(possible,r>1.f);
        if(!any(possible>0))return false;
        V a=-p*(1.f/sqrtF(hi(1.f,r)));
        V first=unitOrZero(cross(a,u));
        first=sel(dot(first,first)>.5f,first,unitOrZero(cross(a,v)));
        V second=cross(first,a);
        // Match the projected cross-sectional area of the circle with
        // a dodecagon. The scale is sqrt(12*tan(pi/12)/pi).
        F s=1.0116771f*sqrtF(hi(0,r-1.f));
        for(V b:{first,second,first*.8660254f+second*.5f,first*.8660254f-second*.5f,
                 second*.8660254f+first*.5f,second*.8660254f-first*.5f}){
            for(float sign:{-1.f,1.f}){
                V n=a+b*(s*sign);
                if(!clip(dot(n,d),dot(n,u),dot(n,v),possible>0))return false;
            }
        }
        return true;
    }
    // Orthogonalize the projected cone on the light plane. For a solid
    // lying between the two endpoints, this is a clipped disk in local
    // coordinates. Green's theorem gives the area and first moments from
    // up to four chords, including all intersections at a panel corner.
    static F sector(F y,F x){
        F a=absF(y),b=absF(x);
        F r=lo(a,b)/hi(1.e-25f,hi(a,b));
        F t=r/(1.f+sqrtF(1.f+sq(r))),q=sq(t);
        F v=2.f*t*(1.f-q*(1.f/3-q*(1.f/5-q*(1.f/7-q*(1.f/9-q*(1.f/11-q*(1.f/13)))))));
        v=sel(a>b,1.570796327f-v,v);
        return signCopy(sel(x<0,3.141592654f-v,v),y);
    }
    __attribute__((noinline)) F disk(V p,V d,V u,V v,F end,F du,F dv){
        // Rows of the inverse homogeneous projection, omitting a common
        // determinant. Z is the depth, and the light lies at Z = D.
        V w=cross(u,v);
        F D=dot(w,d),Z=-dot(w,p),rz=sqrtF(dot(w,w));
        F depth=Z*signCopy(1.f,D);
        auto full=(possible>0)&(depth>rz*1.001f)&(depth+rz<absF(D)*end);
        if(!any(full))return F(0);
        V a=cross(v,d),b=cross(d,u);
        F X=-dot(a,p),Y=-dot(b,p);
        F den=hi(1.e-20f,sq(Z)-sq(rz)),scale=1.f/den;
        F x=(X*Z-dot(w,a))*scale,y=(Y*Z-dot(w,b))*scale;
        a=a-w*x;b=b-w*y;
        F dx=X-Z*x,dy=Y-Z*y;
        // The determinant is the projected area of a unit disk divided
        // by pi. Use the triple product to avoid cancellation at grazing.
        F det=sq(D)*scale*sqrtF(hi(0.f,dot(p,p)-1.f)*scale);
        F rx=sqrtF(hi(0.f,(dot(a,a)-sq(dx))*scale));
        F ry=sqrtF(hi(0.f,(dot(b,b)-sq(dy))*scale));
        F tilt=(dot(a,b)-dx*dy)*scale;
        // Keep the original cap-aware method for very large cones or
        // the nearly singular case of a source seen edge-on.
        full=full&(hi(rx,ry)<24.f)&(det>1.e-11f);
        possible=sel(full,F(0),possible);
        auto hit=full&(absF(x)<1+rx)&(absF(y)<1+ry);
        if(!any(hit))return F(0);
        // Resolve an exact tie at one or both edges with the same
        // one-ULP exterior limit in the winding and chord integrals.
        auto tie=[](F a){return sel(absF(absF(a)-1.f)<1.e-8f,signCopy(1.0000001192092896f,a),a);};
        x=tie(x);y=tie(y);
        F area=mask(3.141592654f,(absF(x)<1)&(absF(y)<1));
        F moment=0;
        auto edge=[&](F cx,F cy,F radius,F gu,F gv){
            auto cut=hit&(absF(1.f-cx)<radius);
            if(!any(cut))return;
            F inv=1.f/hi(1.e-11f,radius),h=(1.f-cx)*inv;
            F half=sqrtF(1.f-sq(h));
            F shear=h*tilt*inv;
            F factor=radius/hi(1.e-11f,det);
            F loEdge=hi(-half,(-1.f-cy-shear)*factor);
            F hiEdge=lo(half,(1.f-cy-shear)*factor);
            F span=hiEdge-loEdge;
            auto live=cut&(span>0);
            if(!any(live))return;
            F chord=h*span;
            F angle=sector(chord,sq(h)+loEdge*hiEdge);
            area=area+mask(.5f*(chord-angle),live);
            F m=span*.5f*(sq(h)-1.f+(sq(loEdge)+loEdge*hiEdge+sq(hiEdge))*(1.f/3));
            moment=moment+mask(m*(gu*radius+gv*tilt*inv),live);
        };
        edge(x,y,rx,du,dv);edge(-x,-y,rx,-du,-dv);
        edge(y,x,ry,dv,du);edge(-y,-x,ry,-dv,-du);
        return mask(sat(.25f*det*(area*(1.f+du*x+dv*y)+moment)),hit);
    }
    // Along a row the two supports are proportional to
    // -P*s +/- sqrt(E*s*s + 2*L*s + G). Their derivative vanishes
    // at E*s+L=+/-P*radius. Rationalize when the numerator cancels.
    static F tangentPoint(F a,F L,F E,F G,F radius){
        auto direct=absF(a-L)>absF(a+L);
        F num=sel(direct,a-L,G-radius*radius),den=sel(direct,E,-L-a);
        return num/signCopy(hi(1.e-18f,absF(den)),den);
    }

    // Parallel luminous faces make the axial interval invariant within
    // the aperture. In one horizontal slice, divide by t^2 and let
    // s=1/t. Projected sections are disks of radius squared
    // A*s^2+2B*s+C centred at (-P*s,-Q*s). At fixed y an extremum
    // over s is either on an end cap or at the common tangent.
    struct ParallelSections {
        F P,Q,X,Y,dx,dy,scale,A,B,C,H,E,S,T,live;
        void init(V p,V d,V u,V v,F end,F active,int type,const colonies::Loft& loft){
            F iv=1.f/signCopy(hi(1.e-15f,absF(d.y)),d.y);
            F base=-p.y*iv;
            F near=hi(0.f,base-absF(iv)),far=lo(end,base+absF(iv));
            live=mask(active,far>near);
            S=1.f/hi(1.e-7f,far);T=1.f/hi(1.e-7f,near);
            F k=0,b=0,a=1;
            if(type==2)k=1;
            if(type==4){
                colonies::Cambium curve(loft);
                p=curve.local(p);d=curve.local(d);u=curve.local(u);v=curve.local(v);
                k=curve.a;b=curve.b;a=curve.c;
            }
            A=a+p.y*(b-k*p.y);
            B=d.y*(b*.5f-k*p.y);C=-k*sq(d.y);
            scale=1.f/sqrtF(hi(1.e-15f,sq(u.x)+sq(u.z)));
            auto dot=[&](V t){return (u.x*t.x+u.z*t.z)*scale;};
            auto across=[&](V t){return (u.x*t.z-u.z*t.x)*scale;};
            P=dot(p);Q=across(p);X=dot(d);Y=across(d);dx=dot(v);dy=across(v);
            E=A-sq(Q);H=sq(P)-E;
            live=mask(live,(H>0)|(absF(p.y)>1));
            if(type==1){
                // A shaft's lateral support is linear in inverse depth.
                // Reject an axis only if both end sections lie beyond
                // the same edge of the aperture, with rounding margin.
                auto span=[&](F D,F O,F width){
                    F a=S*D+O,b=T*D+O;
                    F eps=.000019f*(1.f+absF(O)+width);
                    F s=1.000019f*S+width+eps,t=1.000019f*T+width+eps;
                    return ((a<s)|(b<t))&((a>-s)|(b>-t));
                };
                live=mask(live,span(P,X,1.f/scale+absF(dx))&span(Q,Y,absF(dy)));
            }
        }
        void range(F y,F& low,F& high)const{
            F x=X+dx*y,z=Y+dy*y;
            F L=B-Q*z,G=C-z*z;
            F d=sq(B)-A*C-2.f*B*Q*z+A*sq(z)+C*sq(Q);
            F rad=sqrtF(hi(0.f,d)/hi(1.e-17f,H));
            auto side=[&](float sign,F& value){
                F a=sign*P*rad;
                F stationary=tangentPoint(a,L,E,G,rad);
                F s=sel((H>0)&((E<0)|(sign*P>0)),lo(T,hi(S,stationary)),T);
                F b=(A*s+2.f*B)*s+C;
                F r=sel((s>S)&(s<T),sq(rad),b-sq(z+Q*s));
                value=sel((r>0)&(live>0),(-(x+P*s)+sign*sqrtF(hi(r,0.f)))*scale,F(-sign));
            };
            side(-1,low);side(1,high);
            low=hi(-1,low);high=lo(1,high);
        }
    };

    // For a tilted aperture, complete the square in the loft profile
    // to get a sphere (or drop the axial component for a cylinder).
    // Preserve the original height equation for the two end caps.
    // The projected section is convex. Its endpoints occur at a lateral
    // tangent, the lamp plane, a cap rim or an aperture boundary.
    struct TiltedSections {
        F P,X,dX,S,H,E,scale,R,live;
        V offset,across,origin,crossing,p,d,u,v;
        F py,uy,Y,dY;
        float capLow=0,capHigh=0;
        bool caps=true;
        void init(V q,V r,V a,V b,F end,F active,int type,const colonies::Loft& loft){
            py=q.y;uy=a.y;Y=r.y;dY=b.y;
            caps=type!=2;
            if(type==4){
                colonies::Cambium curve(loft);
                float sz=std::sqrt(std::max(1.e-7f,curve.a));
                q=curve.local(q);r=curve.local(r);a=curve.local(a);b=curve.local(b);
                q.y=q.y*sz-.5f*curve.b/sz;
                a.y=a.y*sz;b.y=b.y*sz;r.y=r.y*sz;
                R=curve.c+(.25f*curve.b*curve.b)/(sz*sz);
                capLow=curve.c-curve.b-curve.a;capHigh=curve.c+curve.b-curve.a;
            }else{
                R=1.f;capLow=capHigh=1.f;
                if(type==1)q.y=a.y=b.y=r.y=0.f;
            }
            p=q;d=r;u=a;v=b;
            scale=1.f/sqrtF(hi(1.e-19f,dot(u,u)));
            V h=u*scale;
            P=dot(p,h);X=dot(d,h);dX=dot(v,h);H=dot(p,p)-R;
            origin=p-h*P;offset=d-h*X;across=v-h*dX;
            crossing=cross(h,p);
            E=R-dot(crossing,crossing);
            live=mask(active,(H>0)|(absF(py)>1.f));
            S=1.f/hi(1.e-10f,end);
        }
        void range(F y,F& low,F& high)const{
            F x=X+y*dX,w=Y+y*dY;
            V z=offset+across*y;
            F L=-dot(origin,z),G=-dot(z,z);
            F delta=-R*G-sq(dot(crossing,z));
            F rad=sqrtF(hi(0.f,delta)/hi(1.e-17f,H));
            F loEdge=1.f,hiEdge=-1.f;
            auto add=[&](F value,Mask present){
                loEdge=sel(present,lo(loEdge,value),loEdge);
                hiEdge=sel(present,hi(hiEdge,value),hiEdge);
            };
            auto side=[&](float sign){
                F a=sign*P*rad;
                F s=tangentPoint(a,L,E,G,rad);
                F value=(-(x+P*s)+sign*rad)*scale;
                auto hit=(s>S)&(delta>0)&(H>0);
                if(caps)hit=hit&(absF(py*s+w+uy*value)<s);
                add(value,hit);
            };
            side(-1);side(1);
            V q=z+origin*S;
            F end=sq(S)*R-dot(q,q);
            F width=sqrtF(hi(0.f,end));
            F a=(-(x+P*S)-width)*scale,b=(-(x+P*S)+width)*scale;
            if(caps){
                F iv=1.f/signCopy(hi(1.e-19f,absF(uy)),uy);
                F t=-(w+py*S)*iv,r=absF(iv)*S;
                a=hi(a,t-r);b=lo(b,t+r);
            }
            auto at=(end>0)&(b>a);
            add(a,at);add(b,at);
            if(caps){
                V g=d+v*y;
                auto cap=[&](float sign,float r2){
                    F h=sign-py;
                    V l=u*h+p*uy,m=g*h+p*w;
                    F A=sq(l.x)+sq(l.z)-r2*sq(uy);
                    F B=l.x*m.x+l.z*m.z-r2*uy*w;
                    F C=sq(m.x)+sq(m.z)-r2*sq(w);
                    F det=r2*(sq(l.x*w-m.x*uy)+sq(l.z*w-m.z*uy))-sq(l.x*m.z-l.z*m.x);
                    F root=-B-signCopy(sqrtF(hi(0.f,det)),B);
                    auto crossing=[&](F t){
                        F s=(w+t*uy)/signCopy(hi(1.e-14f,absF(h)),h);
                        add(t,(s>S)&(det>0));
                    };
                    crossing(root/signCopy(hi(1.e-20f,absF(A)),A));
                    crossing(C/signCopy(hi(1.e-20f,absF(root)),root));
                };
                cap(-1.f,capLow);cap(1.f,capHigh);
            }
            // If the eye lies between tangent planes one side can
            // extend to infinity in this chart. Bound that branch by
            // testing the two actual edge rays.
            auto edge=[&](float sign){
                V velocity=d+v*y+u*sign;
                F first=0.f,last=1.f/S;
                if(caps){
                    F vertical=w+uy*sign;
                    F iv=1.f/signCopy(hi(1.e-16f,absF(vertical)),vertical);
                    F t=-py*iv;
                    first=hi(first,t-absF(iv));last=lo(last,t+absF(iv));
                }
                F t=lo(last,hi(first,-dot(velocity,p)/hi(1.e-22f,dot(velocity,velocity))));
                V point=p+velocity*t;
                add(F(sign),(E>0)&(last>first)&(dot(point,point)<R));
            };
            if(any((E>0)&(live>0))){edge(-1.f);edge(1.f);}
            low=sel(live>0,hi(-1,loEdge),F(1));
            high=sel(live>0,lo(1,hiEdge),F(-1));
        }
    };

    // Store each blocked interval in aperture coordinates. Different
    // lanes can have different interval order. Integrating newly covered
    // lengths from left to right counts their union once, including
    // coincident limbs and overlapping parts of a lamp housing.
    struct BlockedArea {
        static constexpr unsigned rows=8;
        struct Range {F low,high;};
        using Column=std::array<Range,rows>;
        Column points[4];
        std::vector<Column> extra;
        unsigned count[rows]{};
        bool valid=false;
        unsigned occupied=0;
        Range& at(unsigned i,unsigned j){return i<4?points[i][j]:extra[i-4][j];}
        void insert(unsigned row,F a,F b){
            auto live=b>a;
            if(!any(live))return;
            valid=true;
            occupied|=yard::umbra::Table::bits(live);
            Range rest{sel(live,a,F(1)),sel(live,b,F(1))};
            unsigned n=count[row]++;
            for(unsigned i=0;i<n;++i){
                auto& p=at(i,row);
                auto first=rest.low<p.low;
                auto old=p;
                p={lo(old.low,rest.low),sel(first,rest.high,old.high)};
                rest={hi(old.low,rest.low),sel(first,old.high,rest.high)};
            }
            if(n>=4+extra.size())extra.emplace_back();
            at(n,row)=rest;
        }
        static float y(unsigned j){return (j+.5f)*2.f/rows-1.f;}
        template<class Body> void add(const Body& body,F weight){
            for(unsigned j=0;j<rows;++j){
                F low,high;
                body.range(y(j),low,high);
                F trim=(high-low)*(.5f-.5f*weight);
                insert(j,low+trim,sel(weight>0,high-trim,F(-1)));
            }
        }
        F bound=0.f,measured=1.f,goal=1.f;
        static inline Mask active(unsigned bits){
#ifdef __AVX512F__
            return Mask(bits);
#else
            auto b=_mm512_set1_epi32(int(bits)),k=_mm512_setr_epi32(1,2,4,8,16,32,64,128);
            return F(_mm512_castsi256_ps(_mm512_cmpeq_epi32(_mm512_and_si512(b,k),k)));
#endif
        }
        // The clipped faces bound an interval on each horizontal line.
        // Integrate its union with the curved sections on that line.
        // Keep both the sampled and exact area of each plate as well.
        __attribute__((noinline)) void wall(const LampSilhouette& body,F block,F du,F dv){
            occupied|=yard::umbra::Table::bits(block>0);
            Range line[rows];
            for(unsigned j=0;j<rows;++j)line[j]={F(-1),F(1)};
            for(unsigned i=0;i<body.count;++i){
                auto& e=body.edges[i];
                auto live=active(e.lanes)&(block>0);
                if(!any(live))continue;
                auto plus=live&(e.x>0),minus=live&(e.x<0);
                F reach=absF(e.x);
                F inverse=-1.f/signCopy(hi(1.e-20f,reach),e.x);
                for(unsigned j=0;j<rows;++j){
                    F c=e.c+e.y*y(j);
                    F cut=c*inverse;
                    auto& r=line[j];
                    r.low=sel(plus,hi(r.low,cut),r.low);
                    r.high=sel(minus,lo(r.high,cut),r.high);
                    r.high=sel(live&(reach<1.e-18f)&(c<0),F(-1),r.high);
                }
            }
            F sample=0;
            for(unsigned j=0;j<rows;++j){
                F a=lo(1.f,line[j].low),b=sel(block>0,hi(-1.f,line[j].high),F(-1));
                sample=sample+hi(0.f,b-a)*(1.f+dv*y(j)+du*(a+b)*.5f);
                insert(j,a,b);
            }
            bound=hi(bound,block);
            measured=measured*(1.f-sat(sample*(.5f/rows)));
            goal=goal*(1.f-block);
        }

        F covered(F du,F dv){
            if(!valid)return hi(bound,1.f-goal);
            F sum=0;
            for(unsigned j=0;j<rows;++j){
                F right=-1.f,base=1.f+dv*y(j),width=0;
                for(unsigned i=0;i<count[j];++i){
                    Range a=at(i,j);
                    a.low=hi(a.low,right);right=hi(right,a.high);
                    width=width+hi(0.f,a.high-a.low)*(base+du*(a.low+a.high)*.5f);
                }
                sum=sum+width;
            }
            F fraction=sat(sum*(.5f/rows));
            // The interval union supplies the actual overlap term.
            // Replace the independent part with its polygon integral.
            // An isolated plate thus keeps its exact area even if an
            // entire horizontal edge passes between two ordinates.
            return hi(bound,sat(fraction-(goal-measured)));
        }
    };

    __attribute__((noinline)) F shape(const Primitive& b,V p,V offset,V axis,V across,F end,F live,F du,F dv){
        V ax(b.u),ay(b.v),az(b.w);
        auto local=[&](V a){return V(dot(a,ax),dot(a,ay),dot(a,az));};
        V q=local(p-V(b.p)),d=local(offset),u=local(axis),v=local(across);
        count=0;possible=live;
        if(!b.type){
            // A secondary ray accepts an entry past 0.72 mm. When
            // every segment is already in this box at a nearer common
            // section, no later positive entry is possible.
            F early=.00072f/hi(.001f,len(offset)+len(axis)+len(across));
            V inner=absV(q+d*early)+(absV(u)+absV(v))*early;
            possible=mask(possible,maxComp(inner)>.999999f);
            if(!any(possible>0))return F(0);
        }
        F closed=0.f;
        if(b.type==2){
            closed=disk(q,d,u,v,end,du,dv);
            if(!any(possible>0))return closed;
        }
        if(b.type==3){
            Plane faces[10];unsigned n=0;
            auto add=[&](float x,float y,float z,float h){
                V a(x,y,z);
                faces[n++]={dot(a,q)-h,dot(a,d),dot(a,u),dot(a,v)};
            };
            auto& k=b.section;
            add(0,1,0,1);add(0,-1,0,1);
            for(float x:{-1.f,1.f}){
                add(x,-k.dx-k.ox*x,0,k.x);
                add(0,-k.dz-k.oz*x,x,k.z);
            }
            for(float x:{-1.f,1.f})for(float z:{-1.f,1.f})
                add(x,-k.dx-k.dz+k.dc-k.ox*x-k.oz*z,z,k.x+k.z-k.cut);
            if(!volume(faces,n,end))return F(0);
        }else{
            Plane faces[6]={{q.x-1,d.x,u.x,v.x},{-q.x-1,-d.x,-u.x,-v.x},
                {q.y-1,d.y,u.y,v.y},{-q.y-1,-d.y,-u.y,-v.y},
                {q.z-1,d.z,u.z,v.z},{-q.z-1,-d.z,-u.z,-v.z}};
            if(!volume(faces,6,end,b.type!=0))return closed;
            if(b.type==1){
                possible=mask(possible,(sq(q.x)+sq(q.z)>1.f)|(absF(q.y)>1.f));
                if(!shaft(q,d,u,v))return F(0);
            }
            if(b.type==4){
                // Complete the square in the tapered radius equation.
                // The authored profile is exactly a clipped ellipsoid
                // after this shear and nonuniform change of basis.
                colonies::Cambium curve(b.section);
                float a=std::max(.000001f,curve.a),s=.5f*curve.b/a;
                float k=1.f/std::sqrt(std::max(.000001f,curve.c+.5f*curve.b*s));
                V scale(k,std::sqrt(a)*k,k);
                q=(curve.local(q)-V(0,s,0))*scale;
                d=curve.local(d)*scale;u=curve.local(u)*scale;v=curve.local(v)*scale;
                // A receiver beyond a cap can lie inside the full
                // ellipsoid even though it is outside the actual loft.
                F cap=possible;
                bool hit=ellipse(q,d,u,v);
                possible=sel(dot(q,q)<1.f,cap,possible);
                if(!hit&&!any(possible>0))return F(0);
            }else if(b.type==2&&!ellipse(q,d,u,v))return closed;
        }
        return closed+covered(du,dv);
    }
};
}
