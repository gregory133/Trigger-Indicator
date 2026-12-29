#pragma once

#include <unordered_map>
#include <Geode/Geode.hpp>
#include <string>

using namespace std;

namespace constants {

    inline const unordered_map<string, int> OBJ_IDS_DICT = {
        {"move", 901},
        {"spawn", 1268}
    };

    enum LinkType{
        move
    };

    inline const unordered_map<LinkType, cocos2d::ccColor4F> LINKTYPE_TO_COLOR_DICT = {
        {move, {1.f, 0.f, 1.f, 1.f}}
    };
    
}