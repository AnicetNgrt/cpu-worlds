#pragma once
// Built places on Pelagos: origin and built radius in metres. The shore rule (PERI_LAKE_SHORE) leaves them, 3 km more and one map cell as they were.
// Add a new place on old ground here; the server part needs the same list.
namespace peri::geo::basin {
constexpr double shorePlaces[][4]={
    {-9763093,-464732,2161930,30265}, // ark
    {-8055215,231545,5934287,4681}, // pass-signs
    {-7992798,302833,6014926,2991}, // shipstreet
    {-7992284,303256,6015588,4337}, // hamlet
    {-7986106,296369,6024130,10793}, // gorge
    {-7932942,244633,6096265,30265}, // harbour-ship
    {-7767589,6011267,-1919659,3825}, // pass-town
    {-7230829,6097465,-3269846,3107}, // pelagos-14161-2-t20b
    {-4167496,650388,9075508,3376}, // pelagos-16158-2-t20i
    {347304,4588681,-8887027,3979}, // garden-town
    {5080399,8274039,-2426045,3256}, // harbour-signs
    {5617736,6085881,-5617736,30265}, // ocean-capital
    {-7993214,304863,6014269,4000}, // aqueduct
    {-7995659,292827,6011617,4000}, // dam
    {-7992043,303040,6015918,4000}, // stair
    {-7992263,302090,6015673,3000}, // monostreet
    {-3629533,-8038994,-4728311,3070}, // pelagos-15466-2-m12
};
}
