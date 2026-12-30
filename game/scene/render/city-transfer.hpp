#pragma once
#include "city-incline.hpp"
#include "habitat-footfall.hpp"

namespace peri::metropolis::conurbation {
// A counterweighted car has one relief position. Three different people
// rotate through it. One arrives, one is ready to board and one is on
// shift across the gap. Two operators stay aboard at the driving desks.
// The clock needs no population history, even on a newly started worker.
struct Rotation {
    struct Step {
        double x,z,facing;
    };
    struct Rider {
        unsigned key;
        Pt p;
        double yaw,speed,cycle;
        Gesture gesture;
    };
    const Incline& guide;
    const Incline::Ride& ride;
    int side;
    static constexpr double position=.346;
    static double blend(double a,double b,double u){return a+(b-a)*u;}
    static Step sample(Step a,Step b,double u){
        u=ease01(u);
        return {blend(a.x,b.x,u),blend(a.z,b.z,u),blend(a.facing,b.facing,u)};
    }
    // A turn is two or four shuffling steps, rather than a discontinuity
    // in the direction of a planted body. The last double support is the
    // first double support of the next segment. Feet remain in the same
    // coordinates when the room starts to move.
    Rider passenger(int age)const{
        int departure=(ride.leg-age+6)%6;
        int end=departure&1?side:-side;
        unsigned key=architecture::choice(guide.lot.seed,985+side*7+departure%3);
        double h=guide.hold+guide.trip,t=ride.time+age*h;
        double wait=2.*h;
        Step a{0,position,1},b=a;
        int strides=1;
        double dt=1.,u=0.;
        auto move=[&](double start,double length,Step goal,int count){
            if(t<start)return;
            a=b;b=goal;
            u=fraction((t-start)/length);
            dt=length;strides=count;
        };
        // Alight first. The replacement waits to the right of the
        // portal until the entire passage and the turning circle clear.
        move(1.31,2.52,{0.,2.129,1},3);
        move(3.92,.98,{0.,2.129,2},1);
        move(4.99,2.11,{-1.435,2.129,2},2);
        // Read the maintenance terminal, walk behind the island and
        // take up the waiting position in time for the return service.
        move(h-.69,.94,{-1.435,2.129,1},1);
        move(h+.31,1.32,{-1.435,2.968,1},2);
        move(h+1.69,.99,{-1.435,2.968,0},1);
        move(h+2.74,3.54,{1.435,2.968,0},4);
        move(h+6.36,.98,{1.435,2.968,-1},1);
        move(h+7.41,1.32,{1.435,2.129,-1},2);
        move(h+8.81,.98,{1.435,2.129,-2},1);
        move(wait+6.12,2.03,{0.,2.129,-2},2);
        move(wait+8.21,.93,{0.,2.129,-1},1);
        move(wait+9.21,2.33,{0.,position,-1},3);
        move(wait+11.64,1.93,{0.,position,1},2);
        // The maintenance terminal faces the doors from the closed
        // end of this island. Mirror the whole transfer, including
        // stance, turns and the footfalls sampled below.
        if(end<0){
            for(auto* q:{&a,&b}){
                q->x=-q->x;q->facing=2.-q->facing;
            }
        }
        const auto f=sample(a,b,u);
        const double turn=-side*.25*plan::tau;
        const double yaw=turn*f.facing;
        const auto basis=yard::Axes{}.yaw(yaw);
        const auto across=basis.y.cp(basis.x);
        double cycle=u*strides;
        double speed=6.*u*(1.-u)/dt*std::hypot(std::hypot(b.x-a.x,b.z-a.z),.27*turn*(b.facing-a.facing));
        Pt origin=age==2?guide.floor(ride.s,side):guide.terminal(end,side);
        Rider out{key,origin+Pt{f.x,0.,side*f.z},yaw,speed,count(cycle),{}};
        if(speed<.000001){
            if(t>7.12&&t<h-.7)out.gesture.looking=float(.18*std::sin((t-7.12)*1.47));
            return out;
        }
        // Capture each sole in station space at its contact event.
        // On the return stroke only the raised foot changes address.
        double scale=(1.552+.370*((seed(key,81)%201)/200.))/1.810;
        for(int k=0;k<2;k++){
            double local=count(cycle+.5*k);
            auto plant=[&](double phase){
                double at=fraction((phase-local)/(strides-.5));
                auto q=sample(a,b,at);
                auto facing=yard::Axes{}.yaw(q.facing*turn);
                auto right=facing.y.cp(facing.x);
                Pt delta{q.x-f.x,0.,side*(q.z-f.z)};
                delta=delta+right*((2*k-1)*.107*scale);
                return Pt{delta.dp(across),delta.dp(basis.x),q.facing*turn-yaw};
            };
            Pt shoe=plant(cycle);
            if(local>.6)shoe=metropolis::blend(shoe,plant(cycle+1.),ease01((local-.6)/.4));
            out.gesture.contact[k]={float(shoe.x),float(shoe.y),float(shoe.z)};
        }
        out.gesture.planted=true;
        return out;
    }
};
}
