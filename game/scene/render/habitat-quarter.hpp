#pragma once

// A waterfront block has two different scales of ownership. Neighbours
// share aggregate and salt protection, while the actual span, daylight
// requirement and tenant determine the openings and the room above.
struct Quarter {
    enum Type : unsigned char { inlet, court, vessel, loggia, sawtooth, corner, initial };
    int bearing, returnWall, cap, sash;
    static Quarter palette(const Demand& land,unsigned service,int district,
                           bool spray,double local){
        // The lee masonry is replaceable one bay at a time. Sun-facing
        // tiled reveals cool the timber and the wet side has a metal sill.
        const bool trade=service==repair||service==dispatch;
        const double bed=.48*land.accent(565)+.27*land.unit(2268)+.25*local;
        const double glaze=.49*land.accent(571)+.36*local+.15*land.capital;
        int pier=trade?(bed<.37?basalt:bed<.58?iron:tiles):
                 bed<.279?basalt:bed<.366&&!spray?brick:bed<.628?limestone:
                 bed<.723?tiles:enameled;
        int wall=service==medicine?tiles:trade?(glaze<.5?gunmetal:enameled):
                 spray?(glaze<.48?patina:enameled):
                 glaze<.323?patina:glaze<.493?enameled:
                 glaze<.703?limestone:district==1?brick:tiles;
        if(wall==pier)wall=pier==enameled?tiles:enameled;
        int cap=spray||trade?(glaze<.61?patina:bronze):
                service==domestic||service==cafe?heartwood:
                glaze<.29?bronze:glaze<.58?heartwood:patina;
        if(cap==wall)cap=bronze;
        return {pier,wall,cap,bed>.52?gunmetal:bronze};
    }
    static Type loft(const Demand& land,const BlockClimate& weather,
                     unsigned trade,unsigned key,double span,double depth,
                     bool salt,bool stair,bool end,Type previous){
        // Wide stores get a high northlight over their workbench. A
        // small home or clinic needs cross-light. Exposed ends collect
        // an angular bay looking down the return street. Sample within
        // the set of feasible sections using the permanent civic address.
        double privateUse=double(trade==domestic||trade==medicine);
        double work=double(trade==repair||trade==dispatch||trade==survey);
        double publicUse=double(trade==station||trade==marketHall);
        double rain=weather.open, sun=weather.sun;
        double broad=Demand::sat((span-4.1)*.211);
        double deep=Demand::sat((depth-2.85)*.37);
        double room=(!stair&&depth>=3.37&&span>3.74)?1.:0.;
        double choices[]={
            .19+.63*(weather.method==BlockClimate::coast)+.34*salt+.21*rain,
            .13+.62*(weather.method==BlockClimate::court)+.31*land.residents+.23*deep,
            .09+.39*(weather.method==BlockClimate::clay)+.22*privateUse,
            room*(.49+1.07*privateUse+.89*sun+.61*deep+.41*(trade==cafe)),
            (.35+.65*broad)*(.41+2.8*work+.7*publicUse+.37*sun),
            .41+.66*end+.81*stair+.51*salt+.47*(trade==cafe)
        };
        // At an expansion joint the paired landing can span both rooms,
        // but two identical bay sections never meet at the common jamb.
        double total=0.;
        for(int i=0;i<6;++i){
            if(i==int(previous))choices[i]=0.;
            total+=choices[i];
        }
        double t=land.unit(key+33896)*total;
        for(int i=0;i<6;++i)if((t-=choices[i])<0.)return Type(i);
        return corner;
    }
};
