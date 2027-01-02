"""What FTLC does not take from the game's C++ as it is: GNU vectors mixed with Intel types, a few lookups, OpenMP."""
from pathlib import Path
import hashlib,re,small,workshare,json

SAME=re.compile(r'\bstd::(clamp|sort|nth_element|partial_sort|priority_queue|make_heap|push_heap|pop_heap|partition|unordered_map|unordered_set)\b')  # see same.hpp and table.hpp

# FTLC stops inlining into a function whose frame passes 64 KB, unless it must. The scene's large functions pass that with their
# first few hundred vectors, and then every sum of 16 lanes was a call that takes and gives its numbers through memory.
SMALL=re.compile(r'^((?:template<[^<>]*> *)?)inline (?=(?:F|V|I|Mask|bool) \w+)',re.M)
MAKERS=re.compile(r'^    (?=(?:explicit )?[FV]\([^()]*\) ?[:{=]|V& operator|Lanes& operator|operator Gnu|float&? operator)',re.M)  # the same for what makes a vector
PLAIN=re.compile(r'std::is_trivially_copyable(?:_v<[\w:]+>|<[\w:]+>::value)')  # still true of the bytes, but no longer by the letter, see V below

def replace_once(text,before,after):
    if text.count(before)!=1:
        raise ValueError('review changed production expression '+repr(before[:110]))
    return text.replace(before,after)

# An array's length that hangs on another argument of the template, as in `T (&out)[Wide::N]`: FTLC takes 1 for it, and then nothing fits. So it is found from the array.
LENGTH=re.compile(r'(template ?<)([^<>]*)(>\s*[\w:&* ]+\((?:[^(){};]|\(&\w+\))*?\(&\w+\))\[(\w+)::\w+\]')
CAST=re.compile(r'\((?!__m)[A-Z]\w*\) ?_mm\d*_\w+(?=\()')

def length(m):
    return f'{m[1]}{m[2]},unsigned long ftl_length{m[3]}[ftl_length]' if re.search(rf'\b(?:class|typename) {m[4]}\b',m[2]) else m[0]

def intel(text):
    """`(Four)_mm256_sqrt_pd(x)`: who writes such a cast works with the compiler's own vectors, and may give the function one."""
    for m in reversed([*CAST.finditer(text)]):
        end,deep,parts,begin=m.end(),0,[],m.end()+1
        while True:
            c=text[end];deep+=(c in '([{')-(c in ')]}')
            if c==',' and deep==1 or not deep:parts.append(text[begin:end]);begin=end+1
            if not deep:break
            end+=1
        parts=[p if re.match(r'\(?_*mm?\d*_|\(__m',p) or not re.search(r'[a-z]',p) else f'ftl_same::intel({p})' for p in parts]
        text=text[:m.end()+1]+','.join(parts)+text[end:]
    return text

def common(text):
    """What holds for every part of the game."""
    return intel(LENGTH.sub(length,small.inline(text)))

def world_state(text):
    text=replace_once(text,'#pragma once','#pragma once\n#include <immintrin.h>')
    return replace_once(text,'const V root=__builtin_ia32_sqrtps256(t>1.f?1.f:t);',
        '''const V bounded=t>1.f?1.f:t;
            __m256 packet;
            static_assert(sizeof(packet)==sizeof(V));
            std::memcpy(&packet,&bounded,sizeof(packet));
            packet=_mm256_sqrt_ps(packet);
            V root;
            std::memcpy(&root,&packet,sizeof(root));''')

def adapt(name,text):
    text=SAME.sub(r'ftl_same::\1',text)
    text=PLAIN.sub('true',text)
    if name=='simd.hpp':text=SMALL.sub(r'\1inline __attribute__((always_inline)) ',text)
    if name=='simd.hpp':  # GNU vectors and Intel's are two types to FTLC. The game takes them for one, so the 16 lanes turn into either
        text=replace_once(text,'''struct F {
    __m512 v;
''','''using Gnu=float __attribute__((vector_size(64)));
struct Lanes : __m512 {
    Lanes()=default;
    Lanes& operator=(__m512 x){static_cast<__m512&>(*this)=x;return *this;}
    operator Gnu() const {Gnu x;__builtin_memcpy(&x,this,sizeof x);return x;}
    float& operator[](int i){return reinterpret_cast<float*>(this)[i];}
    float operator[](int i) const {return reinterpret_cast<const float*>(this)[i];}
};
struct F {
    Lanes v;
''')
        # Set on every way that can be taken, but not on one that only looks possible: there FTLC gives the value of an earlier turn of the loop. So none starts without a value.
        text=replace_once(text,'    F() = default;\n','    F() {v=_mm512_setzero_ps();}\n')
        text=replace_once(text,'    F(float x): v(_mm512_set1_ps(x)) {}\n','    F(float x) {v=_mm512_set1_ps(x);}\n')
        text=replace_once(text,'    F(__m512 x): v(x) {}\n','''    F(__m512 x) {v=x;}
    F(Gnu x) {__builtin_memcpy(&v,&x,sizeof v);}
''')
        # FTLC copies what is larger than 64 bytes in halves of 32, and the processor waits when 64 are read right after that. So the three of a V are copied one by one.
        text=replace_once(text,'    V()=default;\n','''    V()=default;
    V(const V& o): x(o.x),y(o.y),z(o.z) {}
    V& operator=(const V& o){x=o.x;y=o.y;z=o.z;return *this;}
''')
        text=MAKERS.sub('    __attribute__((always_inline)) ',text)
    if name=='vector.hpp' and 'namespace cw::material' in text:
        wide=lambda s:re.sub(r'\b([abcv])\b(?=[,)])',r'ftl_packet<__m512>(\1)',s)
        for a in ('_mm512_fmadd_ps(a, b, c)','_mm512_sqrt_ps(v)'):text=replace_once(text,'return '+a,'return ftl_packet<F>('+wide(a)+')')
        text=replace_once(text,'return _mm512_permutex2var_ps(_mm512_loadu_ps(table), (__m512i)i, _mm512_loadu_ps(table + 16));',
            'return ftl_packet<F>(_mm512_permutex2var_ps(_mm512_loadu_ps(table), ftl_packet<__m512i>(i), _mm512_loadu_ps(table + 16)));')
        text=replace_once(text,'_mm512_test_epi32_mask((__m512i)mask, (__m512i)mask)','_mm512_test_epi32_mask(ftl_packet<__m512i>(mask), ftl_packet<__m512i>(mask))')
        for a,b in (('a < b ? a : b','min'),('a > b ? a : b','max')):text=replace_once(text,'return '+a,'return ftl_packet<F>('+wide(f'_mm512_{b}_ps(a, b)')+')')
    if name=='world-state.hpp':text=world_state(text)
    if name=='cover-flux.hpp':
        text=replace_once(text,
            'if(_mm512_cmp_ps_mask(pa+pb,all(0.f),_CMP_NEQ_UQ)){',
            '''auto packet=[](Quad value){
        static_assert(sizeof(value)==sizeof(__m512));
        __m512 v;
        __builtin_memcpy(&v,&value,sizeof(v));
        return v;
    };
    if(_mm512_cmp_ps_mask(packet(pa+pb),packet(all(0.f)),_CMP_NEQ_UQ)){''')
    if name=='land-floor.hpp':
        text=replace_once(text,'D p=(a/size+1.)*(.5*side);',
            '''D p=_mm512_mul_pd(_mm512_add_pd(_mm512_div_pd(a,size),_mm512_set1_pd(1.)),_mm512_set1_pd(.5*side));''')
        text=replace_once(text,'_mm512_cvtpd_ps(p-_mm512_cvtepi32_pd(i))',
            '_mm512_cvtpd_ps(_mm512_sub_pd(p,_mm512_cvtepi32_pd(i)))')
    if name=='closure.hpp':
        text=replace_once(text,'using Q=float __attribute__((vector_size(sizeof(F)/2)));','using Q=__m256;')
        text=replace_once(text,'return __builtin_convertvector(p,T);','return _mm512_cvtps_pd(p);')
        text=replace_once(text,'const T x=lift(dp.x)+origin[0],y=lift(dp.y)+origin[1],z=lift(dp.z)+origin[2];',
            '''const T x=_mm512_add_pd(lift(dp.x),_mm512_set1_pd(origin[0])),
                    y=_mm512_add_pd(lift(dp.y),_mm512_set1_pd(origin[1])),
                    z=_mm512_add_pd(lift(dp.z),_mm512_set1_pd(origin[2]));''')
        text=replace_once(text,'const T length=_mm512_sqrt_pd(y*y+r*r);',
            'const T length=_mm512_sqrt_pd(_mm512_add_pd(_mm512_mul_pd(y,y),_mm512_mul_pd(r,r)));')
        text=replace_once(text,'const T azimuth=angle*(2./cover::pi);',
            'const T azimuth=_mm512_mul_pd(angle,_mm512_set1_pd(2./cover::pi));')
        text=replace_once(text,'const T divisor=length*(length+signedLike(y,T{}));',
            'const T divisor=_mm512_mul_pd(length,_mm512_add_pd(length,signedLike(y,_mm512_setzero_pd())));')
        text=replace_once(text,'const T radius=r/_mm512_sqrt_pd(_mm512_max_pd(divisor,_mm512_set1_pd(1.e-40)));',
            'const T radius=_mm512_div_pd(r,_mm512_sqrt_pd(_mm512_max_pd(divisor,_mm512_set1_pd(1.e-40))));')
        text=replace_once(text,'const T a=radius*(1.-azimuth),b=radius*azimuth;',
            '''const T one=_mm512_set1_pd(1.),offset=_mm512_set1_pd(.5);
            const T a=_mm512_mul_pd(radius,_mm512_sub_pd(one,azimuth)),b=_mm512_mul_pd(radius,azimuth);
            auto lower=_mm512_cmp_pd_mask(y,_mm512_setzero_pd(),_CMP_LT_OQ);''')
        text=replace_once(text,'const T u=.5+.5*signedLike(y<0.?1.-b:a,x);',
            'const T u=_mm512_add_pd(offset,_mm512_mul_pd(offset,signedLike(_mm512_mask_blend_pd(lower,a,_mm512_sub_pd(one,b)),x)));')
        text=replace_once(text,'const T v=.5+.5*signedLike(y<0.?1.-a:b,z);',
            'const T v=_mm512_add_pd(offset,_mm512_mul_pd(offset,signedLike(_mm512_mask_blend_pd(lower,b,_mm512_sub_pd(one,a)),z)));')
    if name=='civ-city-draw.hpp':
        text=replace_once(text,'light=foliage::Field{};','light=foliage::Field();')
        text+='\nextern "C" double ftl_land_height(int body,double x,double y,double z){return civcity::landHeight(body,x,y,z);}\n'  # for the towns, see city()
    if name=='civ-city-draw.hpp':
        for typ in ('SkyStore','LampTable'):
            text=text.replace('peri::civ::'+typ,'::peri::civ::'+typ)
        decl='struct Slot {std::mutex door;bool looked=false;std::shared_ptr<const ::peri::civ::LampTable> it;};'
        text=replace_once(text,decl+'static std::map<int,Slot> kept;Slot& mine=',
            'static std::map<int,LampFileSlot> kept;LampFileSlot& mine=')
        sig='static std::shared_ptr<const ::peri::civ::LampTable> tableOf('
        text=replace_once(text,sig,decl.replace('struct Slot','struct LampFileSlot')+'\n    '+sig)
    if name=='civ-city-draw.hpp':
        text=re.sub(r'(?<!:)\bperi::civ::','::peri::civ::',text)
        text=text.replace('foliage::Field{}','foliage::Field()')
    if name=='convection.hpp':
        text=replace_once(text,'Guide loSite{},hiSite{};','Guide loSite=Guide(),hiSite=Guide();')
        text=replace_once(text,'Guide fillLo{},fillHi{};','Guide fillLo=Guide(),fillHi=Guide();')
    if name=='habitat-nursery.hpp':
        first=text.index('template<bool filtered,bool cover=false,bool projection=false>')
        text=text[:first]+re.sub(r'\bcover\b','coverOnly',text[first:])
    if name=='habitat-rays.hpp':
        text=replace_once(text,'auto low=__builtin_shufflevector(ends,ends,0,1,2,3);',
            '__m128 low,neg;__builtin_memcpy(&low,&ends,sizeof(low));')
        text=replace_once(text,'auto neg=__builtin_shufflevector(ends,ends,4,5,6,7);',
            '__builtin_memcpy(&neg,reinterpret_cast<const char*>(&ends)+sizeof(low),sizeof(neg));')
        text=replace_once(text,'Pair ends=__builtin_shufflevector(low,high,0,1,2,3,4,5,6,7);',
            '''Pair ends;
            __builtin_memcpy(&ends,&low,sizeof(low));
            __builtin_memcpy(reinterpret_cast<char*>(&ends)+sizeof(low),&high,sizeof(high));''')
    if name=='city-return.hpp':
        text=replace_once(text,'const D one=_mm512_set1_pd(1.);','const D one=D{}+1.;')
        text=replace_once(text,'return _mm512_min_pd(_mm512_set1_pd(b),_mm512_max_pd(_mm512_set1_pd(a),x));',
            '''__m512d v;
        static_assert(sizeof(v)==sizeof(x));
        __builtin_memcpy(&v,&x,sizeof(v));
        v=_mm512_min_pd(_mm512_set1_pd(b),_mm512_max_pd(_mm512_set1_pd(a),v));
        __builtin_memcpy(&x,&v,sizeof(x));return x;''')
    if name=='foliage-path.hpp':
        text=replace_once(text,'_mm512_mask_permutexvar_ps(a.v,~receivers,ivec(k),a.v)',
            '_mm512_mask_blend_ps(__mmask16(~receivers),a.v,_mm512_permutexvar_ps(ivec(k),a.v))')
    if name=='scene.cpp':
        text='''#include "ftlc_work.hpp"
// GNU C++ vectors and Intel intrinsics have distinct FTLC types.
template<class To,class From> inline To ftl_packet(const From& x) {
    static_assert(sizeof(To)==sizeof(From));
    To y;
    __builtin_memcpy(&y,&x,sizeof(y));
    return y;
}
'''+text
    if name=='habitat-nursery.hpp':
        text=text.replace('Record integral(', 'Record sprigIntegral(')
        text=text.replace('integral<coverOnly>','sprigIntegral<(coverOnly)>')
    if name=='stand-optics.hpp':
        # highest() uses the same packet twice. Convert both arguments
        # before matching the distinct positive-lane comparison below.
        if 'highest(Packet v)' in text:
            text=replace_once(text,'_mm512_cmp_ps_mask(v,_mm512_set1_ps(_mm512_reduce_max_ps(v)),',
                 '_mm512_cmp_ps_mask(ftl_packet<__m512>(v),_mm512_set1_ps(_mm512_reduce_max_ps(ftl_packet<__m512>(v))),')
        for arg in ('r','v','ahead','gate'):
            text=replace_once(text,'_mm512_cmp_ps_mask('+arg+',','_mm512_cmp_ps_mask(ftl_packet<__m512>('+arg+'),')
        text=replace_once(text,'return _mm512_sqrt_ps(x);',
             'return ftl_packet<Packet>(_mm512_sqrt_ps(ftl_packet<__m512>(x)));')
    if name=='watershed.hpp':
        for op in ('floor','sqrt'):
            text=replace_once(text,'if constexpr(lanes==8)return _mm512_'+op+'_pd(x);',
                'if constexpr(lanes==8)return ftl_packet<D>(_mm512_'+op+'_pd(ftl_packet<__m512d>(x)));')
        text=text.replace('__builtin_ia32_roundpd256(x,1)','ftl_packet<D>(_mm256_floor_pd(ftl_packet<__m256d>(x)))')
        text=text.replace('__builtin_ia32_sqrtpd256(x)','ftl_packet<D>(_mm256_sqrt_pd(ftl_packet<__m256d>(x)))')
    if name=='stands.hpp':
        text=replace_once(text,'cell->tree=std::move(root);','cell->tree.reset(root.release());')
    if name=='ship-points.hpp':
        text=replace_once(text,'picture=std::make_unique<Portrait>(c,s,x,y,z,units,rays);',
            'picture.reset(new Portrait(c,s,x,y,z,units,rays));')
    if name=='habitat-emitters.hpp':
        for before,after in [
            ('((i+splat(.5f))+splat(start))*splat(pitch)-splat(base)',
             '_mm512_sub_ps(_mm512_mul_ps(_mm512_add_ps(_mm512_add_ps(i,splat(.5f)),splat(start)),splat(pitch)),splat(base))'),
            ('_mm512_cvtepi32_ps(ordinal)+splat(.25f)','_mm512_add_ps(_mm512_cvtepi32_ps(ordinal),splat(.25f))'),
            ('_mm512_cvttps_epi32(f*sx)','_mm512_cvttps_epi32(_mm512_mul_ps(f,sx))'),
            ('_mm512_cvttps_epi32(f*sy)','_mm512_cvttps_epi32(_mm512_mul_ps(f,sy))'),
            ('auto dot=X*tx+Y*ty+Z*tz;', 'auto dot=_mm512_add_ps(_mm512_add_ps(_mm512_mul_ps(X,tx),_mm512_mul_ps(Y,ty)),_mm512_mul_ps(Z,tz));'),
            ('auto a=X-tx*t,b=Y-ty*t,c=Z-tz*t;', 'auto a=_mm512_sub_ps(X,_mm512_mul_ps(tx,t)),b=_mm512_sub_ps(Y,_mm512_mul_ps(ty,t)),c=_mm512_sub_ps(Z,_mm512_mul_ps(tz,t));'),
            ('auto range2=a*a+b*b+c*c;','auto range2=_mm512_add_ps(_mm512_add_ps(_mm512_mul_ps(a,a),_mm512_mul_ps(b,b)),_mm512_mul_ps(c,c));'),
            ('auto ahead=X*splat(l.normal.x)+Y*splat(l.normal.y)+Z*splat(l.normal.z);','auto ahead=_mm512_add_ps(_mm512_add_ps(_mm512_mul_ps(X,splat(l.normal.x)),_mm512_mul_ps(Y,splat(l.normal.y))),_mm512_mul_ps(Z,splat(l.normal.z)));'),
            ('ahead+splat(r),splat(l.edge)*(range-splat(r))','_mm512_add_ps(ahead,splat(r)),_mm512_mul_ps(splat(l.edge),_mm512_sub_ps(range,splat(r)))')
        ]:text=replace_once(text,before,after)
    if name=='habitat-planet.hpp':text=text.replace('foliage::Field{}','foliage::Field()')
    if name=='civ-bedlight.hpp':
        text=re.sub(r'(?<!:)\bperi::ringsim::','::peri::ringsim::',text)
    if name=='star-raster.hpp':
        text=replace_once(text,'_mm512_maskz_permutexvar_ps(inside,offsets,weights.v)',
            '_mm512_maskz_mov_ps(inside,_mm512_permutexvar_ps(offsets,weights.v))')
    if name=='isles.hpp':
        text=replace_once(text,'_mm512_cvtps_pd(q)+bias','_mm512_add_pd(_mm512_cvtps_pd(q),_mm512_set1_pd(bias))')
        text=replace_once(text,'_mm512_set1_pd(1.)/_mm512_max_pd(_mm512_abs_pd(w),_mm512_set1_pd(1.e-9))',
            '_mm512_div_pd(_mm512_set1_pd(1.),_mm512_max_pd(_mm512_abs_pd(w),_mm512_set1_pd(1.e-9)))')
        text=replace_once(text,'_mm512_cvttpd_epi32((v*r+1.)*(.5*N))',
            '_mm512_cvttpd_epi32(_mm512_mul_pd(_mm512_add_pd(_mm512_mul_pd(v,r),_mm512_set1_pd(1.)),_mm512_set1_pd(.5*N)))')
    if name=='umbra.hpp':
        text=replace_once(text,'using T=__m512d;','''using T=double __attribute__((vector_size(64)));
    static T maxPacket(T x,T y){
        return ftl_packet<T>(_mm512_max_pd(ftl_packet<__m512d>(x),ftl_packet<__m512d>(y)));
    }
    static T minPacket(T x,T y){
        return ftl_packet<T>(_mm512_min_pd(ftl_packet<__m512d>(x),ftl_packet<__m512d>(y)));
    }''')
        for before,after in [('_mm512_max_pd(y,-y)','maxPacket(y,-y)'),('_mm512_max_pd(x,-x)','maxPacket(x,-x)'),
            ('_mm512_min_pd(a,b)','minPacket(a,b)'),('_mm512_max_pd(a,b)','maxPacket(a,b)'),
            ('_mm512_max_pd(r,_mm512_set1_pd(1.e-100))','maxPacket(r,T{}+1.e-100)'),
            ('_mm512_store_pd(across+first,azimuth);','_mm512_store_pd(across+first,ftl_packet<__m512d>(azimuth));'),
            ('_mm512_store_pd(south+first,phase(_mm512_sqrt_pd(u*u+v*v),s));',
             '_mm512_store_pd(south+first,ftl_packet<__m512d>(phase(ftl_packet<T>(_mm512_sqrt_pd(ftl_packet<__m512d>(u*u+v*v))),s)));'),
            ('_mm512_load_pd(angle+first)*scale','ftl_packet<T>(_mm512_load_pd(angle+first))*scale')]:
            text=replace_once(text,before,after)
    if name=='habitat-emitters.hpp':
        for mask,n in [('0xfffe',15),('0xfffc',14),('0xfff0',12),('0xff00',8)]:
            text=replace_once(text,f'_mm512_maskz_alignr_epi32({mask},p,p,{n})',
               f'_mm512_mask_blend_epi32({mask},_mm512_setzero_si512(),_mm512_alignr_epi32(p,p,{n}))')
    return common(text)

def city(name,text):
    """The towns, the cable, the traffic: written for clang."""
    text=SAME.sub(r'ftl_same::\1',text)
    text=text.replace('__builtin_elementwise_sqrt','ftl_sqrt').replace('__builtin_elementwise_floor','ftl_floor').replace('__builtin_reduce_or','ftl_any').replace('__builtin_reduce_max','ftl_most').replace('__builtin_reduce_min','ftl_least')
    if name in ('people.hpp','crowd.hpp'):text=re.sub(r'(?<![\w.>])(?<!::)noise\(\{','noise(V{',text)
    if name=='footing.hpp':text=text.replace('const Foot& f=','const auto& f=')
    # Towns that take their ground from seat.hpp already share the
    # game's terrain. Only the older header needs the weak symbol bound.
    if name=='moon-ground.hpp' and '#include "seat.hpp"' not in text:
        text=replace_once(text,'__attribute__((weak)) double landHeight(int body,double x,double y,double z);',
            'extern "C" double ftl_land_height(int,double,double,double);static double (*const landHeight)(int,double,double,double)=ftl_land_height;')
    return common(text)
