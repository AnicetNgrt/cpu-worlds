#pragma once
// Only for checking left and right (sea.py, SEA_HAND=1): the reference board of a2716aafb23dbe1df, unchanged. Never placed in the game.
#include "hand-board.hpp"
namespace civcity::my {
inline Make maker(const std::string& name){
    if(name=="handboard")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<HandBoard>(s);};
    return nullptr;
}
}
