#pragma once
#include "habitat-craft.hpp"
#include "metal.hpp"

namespace peri::yard {
// A single pressurised launch cabin, in metres in its own frame.
// The three loft sections of the windshield have different pivots.
// Recover the same continuous room from every pane, including a pane
// seen by a secondary reflection ray. Entry and exit are parallel.
struct PilotCell {
    V p,d,iv;
    F t=8.f;
    F slot=0.f;
    V normal=V(0);
    enum : int {Null,Shell,Cloth,Cushion,Steel,Lamp,Lens,Visor,Sleeve,Cuff,Coat,Link,Monitor,Switch,Carbon,Harness,Sill,Glove,Duct,Latch};
    void box(int type,V at,V h){
        V mid=(at-p)*iv,delta=absV(iv)*h;
        V a=mid-delta,b=mid+delta;
        F z=hi(a.x,hi(a.y,a.z));
        auto hit=(z>.001f)&(z<t)&(z<lo(b.x,lo(b.y,b.z)));
        if(!any(hit))return;
        V n=sel(a.x>hi(a.y,a.z),V(-signCopy(1.f,d.x),0,0),
                sel(a.y>a.z,V(0,-signCopy(1.f,d.y),0),V(0,0,-signCopy(1.f,d.z))));
        t=sel(hit,z,t);
        slot=sel(hit,float(type),slot);
        normal=sel(hit,n,normal);
    }
    void oval(int type,V at,V inv){
        V r=(p-at)*inv,w=d*inv;
        F mag=1/hi(1.e-12f,dot(w,w)),mid=-dot(r,w)*mag;
        V off=r+w*mid;
        F span=1.f-dot(off,off);
        auto possible=(span>0)&(mid>0);
        if(!any(possible))return;
        F z=mid-sqrtF(hi(.0f,mag*span));
        auto hit=possible&(z>.001f)&(z<t);
        if(!any(hit))return;
        normal=sel(hit,unitOrZero((r+w*z)*inv),normal);
        t=sel(hit,z,t);
        slot=sel(hit,float(type),slot);
    }
    // Entry and world ray make the same local TBN frame as the glass.
    // Avoid forward projection when the two vectors are nearly parallel.
    static V localLight(const Surface& hit,V d,V n,V ray){
        V w=unitOrZero(hit.n),light=key();
        F facing=dot(w,ray);
        F norm2=hi(.00008f,1.f-facing*facing);
        V projected=(n*(dot(w,light)-facing*dot(ray,light))+
                     d*(dot(ray,light)-facing*dot(w,light))+
                     cross(n,d)*dot(cross(w,ray),light))*(1.f/norm2);
        return mix(n,projected,smooth(.00015f,.001f,norm2));
    }
    // Project the frame and the sloped forward windscreen onto the
    // seats. Daylight enters through exposed panes, never the bulkhead.
    static F solarPanel(V local,V sun,F width){
        F front=(5.438f-local.y-.7061f*local.z)/hi(.013f,sun.y+.7061f*sun.z);
        F edge=(1.714f-absF(local.x))/hi(.013f,absF(sun.x));
        F top=(2.169f-local.y)/hi(.013f,sun.y);
        F t=hi(.011f,lo(front,lo(edge,top)));
        V point=local+sun*t;
        F blur=hi(.004f,width+t*.009f);
        F across=absF(point.x),up=point.y;
        F p=sat(.5f+(point.z-2.441f)/blur)*sat(.5f+(up-1.144f)/blur);
        F ribs=lo(absF(point.z-3.758f),absF(point.z-4.696f));
        F clear=sat(.5f+(ribs-.034f)/blur)*sat(.5f+(across-.058f)/blur);
        F centre=sat(.5f+(point.z-4.047f)/blur);
        F roof=hi(centre,sat(.5f+(across-1.091f)/blur));
        return p*clear*roof*sat((4.6f-t)*1.6f);
    }
    bool reaches(V center,V extent)const{
        V mid=(center-p)*iv,delta=absV(iv)*extent;
        V a=mid-delta,b=mid+delta;
        F near=hi(0.f,hi(a.x,hi(a.y,a.z)));
        return any((near<t)&(near<lo(b.x,lo(b.y,b.z))));
    }
    static F pulse(F x,float pitch,float half,F width){
        F q=absF(frac(x/pitch+.5f)-.5f)*pitch;
        F guard=.5f*width;
        F delta=lo(half,q+guard)-hi(-half,q-guard);
        return mix(sat(delta/width),2.f*half/pitch,smooth(.45f*pitch,pitch,width));
    }
    __attribute__((noinline)) V trace(V ray,V start,F identify,F footprint,F primary,V localSun){
        p=start;d=ray;
        iv=V(1/signCopy(hi(.00001f,absF(d.x)),d.x),1/signCopy(hi(.00001f,absF(d.y)),d.y),
             1/signCopy(hi(.00001f,absF(d.z)),d.z));
        // Opaque crash bulkhead, two utility racks, floor and overhead
        // lighting rails. The two flight displays angle above the sill.
        box(Shell,V(0,1.18f,2.284f),V(1.68f,1.08f,.118f));
        box(Shell,V(0,.485f,3.8f),V(1.633f,.083f,1.81f));
        box(Shell,V(0,1.68f,6.11f),V(1.44f,1.73f,.32f));
        box(Cloth,V(0,1.27f,2.52f),V(.29f,.776f,.126f));
        box(Steel,V(0,1.13f,4.59f),V(1.182f,.216f,.266f));
        box(Steel,V(0,1.069f,3.93f),V(.14f,.177f,.438f));
        box(Monitor,V(0,1.264f,3.999f),V(.109f,.022f,.252f));
        box(Switch,V(0,1.282f,4.312f),V(.11f,.026f,.061f));
        // Hinged breaker banks fit under the pressure sill. The two
        // access doors sit over the flight hydraulics and the narrow
        // central bridge carries a restraint latch and two trim wheels.
        if(reaches(V(0,1.218f,4.43f),V(1.13f,.423f,.381f))){
            box(Steel,V(0,1.094f,4.319f),V(1.09f,.276f,.156f));
            box(Carbon,V(0,1.29f,4.509f),V(1.12f,.081f,.266f));
            box(Latch,V(0,1.35f,4.57f),V(.121f,.059f,.153f));
        }
        box(Sleeve,V(0,1.761f,2.744f),V(.235f,.089f,.076f));
        if(reaches(V(0,1.09f,5.49f),V(1.01f,.402f,.821f))){
            box(Carbon,V(0,1.17f,5.037f),V(.98f,.122f,.26f));
            box(Steel,V(0,1.097f,5.37f),V(.918f,.083f,.076f));
            box(Carbon,V(0,.886f,5.624f),V(.965f,.16f,.291f));
            box(Steel,V(0,.887f,5.869f),V(.487f,.147f,.065f));
        }
        for(float side:{-1.f,1.f}){
            if(reaches(V(.51f*side,1.343f,5.123f),V(.45f,.204f,.413f))){
                box(Sill,V(.509f*side,1.346f,4.973f),V(.421f,.063f,.196f));
                box(Sill,V(.484f*side,1.24f,5.336f),V(.392f,.082f,.153f));
                box(Duct,V(.492f*side,1.32f,5.371f),V(.252f,.011f,.052f));
                box(Latch,V(.655f*side,1.43f,4.821f),V(.162f,.037f,.024f));
            }
            if(reaches(V(1.186f*side,1.123f,4.99f),V(.186f,.364f,.623f))){
                box(Steel,V(1.154f*side,1.156f,4.952f),V(.151f,.136f,.385f));
                box(Cloth,V(1.231f*side,.946f,5.17f),V(.094f,.157f,.389f));
                box(Duct,V(1.211f*side,1.287f,4.953f),V(.061f,.037f,.272f));
            }
            box(Latch,V(.178f*side,1.433f,4.367f),V(.041f,.097f,.069f));
            if(reaches(V(1.17f*side,1.421f,3.717f),V(.144f,.221f,.641f))){
                box(Sleeve,V(1.17f*side,1.37f,3.682f),V(.091f,.091f,.532f));
                box(Steel,V(1.153f*side,1.376f,4.085f),V(.121f,.117f,.044f));
                box(Monitor,V(1.129f*side,1.475f,4.042f),V(.073f,.018f,.081f));
            }
        }
        F seconds=F(float(std::fmod(::ephemeris::time(),64.)));
        for(int s:{-1,1}){
            float x=.562f*s;
            if(!reaches(V(.719f*s,1.44f,3.376f),V(.784f,.861f,1.18f)))continue;
            box(Steel,V(1.337f*s,1.19f,3.351f),V(.092f,.37f,.911f));
            if(reaches(V(x,1.322f,3.017f),V(.437f,.754f,.827f))){
                box(Cloth,V(x,1.31f,2.669f),V(.417f,.689f,.215f));
                box(Lamp,V(x,2.013f,2.872f),V(.201f,.012f,.026f));
                box(Cushion,V(x,1.37f,3.02f),V(.311f,.44f,.14f));
                box(Cushion,V(x,1.813f,3.097f),V(.192f,.183f,.123f));
                box(Cushion,V(x,.902f,3.396f),V(.306f,.136f,.408f));
            }
            if(reaches(V(x,1.37f,4.17f),V(.391f,.273f,.29f))){
                box(Shell,V(x,1.358f,4.27f),V(.372f,.195f,.061f));
                box(Monitor,V(x,1.555f,4.253f),V(.316f,.021f,.064f));
                box(Switch,V(x,1.444f,4.34f),V(.276f,.025f,.012f));
                box(Steel,V(x,1.29f,4.096f),V(.073f,.136f,.162f));
            }
            if(!reaches(V(x,1.495f,3.501f),V(.447f,.793f,.681f)))continue;
            F phase=seconds*.09375f+.137f*identify+.287f*s;
            F arm=phase*.5f+.119f;
            F turn=sine(float(tau)*phase);
            F lean=sine(float(tau)*(phase*.5f+.171f));
            F cursor=sine(float(tau)*arm);
            V head(x+.026f*lean,1.789f+.016f*turn,3.457f+.022f*lean);
            if(reaches(V(x,1.39f,3.39f),V(.267f,.36f,.261f))){
                oval(Coat,V(x,1.421f,3.382f),V(3.96f,3.13f,5.08f));
                oval(Link,V(x,1.604f,3.417f),V(5.33f,16.9f,5.72f));
                oval(Link,V(x,1.103f,3.481f),V(4.127f,16.17f,5.42f));
                box(Harness,V(x,1.318f,3.592f),V(.123f,.096f,.031f));
                box(Latch,V(x,1.279f,3.624f),V(.074f,.034f,.009f));
                box(Duct,V(x+.017f,1.357f,3.616f),V(.067f,.028f,.011f));
            }
            for(int j:{-1,1}){
                float e=j<0?-1.f:1.f;
                F stroke=cursor*(.04f*e),elbow=turn*(.036f*e);
                if(reaches(V(x+.192f*j,1.393f,3.748f),V(.149f,.251f,.397f))){
                    oval(Sleeve,V(x+.226f*j,1.402f+elbow,3.504f),V(10.3f,5.43f,8.38f));
                    oval(Sleeve,V(x+.194f*j+stroke,1.303f+elbow,3.724f),V(12.32f,11.31f,5.343f));
                    box(Cuff,V(x+.178f*j+stroke,1.323f+elbow,3.861f),V(.069f,.075f,.024f));
                    box(Link,V(x+.178f*j+stroke,1.323f+elbow,3.887f),V(.068f,.069f,.009f));
                    oval(Glove,V(x+.173f*j+stroke,1.323f+elbow,3.949f),V(15.59f,14.f,10.52f));
                    oval(Glove,V(x+.135f*j+stroke,1.368f+elbow,3.99f),V(33.27f,34.49f,17.21f));
                }
                if(reaches(V(x+.212f*j,1.482f,3.508f),V(.123f,.184f,.093f))){
                    oval(Harness,V(x+.153f*j,1.485f,3.524f),V(31.3f,5.71f,25.15f));
                    box(Cuff,V(x+.214f*j,1.476f,3.554f),V(.089f,.033f,.025f));
                    box(Cuff,V(x+.156f*j,1.523f,3.568f),V(.023f,.031f,.011f));
                }
                if(reaches(head+V(.161f*j,-.021f,-.025f),V(.089f,.108f,.091f))){
                    oval(Shell,head+V(.142f*j,-.021f,-.025f),V(24.1f,13.16f,13.17f));
                    oval(Steel,head+V(.168f*j,-.021f,-.025f),V(44.1f,19.f,19.f));
                    oval(Link,head+V(.173f*j,-.021f,-.025f),V(38.1f,36.f,36.f));
                }
                box(Link,V(x+.278f*j,1.92f,2.916f),V(.033f,.071f,.072f));
                if(reaches(V(x+.328f*j,1.193f,3.759f),V(.065f,.161f,.511f))){
                    box(Carbon,V(x+.328f*j,1.178f,3.69f),V(.048f,.066f,.408f));
                    box(Monitor,V(x+.328f*j,1.245f,3.792f),V(.035f,.023f,.162f));
                    box(Latch,V(x+.328f*j,1.292f,3.532f),V(.027f,.032f,.037f));
                }
            }
            if(reaches(head+V(0,0,.011f),V(.228f,.199f,.236f))){
                oval(Lens,head,V(6.34f,5.62f,5.84f));
                V visor=head+V(.05f*turn,.006f,.079f);
                oval(Carbon,visor,V(6.81f,8.31f,8.013f));
                oval(Visor,visor+V(0,.002f,.011f),V(6.92f,8.82f,8.14f));
            }
        }
        V q=p+d*t;
        auto is=[&](int k){return absF(slot-float(k))<.5f;};
        V N=normal;
        // Side rails, woven pressure fabric and the hard-coated canopy
        // need different spatial cutoffs. All marks use cabin coordinates
        // so that no effect swims as a pilot pulls alongside.
        auto suit=is(Sleeve)|is(Coat)|is(Glove)|is(Harness);
        F width=lo(.24f,hi(.0011f,footprint+.001f*t));
        F detail=smooth(.063f,.009f,width);
        F finish=smooth(.015f,.002f,width);
        F grain=F(.5f),oil=F(.5f);
        if(any(detail>0.f)){
            F scratch=.5f+.5f*noise(q*V(149.f,137.f,166.f));
            F layer=.5f+.5f*noise(q*V(13.f,16.f,19.f));
            grain=grain+(scratch-.5f)*finish;
            oil=oil+(layer-.5f)*detail;
            V tangent=unitOrZero(cross(N,V(.487f,.723f,.383f)));
            V side=cross(N,tangent);
            F amount=sel(suit,F(.311f),F(.048f))*detail;
            amount=sel(is(Visor),.005f,amount);
            F weave=sine(75.f*q.y+9.f*layer+9.f*q.z);
            F puff=sine(63.f*(q.x+.7f*q.y)-4.f*layer);
            V slope=tangent*(weave*.31f+.46f*(layer-.5f))
                          +side*(puff*.24f+.113f*(scratch-.5f));
            V formed=unitOrZero(N+slope*amount);
            N=sel(detail>0,formed,N);
        }

        F inWall=hi(.13f,1.f-absF(q.x)*.42f);
        V lamp=unitOrZero(V(0,2.03f,2.99f)-q);
        V screen=unitOrZero(V(0,1.508f,4.298f)-q);
        F ndv=sat(-dot(N,d));
        F overhead=sat(dot(N,lamp));
        F instrument=sat(dot(N,screen))*sat(1.76f-absF(q.z-4.23f));
        V albedo=V(.107f,.152f,.171f);
        albedo=sel(is(Null),V(.029f,.047f,.056f),albedo);
        albedo=sel(is(Cloth),V(.179f,.167f,.132f),albedo);
        albedo=sel(is(Cushion),V(.023f,.039f,.053f),albedo);
        albedo=sel(is(Steel)|is(Link),V(.21f,.265f,.323f),albedo);
        albedo=sel(is(Coat)|is(Sleeve),sel(q.x<0,V(.837f,.198f,.045f),V(.129f,.341f,.557f)),albedo);
        albedo=sel(is(Cuff)|is(Lens),V(.72f,.734f,.727f),albedo);
        albedo=sel(is(Visor),V(.026f,.046f,.06f),albedo);
        F lamps=pulse(q.x,.081f,.005f,width);
        F data=pulse(q.x+q.z,.029f,.0027f,width);
        F vents=pulse(q.x,.018f,.006f,width);
        F buckle=pulse(q.y*1.17f+q.z,.013f,.004f,width);
        F crown=absF(absF(q.x)-.561f);
        F label=smooth(.058f,.044f,absF(q.z-4.847f));
        F bolts=pulse(q.x,.267f,.006f,width)*pulse(q.z,.102f,.006f,width);
        F band=pulse(q.x+.011f,.227f,.005f,width);
        albedo=sel(is(Sill),V(.073f,.097f,.122f)*(1.f-.35f*band-.29f*buckle*label)+V(.286f)*bolts,albedo);
        albedo=sel(is(Carbon),V(.026f,.042f,.053f)*(.833f+.16f*data),albedo);
        albedo=sel(is(Harness),V(.068f,.093f,.115f)*(.621f+.56f*buckle),albedo);
        albedo=sel(is(Latch),mix(V(.082f,.105f,.122f),V(.876f,.441f,.139f),lamps),albedo);
        albedo=sel(is(Duct),V(.172f,.188f,.197f)*(1.f-.889f*vents),albedo);
        albedo=sel(is(Glove),V(.162f,.193f,.218f)*(1.f-.451f*data),albedo);
        F chest=smooth(.139f,.116f,crown)*smooth(.044f,.032f,absF(q.y-1.487f));
        F zipper=smooth(.009f,.003f,crown)*detail;
        albedo=sel(is(Coat),mix(albedo,V(.121f,.135f,.187f),zipper+chest*.58f),albedo);
        F badge=smooth(.039f,.031f,absF(q.y-1.437f))*smooth(.016f,.007f,absF(crown-.281f));
        albedo=sel(is(Sleeve),mix(albedo,V(.61f,.71f,.79f),badge*detail),albedo);
        F helmet=pulse(q.y-.119f,.144f,.004f,width);
        albedo=sel(is(Lens),albedo*(1.f-.436f*helmet-.429f*smooth(.157f,.174f,crown)),albedo);
        albedo=sel(is(Cloth),albedo*(1.f-.49f*band),albedo);
        albedo=albedo*(.862f+.106f*grain+.173f*oil);
        F sheltered=smooth(.69f,.12f,absF(q.z-2.82f));
        F low=smooth(1.462f,1.083f,q.y);
        F helmetShadow=smooth(.435f,.296f,crown)*smooth(.4f,.02f,absF(q.z-3.18f));
        V diffuse=V(.016f,.026f,.047f)*(.55f+.45f*inWall);
        diffuse=diffuse+V(.781f,.603f,.389f)*(overhead*(.358f+.681f*sheltered));
        diffuse=diffuse+V(.052f,.119f,.137f)*instrument;
        if(any(primary>.001f)){
            F open=solarPanel(q,localSun,width);
            diffuse=diffuse+V(.871f,.822f,.771f)*(primary*open*sat(dot(N,localSun)));
        }
        diffuse=diffuse*((1.f-.48f*low)*(1.f-.53f*helmetShadow));
        V lit=diffuse*albedo;
        V reflection=d-N*(2.f*dot(d,N));
        F edge=pow5(1.f-ndv);
        F bare=mask(1.f,is(Latch)|is(Steel)|is(Sill)|is(Lens)|is(Link));
        F roughness=sat(.71f-.38f*bare+.172f*(oil-.5f));
        F coat=(.047f+.183f*bare+.224f*edge)*(.768f+.623f*grain);
        F hot=sq(sat(dot(reflection,lamp))),cool=sq(sat(dot(reflection,screen)));
        F lampShape=mix(pow16(hot),sq(hot),roughness*.57f);
        F screenShape=mix(pow16(cool),sq(cool),roughness*.46f);
        lit=lit+(V(.911f,.742f,.523f)*lampShape+V(.111f,.372f,.629f)*screenShape)*coat;
        V lightBar=V(.173f,.417f,.814f)*(sat(.98f-absF(q.y-1.375f)*3.844f)*sat(1.f-absF(q.z-4.28f)*2.1f));
        lit=lit+albedo*lightBar*.247f;
        // The spherical shield reflects binding rails, two illuminated
        // displays and the overhead instrument strip at different depths.
        if(any(is(Visor))){
            F reach=(4.213f-q.z)/hi(.013f,reflection.z);
            V pane=q+reflection*reach;
            F field=smooth(.343f,.302f,absF(absF(pane.x)-.56f));
            F bevel=smooth(.151f,.129f,absF(pane.y-1.492f));
            F rail=smooth(.079f,.043f,absF(pane.x));
            F glass=sat(.12f+reflection.y*1.72f)*(1.f-rail*.92f);
            F strip=smooth(.047f,.023f,absF(reflection.y-.387f));
            V sky=mix(V(.007f,.011f,.017f),V(.162f,.319f,.541f),glass);
            V glare=sky+V(.031f,.149f,.234f)*(field*bevel)+V(.34f,.417f,.503f)*strip*glass
                  +V(1.18f,.712f,.376f)*pow16(sat(dot(reflection,lamp)));
            lit=sel(is(Visor),lit+glare*(.368f+.682f*edge),lit);
        }
        F row=smooth(.223f,.162f,crown);
        F grid=hi(pulse(q.x,.035f,.002f,width),pulse(q.z,.032f,.0014f,width));
        V display=mix(V(.009f,.048f,.072f),V(.017f,.264f,.337f),row);
        F louver=pulse(q.x,.018f,.004f,width)*smooth(.242f,.176f,crown);
        V screenLight=display+V(.194f,.691f,.833f)*(data*lamps+.31f*grid);
        V socket=V(.102f,.124f,.13f)*diffuse*(1.f-.813f*louver);
        lit=sel(is(Monitor),mix(socket,screenLight,sat(.054f+N.y-N.z)),lit);
        F amber=lamps*pulse(q.y+.05f,.277f,.006f,width);
        F on=hi(.08f,smooth(.73f,.71f,absF(q.x)));
        amber=amber*on;
        lit=sel(is(Switch),socket+V(.957f,.243f,.027f)*amber+V(.047f,.491f,.18f)*bolts,lit);
        lit=sel(is(Lamp),V(1.42f,1.12f,.734f),lit);
        return lit;
    }
    static V receive(const Surface& s,F id,F footprint,F sunlight,F view,F aperture,V ray){
        F y=sel(s.origin<3.6f,1.0875f,sel(s.origin<4.92f,1.039f,.587f));
        V p(s.coordinates.x,s.coordinates.z+y,s.coordinates.y+s.origin);
        V d=unitOrZero(V(s.incident.x,s.incident.z,s.incident.y));
        V n=unitOrZero(V(s.normal.x/hi(.001f,s.extents.x),s.normal.z/hi(.001f,s.extents.z),
                         s.normal.y/hi(.001f,s.extents.y)));
        V localSun(0);
        if(any((sunlight>.001f)&(aperture>.0f)))localSun=localLight(s,d,n,ray);
        n=sel(dot(n,d)>0,-n,n);
        F a=sat(-dot(n,d));
        F b=sqrtF(1.f-.46f*(1.f-a*a));
        p=p+(d*.67823f+n*(a*.67823f-b))*(.022f/b);
        F glass=(1.f-pow5(1.f-view));
        F transfer=.626f*glass*glass*aperture;
        V avg(.026f,.029f,.033f);
        avg=avg*(.811f+.178f*absF(d.z)+.405f*absF(d.y)+.11f*sunlight);
        F resolve=smooth(.152f,.035f,footprint);
        V cabin=avg;
        if(any((resolve>0)&(aperture>0))){
            PilotCell room;
            cabin=mix(avg,room.trace(d,p,id,footprint,sunlight,localSun),resolve);
        }
        return cabin*V(.822f,.937f,1.f)*transfer;
    }
};
}
