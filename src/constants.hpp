#pragma once

#include <unordered_map>
#include <string>

using namespace std;

namespace constants {

    inline const unordered_map<string, int> OBJ_IDS_DICT = {
        {"move", 901},
        {"spawn", 1268}
    };
    
}