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

    const int ID1_PROPERTY = 51;
    const int ID2_PROPERTY = 71;

    const int COUNT_LABEL_OID = 1615;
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
        {"CountTrigger", GREEN},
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
        {"TeleportTrigger", CYAN},
        {"StopAreaTrigger", RED},
        {"TeleportOrb", CYAN},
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
        unordered_set<int> affectable_by_timerid_triggers;
        unordered_set<int> affectable_by_itemid_triggers;

        unordered_set<int> on_or_off_triggers;
        unordered_set<int> secondary_target_triggers;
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
            unordered_set<int> affectable_by_timerid_triggers = processJSONListToHashset<int>(json["affectable_by_timerid"]);
            unordered_set<int> affectable_by_itemid_triggers = processJSONListToHashset<int>(json["affectable_by_itemid"]);

            unordered_set<int> on_or_off_triggers = processJSONListToHashset<int>(json["on_or_off"]);
            unordered_set<int> secondary_target_triggers = processJSONListToHashset<int>(json["secondary_target"]);

            return TriggerIDSets{
                triggers,
                one_output_triggers,
                two_output_triggers,
                affectable_by_blockid_triggers,
                affectable_by_timerid_triggers,
                affectable_by_itemid_triggers,
                on_or_off_triggers,
                secondary_target_triggers
            };

        }();

        return result;

    }
}