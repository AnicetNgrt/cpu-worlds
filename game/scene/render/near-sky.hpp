// One set of simulated cloud volumes for every distance and lens.
// Fine shapes drift with the local wind. Cover follows the live atmospheric columns.
namespace nearsky {
bool there();
// The share of a star's light that gets through the clouds above a place.
F shade(V eye,V pos,F height,V sun,double time,F extent=0,float halfAngle=0,unsigned revision=0);
// Rain at a place and height, in mm of water an hour. n: upward.
F falls(V n,F height,double time);
// What the clouds along a ray send to the eye before each of some distances, in shares of the light that falls on them:
// straight light, light turned a few times, light turned many times, light of the sky; then what they let through, and
// the distance weighted by what they took.
constexpr int fields=6;
// begin excludes a near interval (e.g. the inside of a hull). All distances,
// including the returned moment and the integration grid, are still from the eye.
void look(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,F begin=F(0));
}
