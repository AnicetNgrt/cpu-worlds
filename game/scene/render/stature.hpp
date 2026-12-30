#pragma once
// The mature crown occupies ground in proportion to its cross section.
// Convert the site's water and timber into an individual width multiplier
// before deciding whether this seed survives competition for that space.
// This is an age distribution within one live stand, independent of view.
namespace timber {
template<class T> struct Habit {
    T width,intercept,leader,stout;
    T height(T age)const{return intercept+leader*age;}
    T survival()const{return T(1)/(width*width);}
};
template<class T> inline Habit<T> habit(T soil,T dry,T mature,T alpine,T wild){
    T reach=mature*soil*soil*(T(1)-T(.50)*alpine)*(T(1)-T(.75)*dry);
    return {T(1)+wild*(T(.482)*reach+T(.163)*dry),
            T(1)+wild*(T(-.086)-T(.163)*dry-T(.079)*alpine+T(.059)*reach),
            wild*(T(.11)+T(.541)*reach),
            T(1)+wild*(T(.173)*dry+T(.123)*reach+T(.051)*alpine)};
}
}
