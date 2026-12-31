#pragma once
#include <cstdint>
#include <vector>

// The only shared ABI between construction, daily life and drawing.
// Right-handed engineering metres. +Y is local vertical. All velocities m/s.
// Local clocks are shared simulation seconds. Values are not geographic coordinates.
namespace peri::civic {
using Key=std::uint32_t;
struct Point {float x=0,y=0,z=0;};
enum Mode:Key {Walk=1,Motor=2,Rail=4,Air=8,Sea=16,Space=32};
enum class Use:Key {Home,Office,Shop,School,Clinic,Garden,Terminal,Warehouse,Factory,Quay,Refinery,Farm,Mine,Power,Lab,Hotel};
enum class Role:Key {Junction,Door,Platform,Depot,Pad,Pier,Gate,Seat,Machine};
enum class Kind:Key {Person,Van,Freight,Bus,Tram,Launch,Tug,Ferry,Hauler,Shuttle};
enum class Action:Key {Travel,Wait,Talk,Board,Sit,Carry,Inspect,Direct,Crane,Repair};
struct Stop {
    Point p;
    Role role=Role::Junction;
    Key modes=Walk,district=0;
};
struct Lane {
    Key from=0,to=0;             // stop indices, directed
    Key modes=Walk;
    float width=2,speedLimit=1.5f;
};
struct Area {
    Point centre;               // at ground level, not building centroid
    Use use=Use::Home;
    Key door=0,district=0;      // primary stop index, district id
    float width=0,depth=0,height=0,floorArea=0;
};
struct Graph {
    std::vector<Stop> stops;
    std::vector<Lane> lanes;
    std::vector<Area> areas;
};
struct Actor {
    Point p,forward{0,0,1},up{0,1,0}; // sole contact, axle midpoint at street level, or hull centre
    Key id=0;
    Kind kind=Kind::Person;
    Action action=Action::Travel;
    Key variant=0;                // stable livery, crew trade and colour
    float speed=0,gait=0,phase=0; // gait = left-foot cycles in [0,1), action progress in [0,1]
};
const Graph& graph(unsigned city); // static. Supplied by construction.
void sample(unsigned city,double t,Point eye,void* context,void (*emit)(void*,const Actor&)); // runtime
} // namespace peri::civic
