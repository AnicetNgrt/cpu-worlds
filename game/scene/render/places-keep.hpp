#pragma once
// Written by keep2.py; do not edit by hand. Origin and built radius in metres.
// Points lie at their REAL height. Scale each to radius 1e7 before comparing it with datum points.
namespace peri::erosion {
constexpr double PLACE[][4]={
    {-9763093,-464732,2161930,6000}, // tonight/cand-2-kit/places/ark/place.txt
    {-8055215,231545,5934287,4681}, // tonight/plan/pass-signs/place.txt
    {-8050555,231460,5930851,500}, // menu place pass-city
    {-7992798,302833,6014926,2991}, // tonight/step-1215-full/places/shipstreet/place.txt
    {-7992264,302090,6015673,1500}, // monostreet
    {-7995659,292827,6011618,4000}, // work-dam
    {-7992284,303256,6015588,4337}, // tonight/styles/hamlet/place.txt
    {-7987687,303118,6012069,500}, // menu place hamlet
    {-7993215,304863,6014269,2500}, // tonight/styles/roads-13/aqueduct-ash19 (work-aqueduct)
    {-7992043,303041,6015918,2500}, // tonight/styles/roads-13/stair-ash13 (work-stair)
    {-7990579,304878,6017771,2500}, // tonight/styles/roads-13/bridge-ash20 (work-bridge)
    {-7986106,296369,6024130,10793}, // tonight/base/places/gorge/place.txt
    {-7984100,310579,6026072,1500}, // 900 m long, hangs about 1.6 km over the ground (30 km was a hidden mark in its file): fleet/pilgrimstep/places/pilgrim-ship/place.txt
    {-7932942,244633,6096265,500}, // flies 100 km away, only its origin lies here: tonight/cand-2-kit/places/harbour-ship/place.txt
    {-7767589,6011267,-1919659,3825}, // tonight/stage-3/places/pass-town/place.txt
    {-7762890,6007999,-1918721,500}, // menu place pass-town
    {-7763789,6012888,-1929929,1500}, // 1,360 m long, hangs about 1 km over the ground (30 km was a hidden mark in its file): fleet/freightstep/places/freight-giant (step 11)
    {-7457403,-829729,6613524,500}, // menu place lagoon
    {-7230829,6097465,-3269846,3107}, // towns/ready/pelagos-14161-2-t20b/place.txt
    {-5663713,8235476,-505126,2930}, // joins/step-8/la1/pelagos-la1-2-q16/place.txt
    {-4167496,650388,9075508,3376}, // towns/ready/pelagos-16158-2-t20i/place.txt
    {-3629533,-8038994,-4728311,3070}, // joins/step-5/folder/on/places/town-15466/place.txt
    {-1382943,-6137727,7782779,4013}, // joins/step-7/pack/on/places/town-15575/place.txt
    {-574390,3610310,-9309981,500}, // menu place hot-quay
    {347091,4586043,-8881877,3979}, // menu place garden-town
    {347304,4588681,-8887027,3979}, // tonight/stage-3/places/garden-town/place.txt
    {4241448,-5302493,7341706,1000}, // carved town (a1e7)
    {4348590,8813037,-1860147,500}, // menu place warm-beach
    {5077502,8269226,-2424640,500}, // menu place harbour
    {-6602717,7333177,-1668728,500}, // traffic-7 harbour-cold
    {5367832,2953997,7913039,500}, // traffic-7 harbour-tropic
    {5080399,8274039,-2426045,3256}, // tonight/plan/harbour-signs/place.txt
    {5617736,6085881,-5617736,30265}, // tonight/cand-2-kit/places/ocean-capital/place.txt
    {9216988,923548,-3772824,500}, // menu place river-plain
    {9514167,-1284277,-2805577,500}, // menu place steep-shore
};
}
