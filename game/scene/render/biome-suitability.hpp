#pragma once
// Pelagos. Include from file scope. Scalar users can define PERI_BIOME_SCALAR.
// The same response functions are generated for the walking server.
// The 77 knots are the signed rotation latitudes of season.hpp, south to north.
// Store the eight-year mean of the warmest and coldest eighth of each orbit.
// Fixed climate supports are independent of clock, observer and terrain edits.
#include "season.hpp"
#if defined(__AVX2__) && !defined(PERI_BIOME_SCALAR)
#include "core.h"
#include "season-field.hpp"
#endif
namespace peri::biome {
template<class T> struct Suitability {
    T annualC,winterC,summerC,coldSeaC,warmSeaC,rain,wet,supply,demand;
    T arid,humid,growing,dunes,snow,ice,glacial,fjords,lakes,tropical,birch,grass,marsh;
};
namespace detail {
static_assert(season::detail::latN==38);
inline constexpr float orbit[7][77]={
    {0.2846043f,0.2846247f,0.2846881f,0.2848239f,0.2850329f,0.2852941f,0.2856113f,0.2860079f,
     0.2876469f,0.2895222f,0.2916522f,0.2941125f,0.2969473f,0.3002864f,0.3043917f,0.3096535f,
     0.3152608f,0.3208759f,0.3263569f,0.3316309f,0.3366585f,0.3414180f,0.3458978f,0.3500928f,
     0.3540012f,0.3576237f,0.3609620f,0.3640187f,0.3667969f,0.3692994f,0.3715294f,0.3734896f,
     0.3751826f,0.3766107f,0.3777758f,0.3786796f,0.3793233f,0.3797079f,0.3798339f,0.3797015f,
     0.3793105f,0.3786604f,0.3777503f,0.3765788f,0.3751444f,0.3734450f,0.3714784f,0.3692421f,
     0.3667331f,0.3639486f,0.3608855f,0.3575408f,0.3539120f,0.3499972f,0.3457959f,0.3413096f,
     0.3365438f,0.3315099f,0.3262294f,0.3207421f,0.3151206f,0.3095069f,0.3042388f,0.3001271f,
     0.2967817f,0.2939404f,0.2914738f,0.2893375f,0.2874557f,0.2858104f,0.2854121f,0.2850935f,
     0.2848311f,0.2846212f,0.2844847f,0.2844209f,0.2844004f},
    {-11.9533748f,-11.9542287f,-11.9568865f,-11.9625857f,-11.9713544f,-11.9823138f,-11.9956125f,-12.0122382f,
     -12.0807425f,-12.1585123f,-12.2451904f,-12.3409084f,-12.4401692f,-12.5293932f,-12.5591495f,-12.4400040f,
     -12.2379590f,-11.9841686f,-11.6927329f,-11.3719630f,-11.0273301f,-10.6626784f,-10.2808304f,-9.8839262f,
     -9.4736291f,-9.0512561f,-8.6178660f,-8.1743197f,-7.7213236f,-7.2595730f,-6.7895358f,-6.3115163f,
     -5.8258725f,-5.3330859f,-4.8332743f,-4.3266071f,-3.8130813f,-3.2929347f,-2.7664923f,-2.2333648f,
     -2.1922682f,-2.7687851f,-3.3394267f,-3.9038855f,-4.4619873f,-5.0135097f,-5.5581762f,-6.0956477f,
     -6.6255112f,-7.1472660f,-7.6603044f,-8.1638862f,-8.6571044f,-9.1388377f,-9.6076833f,-10.0618599f,
     -10.4990616f,-10.9162303f,-11.3091791f,-11.6719229f,-11.9953476f,-12.2640132f,-12.4438249f,-12.4594159f,
     -12.4009780f,-12.3181182f,-12.2310818f,-12.1481859f,-12.0718456f,-12.0037104f,-11.9871077f,-11.9738010f,
     -11.9628152f,-11.9540303f,-11.9483176f,-11.9456499f,-11.9447969f},
    {25.9199324f,25.8949725f,25.8199933f,25.6937769f,25.5163165f,25.2884941f,25.0101911f,24.6804805f,
     23.4328513f,22.1779101f,20.9161861f,19.6477421f,18.3782223f,17.1286502f,15.9605138f,14.9575071f,
     14.0433586f,13.1839831f,12.3639276f,11.5740705f,10.8085972f,10.0634378f,9.3355630f,8.6231860f,
     7.9242148f,7.2380869f,6.5632248f,5.9015969f,5.2666112f,4.6808970f,4.1755036f,3.7364972f,
     3.3557376f,3.0407181f,2.7858569f,2.5633777f,2.3860284f,2.2362845f,2.1418190f,2.0889976f,
     2.0696360f,2.0991297f,2.1499613f,2.2486453f,2.3883534f,2.5787671f,2.8120051f,3.0935897f,
     3.4256058f,3.8349499f,4.3022434f,4.8530784f,5.4583612f,6.0953015f,6.7541271f,7.4312641f,
     8.1261993f,8.8413210f,9.5810210f,10.3503751f,11.1570669f,12.0153987f,12.9570479f,14.0511313f,
     15.2080450f,16.3730821f,17.5297729f,18.6764226f,19.8146933f,20.9444113f,21.2426878f,21.4943351f,
     21.7003299f,21.8608082f,21.9748752f,22.0425560f,22.0650876f},
    {-10.7878487f,-10.7871407f,-10.7865692f,-10.7877342f,-10.7904945f,-10.7948678f,-10.8003291f,-10.8066657f,
     -10.8327922f,-10.8566050f,-10.8752095f,-10.8857184f,-10.8812574f,-10.8528553f,-10.7786346f,-10.6128334f,
     -10.3952113f,-10.1438854f,-9.8664686f,-9.5683957f,-9.2534173f,-8.9241902f,-8.5826775f,-8.2304272f,
     -7.8688866f,-7.4988982f,-7.1210875f,-6.7361192f,-6.3442785f,-5.9459813f,-5.5416150f,-5.1315155f,
     -4.7158893f,-4.2948569f,-3.8686269f,-3.4376501f,-3.0017976f,-2.5609720f,-2.1152114f,-1.6646546f,
     -1.5523359f,-2.0333151f,-2.5105394f,-2.9838195f,-3.4528430f,-3.9174016f,-4.3773057f,-4.8323230f,
     -5.2821705f,-5.7265053f,-6.1649111f,-6.5968813f,-7.0217953f,-7.4388867f,-7.8471973f,-8.2455121f,
     -8.6322612f,-9.0053673f,-9.3622335f,-9.6999781f,-10.0127185f,-10.2898033f,-10.5097853f,-10.6339477f,
     -10.7044001f,-10.7456077f,-10.7675148f,-10.7744659f,-10.7728003f,-10.7646586f,-10.7628619f,-10.7617174f,
     -10.7601014f,-10.7593465f,-10.7608054f,-10.7629181f,-10.7647256f},
    {20.8793076f,20.8593077f,20.7990113f,20.6975699f,20.5551455f,20.3723453f,20.1491131f,19.8849085f,
     18.8873376f,17.8874662f,16.8873480f,15.8941014f,14.9210446f,13.9831849f,13.1066372f,12.3367163f,
     11.6259514f,10.9521136f,10.3048867f,9.6781709f,9.0679989f,8.4719091f,7.8878479f,7.3140049f,
     6.7501361f,6.1958095f,5.6489606f,5.1091561f,4.5758461f,4.0481411f,3.5450287f,3.0917893f,
     2.6872806f,2.3385240f,2.0737775f,1.8759735f,1.7267865f,1.6209046f,1.5497459f,1.5143606f,
     1.5212791f,1.5671934f,1.6497540f,1.7722145f,1.9269148f,2.1257235f,2.3696779f,2.6584155f,
     2.9919095f,3.3732886f,3.8048786f,4.2754106f,4.7737529f,5.2969587f,5.8355701f,6.3868261f,
     6.9520082f,7.5326838f,8.1303249f,8.7485576f,9.3931120f,10.0740919f,10.8115092f,11.6516520f,
     12.5465713f,13.4689860f,14.4025895f,15.3364780f,16.2681904f,17.1961405f,17.4416501f,17.6488894f,
     17.8186394f,17.9509905f,18.0450382f,18.1008304f,18.1194578f},
    {-3.0523566f,-3.0503082f,-3.0445630f,-3.0349084f,-3.0213566f,-3.0061947f,-2.9884243f,-2.9696779f,
     -2.9061373f,-2.8492225f,-2.7935791f,-2.7380112f,-2.6813033f,-2.6219723f,-2.5583188f,-2.4874984f,
     -2.4133892f,-2.3353328f,-2.2548548f,-2.1726784f,-2.0882471f,-2.0019505f,-1.9146351f,-1.8261853f,
     -1.7363339f,-1.6452112f,-1.5533304f,-1.4607386f,-1.3671923f,-1.2727060f,-1.1774846f,-1.0818469f,
     -0.9855286f,-0.8886031f,-0.7911792f,-0.6933325f,-0.5952358f,-0.4968854f,-0.3984092f,-0.3000810f,
     -0.2422906f,-0.3455248f,-0.4488836f,-0.5523825f,-0.6556608f,-0.7587404f,-0.8615732f,-0.9638182f,
     -1.0657951f,-1.1673870f,-1.2683806f,-1.3685372f,-1.4679926f,-1.5669133f,-1.6651246f,-1.7621141f,
     -1.8576823f,-1.9521086f,-2.0454657f,-2.1365201f,-2.2248468f,-2.3109870f,-2.3917810f,-2.4663967f,
     -2.5359173f,-2.6025900f,-2.6679311f,-2.7330428f,-2.8001532f,-2.8748299f,-2.8974690f,-2.9175561f,
     -2.9356588f,-2.9506571f,-2.9616077f,-2.9682003f,-2.9702742f},
    {4.2998436f,4.2957768f,4.2832978f,4.2623386f,4.2330328f,4.1953783f,4.1493672f,4.0950856f,
     3.8923334f,3.6939184f,3.5016776f,3.3173132f,3.1408573f,2.9744796f,2.8205629f,2.6791072f,
     2.5450637f,2.4161637f,2.2904634f,2.1672387f,2.0464112f,1.9277008f,1.8105525f,1.6947201f,
     1.5804009f,1.4673394f,1.3555492f,1.2454488f,1.1368045f,1.0303679f,0.9259438f,0.8243525f,
     0.7264049f,0.6330879f,0.5441641f,0.4616497f,0.3862907f,0.3188715f,0.2599933f,0.2382116f,
     0.2660439f,0.3035748f,0.3505847f,0.4070720f,0.4717043f,0.5438530f,0.6223531f,0.7074637f,
     0.7981915f,0.8936330f,0.9932687f,1.0965563f,1.2026178f,1.3114721f,1.4226798f,1.5365771f,
     1.6529386f,1.7718140f,1.8936776f,2.0184568f,2.1472663f,2.2807998f,2.4213126f,2.5738071f,
     2.7384091f,2.9133038f,3.0963360f,3.2866220f,3.4825234f,3.6816070f,3.7345870f,3.7793355f,
     3.8160195f,3.8446947f,3.8650315f,3.8770754f,3.8811587f},
};
inline double positive(double x){return std::max(0.,x);}
inline double gate(double lo,double hi,double x){return season::detail::ease(lo,hi,x);}
#if defined(__AVX2__) && !defined(PERI_BIOME_SCALAR)
inline F positive(F x){return hi(x,0.f);}
inline F gate(double a,double b,F x){return smooth(float(a),float(b),x);}
#endif
template<class T,class Sample>
inline Suitability<T> response(T seaC,T rain,T wet,T metres,Sample read){
    const T ins=read(0),lowDry=read(1),highDry=read(2),lowWet=read(3),highWet=read(4);
    const T lowSea=read(5),highSea=read(6);
    const T annualC = seaC - 0.00553 * positive(metres) + 2.7 * (rain - 0.5);
    const T winterC = annualC + lowDry + (lowWet - lowDry) * wet;
    const T summerC = annualC + highDry + (highWet - highDry) * wet;
    const T coldSeaC = seaC + lowSea;
    const T warmSeaC = seaC + highSea;
    // Supply and evaporative demand in mm/day use the thermal law of season.hpp.
    // This is an annual potential index. It does not integrate a second snowpack.
    const T supply = 0.035 + 6.6 * wet * wet;
    const T thaw = 0.25 * gate(-6,13,winterC) + 0.5 * gate(-6,13,annualC) + 0.25 * gate(-6,13,summerC);
    const T demand = (0.16 + 4.1 * ins) * thaw;
    const T balance = supply / (0.25 + demand);
    const T arid = gate(0.7,0.12,balance) * gate(0.05,0.65,thaw);
    const T humid = gate(0.29,1.14,balance);
    const T growing = gate(3,14,summerC) * gate(-10,1,annualC);
    // Broad, overlapping niche scores. Neither footprints nor visibility cutoffs.
    // Combine with local sediment, coastal bathymetry, gradient and runoff.
    const T dunes = arid * gate(-3,12,summerC);
    const T snow = gate(6,-6,annualC) * gate(0.02,0.48,supply);
    const T ice = gate(-1,-5,coldSeaC);
    const T glacial = gate(13,-1,annualC) * gate(5,-6,winterC) * gate(0.04,0.61,supply);
    const T fjords = glacial * gate(16,3,seaC);
    const T lakes = gate(-9,2,annualC) * gate(20,8,annualC) * gate(0.22,0.93,balance) * gate(0.6,3,summerC);
    const T tropical = gate(14,22,coldSeaC) * gate(15,23,winterC);
    const T birch = growing * gate(8,-2,winterC) * gate(23,12,annualC) * gate(0.15,0.9,balance);
    const T grass = growing * gate(0.09,0.68,balance) * (1 - 0.5 * gate(1.3,3,balance));
    const T marsh = growing * gate(0.87,2,balance);
    return {annualC,winterC,summerC,coldSeaC,warmSeaC,rain,wet,supply,demand,
            arid,humid,growing,dunes,snow,ice,glacial,fjords,lakes,
            tropical,birch,grass,marsh};
}
} // namespace detail
// Cacheable site and unmodified metres relative to mean water.
inline Suitability<double> suitability(season::Site s,double metres){
    const double lat=season::detail::clip(s.latitudeSin,-1.,1.);
    const double k=season::detail::indexOf(lat)+38.;
    const int i=std::min(75,int(k));
    return detail::response(season::detail::meanC(lat),s.rain,s.wet,metres,[&](int row){
        auto a=detail::orbit[row];
        return season::detail::lerp(a[i],a[i+1],k-i);
    });
}
inline Suitability<double> suitability(double nx,double ny,double nz,double metres){
    return suitability(season::site(nx,ny,nz),metres);
}
#if defined(__AVX2__) && !defined(PERI_BIOME_SCALAR)
inline Suitability<F> suitability(V n,F metres){
    const season::detail::Coordinates c(n);
    const season::detail::Planet s(n);
    return detail::response(season::detail::annual(c.lat),s.rain,s.wet,metres,[&](int row){
        const auto* p=detail::orbit[row];
        return mix(season::detail::readFloat(p,c.k),season::detail::readFloat(p+1,c.k),c.h);
    });
}
#endif
} // namespace peri::biome
