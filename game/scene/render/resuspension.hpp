#pragma once
// Freshwater wave work at the bed. The bore solution and this solution use
// the same representative height, period and local hydraulic floor.
namespace stillWater {
struct Suspension {
    F shear=0,threshold=0,moved=0,load=0,speed=0,settling=0;
    // x = omega^2 h/g. Under q tanh q=x, linear theory gives the square
    // horizontal bed velocity (g H^2/4h) x/sinh^2(q). Approximate the
    // transfer itself. Subtracting x^2 from q^2 loses the deep-water tail.
    static F speedFactor(F k0h){
        F x=lo(12.f,k0h);
        F a=.0833333333f+x*(-.00421337095f+x*(.00671355372f+x*(.00128233482f+x*.0000838048864f)));
        F b=1.f+x*(-.292816971f+x*(.101906855f-x*.0040207579f));
        F u=b/(b+x*a);
        return sq(sq(sq(u)))*smooth(12.f,10.f,x);
    }
    static F absorbed(F t){
        F x=lo(80.f,t)*.0625f;
        F a=x*(1.f+.5f*x),b=1.f/(1.f+a);
        F u=sq(b),v=sq(u),w=sq(v);
        return sat(a*b*(1.f+b)*(1.f+u)*(1.f+v)*(1.f+w));
    }
    void resolve(F significant,F period,F depth,F deposit,F abrasion){
        if(!any(period>0.f))return;
        significant=mask(significant,period>0.f);
        period=hi(.01f,period);
        constexpr float gravity=9.80665f,dense=1.65f,relative=dense*gravity,nu=.000001f;
        F omega=6.283185307f/period;
        F h=hi(.00001f,depth);
        // Truncate the Rayleigh distribution at the depth-limited
        // height. The expected square of the minimum follows from
        // the integral of the exponential survival function.
        F square=.5f*sq(significant);
        F cap=sq(lakeBreak::breaker*h);
        F motion=square*(absorbed(cap/hi(1.e-10f,square)));
        F u2=.25f*gravity*(motion/h)*speedFactor(h*(omega*omega/gravity));
        speed=sqrtF(u2);
        // Wave-driven friction. Roughness is controlled by the armoured
        // fraction, while the lift threshold belongs to the available fines.
        F rough=.00044f+.0037f*sq(abrasion)+.00063f*(1.f-deposit);
        F excursion=speed*(1.f/omega);
        F drag=lo(.30f,.237f*sqrtF(rough/(excursion+.00001f)));
        shear=.5f*drag*u2;
        F D=.000028f+.000054f*sq(1.f-deposit)+.000031f*abrasion;
        F scale=25292.f*D;
        F critical=.3f/(1.f+1.2f*scale)+.055f*(absorbed(.02f*scale));
        threshold=critical*(relative*D);
        F excess=hi(0.f,shear-threshold);
        F mobilized=excess/(excess+2.f*threshold);
        // Ferguson–Church with C1=18 and C2=1 for irregular natural grains.
        settling=relative*sq(D)/(18.f*nu+sqrtF((.75f*relative)*cube(D)));
        F mixSpeed=.4f*sqrtF(shear);
        moved=mobilized*mixSpeed/(mixSpeed+settling);
        // A finite local inventory caps the re-entrained contribution.
        // Existing gauge supply enters separately in mass per volume.
        load=(8.f+57.f*sq(deposit))*moved;
    }
};
}
