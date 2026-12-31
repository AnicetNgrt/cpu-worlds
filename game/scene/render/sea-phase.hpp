#pragma once
#include "swell.hpp"
#include "capillary-sea.hpp"
#include "sea-sheet.hpp"
// Each phase is a plane wave intersecting the sphere. The tangential
// normal projection is continuous at the poles and across every meridian.
// Frequency in cycles per second from omega² = 9.80665 k + .000074 k³.
// RMS surface displacement .075 m. RMS resolved slope .066. The unresolved
// capillary band contributes the remaining facet variance in ocean.hpp.
namespace peri::geo {
struct SeaMode {Vec axis;float frequency,slope,height;double rate,seed;};
inline constexpr SeaMode seaModes[]={
    {{0.82749852f,-0.11934259f,0.54863791f},0.030030030f,0.0140f,0.074198034f,0.216495237,0.754710},
    {{0.65627161f,-0.73755434f,0.15912627f},0.050735667f,0.0160f,0.050191103f,0.281402051,0.675040},
    {{0.73774518f,-0.52760200f,0.42115103f},0.075757576f,0.0180f,0.037815214f,0.343861703,0.429750},
    {{0.83350715f,-0.31239337f,0.45571505f},0.111982083f,0.0210f,0.029846326f,0.418066612,0.018840},
    {{0.73337514f,0.25194778f,0.63141366f},0.181488203f,0.0260f,0.022800537f,0.532226794,0.442310},
    {{0.32100100f,-0.88126345f,0.34689060f},0.239234450f,0.0230f,0.015301156f,0.611062968,0.700160},
    {{0.75100250f,-0.61293098f,0.24558269f},0.374531835f,0.0220f,0.009348761f,0.764581608,0.792390},
    {{0.95041088f,-0.13920277f,0.27810383f},0.534759358f,0.0240f,0.007142874f,0.913625260,0.719000},
    {{0.76885548f,0.35129092f,0.53428076f},0.757575758f,0.0310f,0.006512620f,1.087478203,0.479990},
    {{0.29275512f,-0.94828979f,-0.12264139f},1.122334456f,0.0210f,0.002977948f,1.323771479,0.075360},
    {{0.82456126f,-0.44832064f,0.34511931f},1.602564103f,0.0270f,0.002681442f,1.582137332,0.505110},
    {{0.55762737f,0.71249972f,0.42590593f},2.386634845f,0.0240f,0.001600462f,1.931663820,0.769240},
    {{0.58999211f,-0.78485496f,0.18950462f},3.717472119f,0.0180f,0.000770628f,2.413717246,0.867750},
    {{0.83902268f,0.04287630f,0.54240443f},5.235602094f,0.0250f,0.000759965f,2.870249975,0.800640},
    {{0.70339529f,-0.47715085f,0.52684166f},8.130081301f,0.0220f,0.000430673f,3.597096354,0.567910},
    {{-0.19854990f,-0.92514140f,-0.32356038f},11.904761905f,0.0190f,0.000254011f,4.400584251,0.169560},
    {{0.83386453f,0.23961423f,0.49724739f},16.129032258f,0.0180f,0.000177617f,5.208140408,0.605590},
    {{0.54702566f,-0.82827921f,0.12131149f},21.739130435f,0.0110f,0.000080532f,6.221474288,0.876000},
    {{0.75942823f,-0.60932591f,0.22801471f},27.027027027f,0.0130f,0.000076554f,7.166755949,0.980790},
    {{0.63367183f,0.54680192f,0.54723639f},32.258064516f,0.0100f,0.000049338f,8.121261832,0.919960},
};
constexpr int seaCount=int(sizeof(seaModes)/sizeof(seaModes[0]));
struct SeaPhase {
    CapillarySea capillary;
    seasheet::View sheet;      // the wind sea of the open water
    double epoch=0;
    float phaseY[3]{},phaseX[3]{};
    // Keep wave clocks in ocean seconds until the final contraction.
    // The local ship clock can be large enough for a float phase to
    // stall for several frames and then jump at the next representable
    // tick. All cameras and VM cuts evaluate these same quadratures.
    static constexpr double frequency[3]={.9614,1.9231,3.9114};
    swellfield::Spectrum weather;
    float crest[seaCount]{};
    struct Current {Vec origin;uint32_t salt;};
    Current flow[4]{};
    void prepare(double x,double y,double z,double clock,bool offshoreOnly=false){
        epoch=clock;
        for(int i=0;i<3;i++){
            double a=clock*frequency[i];
            phaseY[i]=float(std::sin(a));phaseX[i]=float(std::cos(a));
        }
        double r=1.e7/std::sqrt(x*x+y*y+z*z);
        weather.prepare(x,y,z,r,clock,!offshoreOnly);
        if(!offshoreOnly&&(shortWater()&1))capillary.prepare(x,y,z,r,clock);
        if(!offshoreOnly&&weather.active)sheet.prepare(x,y,z,r,clock);
        for(int i=0;i<(offshoreOnly?6:seaCount);i++){
            const auto& m=seaModes[i];
            double spatial=(x*m.axis.x+y*m.axis.y+z*m.axis.z)*r*m.frequency;
            double f=spatial-m.rate*clock+m.seed;
            crest[i]=float(f-std::floor(f));
        }
    }
};
}
