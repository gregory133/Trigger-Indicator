#pragma once

#include <unordered_map>
#include <unordered_set>
#include <Geode/Geode.hpp>
#include <string>

using namespace std;
using namespace geode::prelude;

namespace constants {

    // inline const unordered_map<std::string, int> OBJ_IDS_DICT = {
    //     {"move", 901},
    //     {"stop", 1616},
    //     {"toggle", 1049},
    //     {"scale", 2067},
    //     {"animate", 1585},
    //     {"advanced follow", 3016},
    //     {"spawn", 1268},
    //     {"follow", 1347},
    //     {"alpha", 1007},
    //     {"rotate", 1346},
    //     {"follow player", 1814},
    //     {"re-target adv follow", 3661},
    //     {"count", 1611},
    //     {"touch", 1595},
    //     {"pickup", 1817},
    //     {"on death", 1812},
    //     {"instant count", 1811},
    //     {"random", 1912},
    //     {"adv rand", 2068},
    //     {"reset", 3618},
    //     {"collision", 1815},
    //     {"pulse", 1006},

    //     {"area scale", 3008},
    //     {"edit area scale", 3013},
    //     {"area move", 3006},
    //     {"edit area move", 3011},
    //     {"area fade", 3009},
    //     {"edit area fade", 3014},
    //     {"area rotate", 3007},
    //     {"edit area rotate", 3012},
    //     {"area tint", 3010},
    //     {"edit area tint", 3015},
    //     {"area stop", 3024},
    //     {"enter rotate", 3018},
    //     {"enter scale", 3019},
    //     {"enter move", 3017},
    //     {"enter tint", 3021},
    //     {"enter fade", 3020},
    //     {"enter stop", 3023},

    //     {"percent", 3663},
    //     {"event", 3604},
    //     {"keyframe", 3032},
    //     {"time control", 3617},
    //     {"item persist", 3641},
    //     {"sequence", 3607},
    //     {"link visibility", 3662},
    //     {"state", 3640},
    //     {"item compare", 3620},
    //     {"time", 3614},
    //     {"time event", 3615},
    //     {"edit song", 3605},
    //     {"ui", 3613},
    //     {"toggle block", 3643},
    //     {"end", 3600},
    //     {"gradient", 2903},
    //     {"keyframe anim", 3033},
    // };

    // inline const std::unordered_map<int, std::string> OBJ_NAMES_DICT = {
    //     {901, "MoveTrigger"},
    //     {1616, "StopTrigger"},
    //     {1049, "toggle"},
    //     {2067, "scale"},
    //     {1585, "animate"},
    //     {3016, "advanced follow"},
    //     {1268, "spawn"},
    //     {1347, "follow"},
    //     {1007, "alpha"},
    //     {1346, "rotate"},
    //     {1814, "follow player"},
    //     {3661, "re-target adv follow"},
    //     {1611, "count"},
    //     {1595, "touch"},
    //     {1817, "pickup"},
    //     {1812, "on death"},
    //     {1811, "instant count"},
    //     {1912, "random"},
    //     {2068, "adv rand"},
    //     {3618, "reset"},
    //     {1815, "collision"},
    //     {1006, "pulse"},

    //     {3008, "area scale"},
    //     {3013, "edit area scale"},
    //     {3006, "area move"},
    //     {3011, "edit area move"},
    //     {3009, "area fade"},
    //     {3014, "edit area fade"},
    //     {3007, "area rotate"},
    //     {3012, "edit area rotate"},
    //     {3010, "area tint"},
    //     {3015, "edit area tint"},
    //     {3024, "area stop"},
    //     {3018, "enter rotate"},
    //     {3019, "enter scale"},
    //     {3017, "enter move"},
    //     {3021, "enter tint"},
    //     {3020, "enter fade"},
    //     {3023, "enter stop"},

    //     {3663, "percent"},
    //     {3604, "event"},
    //     {3032, "keyframe"},
    //     {3617, "time control"},
    //     {3641, "item persist"},
    //     {3607, "sequence"},
    //     {3662, "link visibility"},
    //     {3640, "state"},
    //     {3620, "item compare"},
    //     {3614, "time"},
    //     {3615, "time event"},
    //     {3605, "edit song"},
    //     {3613, "ui"},
    //     {3643, "toggle block"},
    //     {3600, "end"},
    //     {2903, "gradient"},
    //     {3033, "keyframe anim"},
    // };

    const int COLLISION_BLOCK_OID = 1816;
    const int COUNTER_OID = 1615;

    const float PI = 3.141592f;
    const int TRIGGER_RADIUS = 10.f;

    const cocos2d::CCPoint LEFT_CIRCLE_POS = {-TRIGGER_RADIUS, -TRIGGER_RADIUS/2.f};
    const cocos2d::CCPoint RIGHT_CIRCLE_POS = {TRIGGER_RADIUS, -TRIGGER_RADIUS/2.f};

    const cocos2d::CCPoint RIGHT_UP_CIRCLE_POS = RIGHT_CIRCLE_POS + 
        cocos2d::CCPoint(TRIGGER_RADIUS * (cos(PI / 6.f) - 1), 
        TRIGGER_RADIUS * sin(PI / 6.f));

    const cocos2d::CCPoint RIGHT_DOWN_CIRCLE_POS = RIGHT_CIRCLE_POS + 
        cocos2d::CCPoint(TRIGGER_RADIUS * (cos(PI / 6.f) - 1), 
        -TRIGGER_RADIUS * sin(PI / 6.f));

    const cocos2d::ccColor4F BLACK = {0.f, 0.f, 0.f, 1.f};
    const cocos2d::ccColor4F RED = {1.f, 0.f, 0.f, 1.f};
    const cocos2d::ccColor4F CYAN = {0.f, 1.f, 1.f, 1.f};
    const cocos2d::ccColor4F YELLOW = {1.f, 1.f, 0.f, 1.f};
    const cocos2d::ccColor4F PINK = {1.f, 0.f, 1.f, 1.f};
    const cocos2d::ccColor4F GREEN = {0.137f, 0.808f, 0.5f, 1.f};
    const cocos2d::ccColor4F WHITE = {1.f, 1.f, 1.f, 1.f}; 
    const cocos2d::ccColor4F PURPLE = {0.5f, 0.5f, 1.f, 1.f};
    const cocos2d::ccColor4F CRIMSON = {1.f, 0.5f, 0.5f, 1.f};
    const cocos2d::ccColor4F TANGERINE = {1.f, 1.f, 0.5f, 1.f};
    const cocos2d::ccColor4F COBALT = {0.f, 0.f, 0.5f, 1.f};
    const cocos2d::ccColor4F LIGHT_PINK = {1.f, 0.5f, 1.f, 1.f}; 
    const cocos2d::ccColor4F GARNET = {0.5f, 0.f, 0.f, 1.f};
    const cocos2d::ccColor4F ORANGE = {1.f, 0.75f, 0.f, 1.f};

    inline const unordered_map<std::string, cocos2d::ccColor4F> TRIGGER_COLORS = {

        {"unknown", WHITE},
        {"BlueTeleportal", CYAN},
        {"PulseTrigger", YELLOW},
        {"AlphaTrigger", CYAN},
        {"MoveTrigger", PINK},
        {"ToggleTrigger", GREEN},
        {"SpawnTrigger", GREEN},
        {"Collectible", GREEN},
        {"RotateTrigger", PURPLE},
        {"FollowTrigger", CRIMSON},
        {"AnimateTrigger", GREEN},
        {"TouchTrigger", GREEN},
        {"CountTrigger", LIGHT_PINK},
        {"StopTrigger", RED},
        {"InstantCountTrigger", GREEN},
        {"OnDeathTrigger", GREEN},
        {"FollowPlayerYTrigger", YELLOW},
        {"CollisionTrigger", GREEN},
        {"PickupTrigger", ORANGE},
        {"RandomTrigger", GREEN},
        {"CameraEdgeTrigger", CYAN},
        {"CheckpointTrigger", GREEN},
        {"ScaleTrigger", CYAN},
        {"AdvancedRandomTrigger", GREEN},
        {"ShockwaveShaderTrigger", WHITE},
        {"ShockLineShaderTrigger", WHITE},
        {"LensCircleShaderTrigger", WHITE},
        {"RadialBlurShaderTrigger", WHITE},
        {"MotionBlurShaderTrigger", WHITE},
        {"BulgeShaderTrigger", WHITE},
        {"AreaMoveTrigger", PINK},
        {"AreaRotateTrigger", PURPLE},
        {"AreaScaleTrigger", CYAN},
        {"AreaFadeTrigger", CYAN},
        {"AreaTintTrigger", YELLOW},
        {"EditAreaMoveTrigger", PINK},
        {"EditAreaRotateTrigger", PURPLE},
        {"EditAreaScaleTrigger", CYAN},
        {"EditAreaFadeTrigger", CYAN},
        {"EditAreaTintTrigger", YELLOW},
        {"AdvancedFollowTrigger", CRIMSON},
        {"TeleportTrigger", WHITE},
        {"StopAreaTrigger", RED},
        {"TeleportOrb", WHITE},
        {"KeyframeObject", WHITE},
        {"KeyframeAnimTrigger", GREEN},
        {"EndTrigger", GREEN},
        {"EditSFXTrigger", WHITE},
        {"EventTrigger", GREEN},
        {"EditSongTrigger", WHITE},
        {"SequenceTrigger", GREEN},
        {"SpawnParticleTrigger", GREEN},
        {"InstantCollisionTrigger", GREEN},
        {"UITrigger", WHITE},
        {"TimeTrigger", GREEN},
        {"TimeEventTrigger", GREEN},
        {"TimeControlTrigger", WHITE},
        {"ResetTrigger", ORANGE},
        {"ItemEditTrigger", CYAN},
        {"ItemCompareTrigger", GREEN},
        {"CollisionStateBlock", GREEN},
        {"ItemPersistenceTrigger", YELLOW},
        {"ToggleBlock", GREEN},
        {"EditAdvancedFollowTrigger", CRIMSON},
        {"RetargetAdvancedFollowTrigger", CRIMSON},
        {"PercentTrigger", WHITE},
        {"CollisionBlock", WHITE},
    };

    // inline const unordered_map<LinkType, cocos2d::ccColor4F> LINKTYPE_TO_COLOR_DICT = {
    //     {move, {1.f, 0.f, 1.f, 1.f}}
    // };

    struct FlatSchemaDictionaries {
        matjson::Value ID_TO_TRIGGER_NAME_DICT;
        matjson::Value TRIGGER_INFO_DICT;
    };

    struct TriggerIDSets{
        unordered_set<int> triggers;
        unordered_set<int> one_output_triggers;
        unordered_set<int> two_output_triggers;
        unordered_set<int> affectable_by_blockid_triggers;
    };

    const FlatSchemaDictionaries& parseFlatSchemaJSON() {

        static FlatSchemaDictionaries result = [] {
            auto path = Mod::get()->getResourcesDir() / "flat_schema.json";
            auto file = utils::file::readJson(path);

            if (!file) {
                log::error("Couldn't read JSON: {}", file.unwrapErr());
                return FlatSchemaDictionaries{};
            }

            matjson::Value json = file.unwrap();

            return FlatSchemaDictionaries{
                json["idClasses"],
                json["classes"]
            };
        }();

        return result;
    }

    template <typename T>
    unordered_set<T> processJSONListToHashset(matjson::Value JSON){
        
        unordered_set<T> set;

        if (JSON.isArray()){

            for (auto const& item : JSON){
                if (auto num = item.as<T>()) {
                    set.insert(num.unwrap());
                }
            }
        }

        return set;
    }
    
    const TriggerIDSets& parseTriggerIDJSON(){

        static TriggerIDSets result = []{

            auto path = Mod::get()->getResourcesDir() / "trigger_ids.json";
            auto file = utils::file::readJson(path);

            if (!file) {
                log::error("Couldn't read JSON: {}", file.unwrapErr());
                return TriggerIDSets{};
            }

            matjson::Value json = file.unwrapOrDefault();

            unordered_set<int> triggers = processJSONListToHashset<int>(json["triggers"]);
            unordered_set<int> one_output_triggers = processJSONListToHashset<int>(json["1_output_triggers"]);
            unordered_set<int> two_output_triggers = processJSONListToHashset<int>(json["2_output_triggers"]);
            unordered_set<int> affectable_by_blockid_triggers = processJSONListToHashset<int>(json["affectable_by_blockid"]);

            return TriggerIDSets{
                triggers,
                one_output_triggers,
                two_output_triggers,
                affectable_by_blockid_triggers
            };

        }();

        return result;

    }
}