#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <array>
#include <string>
#include <cctype>
#include <algorithm>
#include <unordered_map>
#include <ranges>
#include <sstream>
#include "constants.hpp"
#include <Geode/modify/SetupTriggerPopup.hpp>

using namespace geode::prelude;
using namespace std;
using namespace constants;

static bool s_buildingPreview = false;


std::string getObjectInfo(GameObject* obj){

    int OID = obj->m_objectID;  // object type
    float x = obj->getPositionX();
    float y = obj->getPositionY();

   
    return fmt::format("ID {} at ({}, {})", OID, x, y);

}

bool isNumeric(std::string str){
    return !str.empty() && std::all_of(str.begin(), str.end(),
    [](unsigned char c) {
        return std::isdigit(c);
    });
}

bool isAffectableByBlockID(GameObject* obj){

    int OID = obj->m_objectID;
    auto& sets = parseTriggerIDJSON();
    auto& affectable_by_blockid_triggers = sets.affectable_by_blockid_triggers;

    return (affectable_by_blockid_triggers.contains(OID));

}

bool isAffectableByTimerID(GameObject* obj){

    int OID = obj->m_objectID;
    auto& sets = parseTriggerIDJSON();
    auto& affectable_by_timerid_triggers = sets.affectable_by_timerid_triggers;

    return (affectable_by_timerid_triggers.contains(OID));
}

bool isAffectableByItemID(GameObject* obj){

    int OID = obj->m_objectID;
    auto& sets = parseTriggerIDJSON();
    auto& affectable_by_itemid_triggers = sets.affectable_by_itemid_triggers;

    return (affectable_by_itemid_triggers.contains(OID));

}

/** returns a pair of blockIDs. P1/P2 will both be represented as -1 */
unordered_set<int> getBlockIDOfCollisionTrigger(GameObject* obj){

    unordered_set<int> result;

    if (!isAffectableByBlockID(obj)) return result;    

    auto trigger = static_cast<EffectGameObject*>(obj);

    if (trigger->m_followCPP) return result;

    int blockA = trigger->m_itemID;
    int blockB = trigger->m_itemID2;

    result.insert(blockA);
    result.insert(blockB);

    if (trigger->m_targetPlayer1 || trigger->m_targetPlayer2){
        result.erase(blockA);
    }

    return result;

}

bool isObjectCollisionBlock(GameObject* obj){
    
    if (!obj) return false;
    
    return (obj->m_objectID == COLLISION_BLOCK_OID);
}

bool isObjectCountLabel(GameObject* obj){

    if (!obj) return false;
    
    return (obj->m_objectID == COUNT_LABEL_OID);

}

enum Location{
    top,
    middle,
    bottom
};

enum IDType{
    GROUP,
    BLOCK,
    ITEM, 
    TIMER
};

struct ItemOrTimerRefs{
    vector<int> items;
    vector<int> timers;
};

struct Link{
    Ref<GameObject> source;
    Ref<GameObject> dest;
    Location sourceLocation = middle;

    bool operator==(const Link& other) const {
        return source.data() == other.source.data()
            && dest.data() == other.dest.data()
            && sourceLocation == other.sourceLocation;
    }
};

struct LinkHash {
    size_t operator()(const Link& link) const {
        size_t seed = std::hash<GameObject*>{}(link.source.data());

        auto combine = [&seed](size_t value) {
            seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        };

        combine(std::hash<GameObject*>{}(link.dest.data()));
        combine(std::hash<int>{}(static_cast<int>(link.sourceLocation)));

        return seed;
    }
};


struct ObjLocPair{
    GameObject* obj;
    Location location;

    bool operator==(const ObjLocPair& other) const {
        return obj == other.obj && location == other.location;        
    }
};

struct ObjIDLoc{
    GameObject* obj;
    int id;
    Location location;

    bool operator==(const ObjIDLoc& other) const {
        return obj == other.obj && location == other.location && id == other.id;        
    }
};

struct IDLocPair{
    int id;
    Location location;
};

struct ObjLocPairHash {
    size_t operator()(const ObjLocPair& p) const {
        size_t h1 = std::hash<GameObject*>{}(p.obj);
        size_t h2 = std::hash<Location>{}(p.location);

        return h1 ^ (h2 << 1);
    }
};

struct ObjIDLocHash {
    size_t operator()(const ObjIDLoc& p) const {
        size_t h1 = std::hash<GameObject*>{}(p.obj);
        size_t h2 = std::hash<int>{}(p.id);
        size_t h3 = std::hash<Location>{}(p.location);

        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};


class $modify(MyLevelEditorLayer, LevelEditorLayer) {

    struct Fields {
        unordered_set<Link, LinkHash> links; 
        Ref<CCDrawNode> draw;
        // unordered_map<GameObject*, Ref<CCNode>> circles;
        Ref<CCDrawNode> circleDraw;
        vector<Ref<GameObject>> triggers;
        int lastCount = -1;
        
        unordered_map<GameObject*, unordered_map<IDType, array<unordered_set<int>, 3>>> triggerToIDMap;
        array<unordered_map<int, unordered_set<ObjLocPair, ObjLocPairHash>>, 4> IDsToTriggers;

        unordered_map<int, unordered_set<Ref<GameObject>>> blockIDToCollisionBlocks;
        unordered_map<int, unordered_set<Ref<GameObject>>> timerIDToCounters;
        unordered_map<int, unordered_set<Ref<GameObject>>> itemIDToCounters;
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        // for (auto obj : getAllObjects()){
        //     log::info("id: {}", obj->m_objectID);
        // }

        this->schedule(schedule_selector(MyLevelEditorLayer::updateCircles));
        return true;
    }


    bool isCollectible(GameObject* obj) {
        return obj && obj->m_objectType == GameObjectType::Collectible;
    }

    /** true if the given trigger is one that can "toggle" on/off other triggers */
    bool isOnOffTrigger(GameObject* obj){
        if (!obj) return false;

        const auto& triggerIDSets = parseTriggerIDJSON();
        const auto& on_or_off_triggers = triggerIDSets.on_or_off_triggers;

        return (on_or_off_triggers.contains(obj->m_objectID)) || isCollectible(obj);
    }

    bool hasSecondaryTarget(GameObject* obj){

        if (!obj) return false;

        const auto& triggerIDSets = parseTriggerIDJSON();
        const auto& secondary_target_triggers = triggerIDSets.secondary_target_triggers;

        return secondary_target_triggers.contains(obj->m_objectID);
    }

    bool isSecondaryTargetEnabled(GameObject* obj) {
        if (!obj) return false;

        switch (obj->m_objectID) {
            case 1006: // Pulse: channel (0) or group (1)
                return static_cast<EffectGameObject*>(obj)->m_pulseTargetType != 1;

            case 1616: // Stop
            case 3660: // Edit Advanced Follow
            case 3661: // Retarget Advanced Follow
                return static_cast<EffectGameObject*>(obj)->m_targetControlID;

            case 3011: // Edit Area Move
            case 3012: // Edit Area Rotate
            case 3013: // Edit Area Scale
            case 3014: // Edit Area Fade
            case 3015: // Edit Area Tint
                return static_cast<EnterEffectObject*>(obj)->m_useEffectID;

            default:
                return false;
        }
    }

    bool property51IsGroup(GameObject* obj) {
        if (!obj) return false;
        bool secondary = isSecondaryTargetEnabled(obj);
        return obj->m_objectID == 1006 ? secondary : !secondary;
    }

    bool getOnOffStateOfTrigger(GameObject* obj){
        
        if (!isOnOffTrigger(obj)){
            log::error("error, trigger isnt on/off configurable");
            return false;
        } 

        auto trigger = static_cast<EffectGameObject*>(obj);

        switch (trigger->m_objectID) {
            case 1049: // Toggle
            case 1611: // Count
            case 1811: // Instant Count
            case 1812: // On Death
            case 1815: // Collision
            case 3643: // Toggle Block
                return trigger->m_activateGroup;

            case 1595: { // Touch
                int mode = static_cast<int>(trigger->m_touchToggleMode);
                if (mode == 1) return true;   // Toggle On
                if (mode == 2) return false;  // Toggle Off
                return true;
            }
            case 1616: { // Stop
                auto control = typeinfo_cast<TriggerControlGameObject*>(trigger);
                switch (control->m_customTriggerValue) {
                    case GJActionCommand::Stop:   return false;
                    case GJActionCommand::Pause:  return false;
                    case GJActionCommand::Resume: return true;
                    default:                      return true;
                }
            }
        }

        // Collectibles, only when set to toggle a group
        if (trigger->m_collectibleIsToggleTrigger) {
            return trigger->m_activateGroup;
        }

        return true;
    }

    std::string getObjectNameIfTrigger(GameObject* obj){
        
        if (!obj || !isObjectTrigger(obj)) return "unknown";

        const auto& dictionaries = parseFlatSchemaJSON();
        const auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        std::string oid_key = to_string(obj->m_objectID); 

        std::string triggerName = ID_TO_TRIGGER_NAME_DICT[oid_key].asString().unwrapOr("unknown");
        if (triggerName == "unknown"){
            log::error("error, trigger name is unknown");
        }

        return triggerName;

    }

    bool isItemPersistTimer(GameObject* obj) {
        if (!obj || obj->m_objectID != 3641) return false;

        auto props = getTriggerPropertyMap(obj);
        return props[494] == 1;
    }

    //TODO: check correctness of this
    ItemOrTimerRefs getItemAndTimerIDs(GameObject* obj) {
        ItemOrTimerRefs refs;
        if (!obj) return refs;

        auto add = [&](int id, int mode) {
            if (id <= 0) return;
            if (mode == 2) refs.timers.push_back(id);
            else if (mode == 1) refs.items.push_back(id);
        };

        switch (obj->m_objectID) {
            case 3614:   // Time
            case 3615:   // Time Event
            case 3617:   // Time Control
                add(static_cast<EffectGameObject*>(obj)->m_itemID, 2);
                break;

            case 1611:   // Count
            case 1811:   // Instant Count
            case 3641:   // Item Persist (see note)
                add(static_cast<EffectGameObject*>(obj)->m_itemID, isItemPersistTimer(obj) ? 2 : 1);
                break;

            case 3619:   // Item Edit
            case 3620: { // Item Compare
                auto trigger = static_cast<ItemTriggerGameObject*>(obj);
                add(trigger->m_itemID, trigger->m_item1Mode);
                add(trigger->m_itemID2, trigger->m_item2Mode);

                if (obj->m_objectID == 3619) {
                    add(trigger->m_targetGroupID, trigger->m_targetItemMode);
                }
                break;
            }
            case 1615: { // Count label
                auto label = static_cast<LabelGameObject*>(obj);

                // a special value is shown, so no ID is used
                if (label->m_shownSpecial != 0) break;

                add(label->m_itemID, label->m_isTimeCounter ? 2 : 1);
                break;
            }
        }

        return refs;
    }

    std::string dumpTriggerMap() {
        std::string result;

        for (auto const& [trigger, idMap] : m_fields->triggerToIDMap) {
            result += fmt::format("GameObject {} (id: {})\n",
                fmt::ptr(trigger),
                trigger ? trigger->m_objectID : -1
            );

            for (auto const& [type, sets] : idMap) {
                // cast works if IDType is an enum or integer
                result += fmt::format("  IDType {}:\n", static_cast<int>(type));

                for (size_t i = 0; i < sets.size(); ++i) {
                    if (sets[i].empty()) continue;

                    // copy into a vector so the numbers print in order
                    std::vector<int> ids(sets[i].begin(), sets[i].end());
                    std::sort(ids.begin(), ids.end());

                    result += fmt::format("    [{}]: {{ {} }}\n",
                        i, fmt::join(ids, ", "));
                }
            }
        }

        return result;
    }

    std::string dumpCollisionBlocks() {
        std::string out = fmt::format(
            "blockIDToCollisionBlocks: {} block IDs\n",
            m_fields->blockIDToCollisionBlocks.size()
        );

        for (auto const& [blockID, objects] : m_fields->blockIDToCollisionBlocks) {
            out += fmt::format("Block ID {} ({} objects)\n", blockID, objects.size());

            for (auto const& ref : objects) {
                GameObject* obj = ref.data();
                if (!obj) {
                    out += "  <null>\n";
                    continue;
                }

                out += fmt::format(
                    "  ptr={}, objectID={}, pos=({}, {})\n",
                    fmt::ptr(obj),
                    obj->m_objectID,
                    obj->getPositionX(),
                    obj->getPositionY()
                );
            }
        }

        return out;
    }

    using IDToCounters = std::unordered_map<int, std::unordered_set<Ref<GameObject>>>;

    std::string dumpCounterMap(std::string_view name, IDToCounters const& map) {
        std::string out = fmt::format("{}: {} IDs\n", name, map.size());

        for (auto const& [id, objects] : map) {
            out += fmt::format("ID {} ({} objects)\n", id, objects.size());

            for (auto const& ref : objects) {
                GameObject* obj = ref.data();
                if (!obj) {
                    out += "  <null>\n";
                    continue;
                }

                out += fmt::format(
                    "  ptr={}, objectID={}, pos=({}, {})\n",
                    fmt::ptr(obj),
                    obj->m_objectID,
                    obj->getPositionX(),
                    obj->getPositionY()
                );
            }
        }

        return out;
    }

    std::string dumpCounters() {
        return "\n" + dumpCounterMap("timerIDToCounters", m_fields->timerIDToCounters)
            + dumpCounterMap("itemIDToCounters", m_fields->itemIDToCounters);
    }

    void handleObjectDeletion(GameObject* object){

        if (m_fields->triggerToIDMap.contains(object)){

            auto& affectedIDs = m_fields->triggerToIDMap[object];
            
            for (int idType = 0; idType < 4; idType++){

                for (int location = 0; location < 3; location++){
                    const auto& IDs = affectedIDs[static_cast<IDType>(idType)][location];

                    for (auto id : IDs){
                        m_fields->IDsToTriggers[idType][id].erase({object,static_cast<Location>(location)});
                    }
                }
            }

            m_fields->triggerToIDMap.erase(object);
        }

        if (isObjectCollisionBlock(object)){
            
            for (const auto& pair : m_fields->blockIDToCollisionBlocks) {
                auto blockID = pair.first;
                
                if (m_fields->blockIDToCollisionBlocks[blockID].contains(object)){
                    m_fields->blockIDToCollisionBlocks[blockID].erase(object);
                }
            }
        }
        if (isObjectCountLabel(object)){
            for (const auto& pair : m_fields->itemIDToCounters) {
                auto itemID = pair.first;
                
                if (m_fields->itemIDToCounters[itemID].contains(object)){
                    m_fields->itemIDToCounters[itemID].erase(object);
                }
            }
            for (const auto& pair : m_fields->timerIDToCounters) {
                auto timerID = pair.first;
                
                if (m_fields->timerIDToCounters[timerID].contains(object)){
                    m_fields->timerIDToCounters[timerID].erase(object);
                }
            }
        }
        
    }

    void handleObjectAddition(GameObject* object){

        auto affectedIDs = getIDsAffectedByTrigger(object);

        for (int idType = 0; idType < 4; idType++){

            for (auto& IDLocPair : affectedIDs[idType]){
                m_fields->triggerToIDMap[object][static_cast<IDType>(idType)][IDLocPair.location].insert(IDLocPair.id);
                m_fields->IDsToTriggers[idType][IDLocPair.id].insert({object, IDLocPair.location});
            }
        }

        if (isObjectCollisionBlock(object)){
            int blockID = getBlockID(object);
            m_fields->blockIDToCollisionBlocks[blockID].insert(object);
        }
        if (isObjectCountLabel(object)){
           
            const auto& itemOrTimerIDs = getItemAndTimerIDs(object);

            for (auto& itemID : itemOrTimerIDs.items){
                m_fields->itemIDToCounters[itemID].insert(object);
            } 
            for (auto& timerID : itemOrTimerIDs.timers){
                m_fields->timerIDToCounters[timerID].insert(object);
            }     
        }
    }

    int getCollectiblePickupItemID(GameObject* obj){

        if (!obj || obj->m_objectType != GameObjectType::Collectible) return 0;

        auto effect = typeinfo_cast<EffectGameObject*>(obj);
        if (!effect || !effect->m_collectibleIsPickupItem)
            return 0;

        return effect->m_itemID;

    }

    void addSpecial(GameObject* object) {
        
        LevelEditorLayer::addSpecial(object);
        if (s_buildingPreview) return;


        handleObjectAddition(object);
        // log::info("added object {} at {}", object->m_objectID, object->getPosition());
    }

    void removeSpecial(GameObject* object) {

        LevelEditorLayer::removeSpecial(object);
        if (s_buildingPreview) return;

        handleObjectDeletion(object);
        // log::info("removing object {} at {}", object->m_objectID, object->getPosition());

        
    }

    array<vector<IDLocPair>, 4> getIDsAffectedByTrigger(GameObject* trigger){
     
        array<vector<IDLocPair>, 4> result;

        if (!isObjectTrigger(trigger)) return result;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
 
        const auto& triggerIDSets = parseTriggerIDJSON();
        const auto& two_output_triggers = triggerIDSets.two_output_triggers;

        auto triggerName = getObjectNameIfTrigger(trigger);

        auto const& fields = TRIGGER_INFO_DICT[triggerName];

        if (triggerName == "PickupTrigger"){
            int itemID = static_cast<EffectGameObject*>(trigger)->m_itemID;
            if (itemID > 0) result[ITEM].push_back({itemID, middle});
        }
        if (isCollectible(trigger)){
            int itemID = getCollectiblePickupItemID(trigger);
            if (itemID > 0) result[ITEM].push_back({itemID, middle});
        }

        if (hasSecondaryTarget(trigger) && isSecondaryTargetEnabled(trigger)){
            return result;
        }
        // handle special case: Advanced Random Trigger
        if (triggerName == "AdvancedRandomTrigger"){
            auto advRandomTrigger = typeinfo_cast<ChanceTriggerGameObject*>(trigger);

            for (auto const& entry : advRandomTrigger->m_chanceObjects) {

                int groupID = entry.m_groupID;
                // auto objects = getObjectsWithID(groupID, GROUP);

                result[GROUP].push_back({groupID, middle});
            }
        }
        // handle 2-output triggers (e.g RandomTrigger)
        else if (two_output_triggers.contains(trigger->m_objectID)){

            auto propertyMap = getTriggerPropertyMap(trigger);

            int id1 = propertyMap[ID1_PROPERTY];
            int id2 = propertyMap[ID2_PROPERTY];

            result[GROUP].push_back({id1, top});
            result[GROUP].push_back({id2, bottom});
        }
        else{

            vector<int> affectedProperties;

            for (auto& field : fields["fields"]){
                auto type = field["type"].asString();

                if (type.ok() && 
                    (type.unwrap() == "GroupOrControlID" || type.unwrap() == "ColorOrGroupID" ||
                        type.unwrap() == "GroupID" || type.unwrap() == "GroupOrEffectID")) {

                    auto id = field["id"].asInt();

                    if (id.ok()) {
                        affectedProperties.push_back(id.unwrap());
                    }
                }
            }

            auto propertyMap = getTriggerPropertyMap(trigger);

            for (auto property : affectedProperties){
                int groupID = propertyMap[property];
                result[GROUP].push_back({groupID, middle});
            }
        }

        if (isAffectableByBlockID(trigger)){
            for (int blockID : getBlockIDOfCollisionTrigger(trigger)) {
                result[BLOCK].push_back({blockID, middle});
            }
        }
        if (isAffectableByItemID(trigger) || isAffectableByTimerID(trigger)){

            const auto& itemsOrTimers = getItemAndTimerIDs(trigger);

            const auto& items = itemsOrTimers.items;
            const auto& timers = itemsOrTimers.timers;

            for (auto itemID : items){
                result[ITEM].push_back({itemID, middle});
            }

            for (auto timerID : timers){
                result[TIMER].push_back({timerID, middle});
            }
        }
        

        return result;

    }

    /* loops through every object and for triggers, fill the required maps*/
    void processEveryObject(){

        // clear the maps
        m_fields->triggerToIDMap.clear();
        for (auto& map : m_fields->IDsToTriggers) map.clear();

        for (auto obj : getAllObjects()){

            if (!isObjectTrigger(obj)) continue;


            auto IDsAffectedByTrigger = getIDsAffectedByTrigger(obj);

            for (int idType = 0; idType < 4; idType++){
     
                auto objIDLoc = IDsAffectedByTrigger[idType];

                for (auto trio : objIDLoc){

                    auto id = trio.id;
                    auto location = trio.location;

                    m_fields->triggerToIDMap[obj][static_cast<IDType>(idType)][location].insert(id);
                    m_fields->IDsToTriggers[idType][id].insert({obj, location});

                }
            }
        }
    }

    unordered_map<int, int> getTriggerPropertyMap(GameObject* obj) {
        
        unordered_map<int, int> propertyMap;

        if (!obj) return propertyMap;

        std::string data = obj->getSaveString(this);
        auto parts = geode::utils::string::split(data, ",");


        for (size_t i = 0; i + 1 < parts.size(); i += 2) {

            if (!isNumeric(parts[i]) || !isNumeric(parts[i+1]))
                continue;   

            auto propertyResult = geode::utils::numFromString<int>(parts[i]);
            auto valueResult = geode::utils::numFromString<int>(parts[i+1]);

            if (!propertyResult.ok() || !valueResult.ok()){
                continue;
            }

            int property = propertyResult.unwrap();
            int value = valueResult.unwrap();

            propertyMap[property] = value;
        }

        return propertyMap;
    }

    void drawLinks(std::unordered_set<Link, LinkHash> const& links) {

        if (!Mod::get()->getSettingValue<bool>("enable")) return;

        // auto& dictionaries = parseFlatSchemaJSON();
        // auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        if (!m_fields->draw) {
            m_fields->draw = CCDrawNode::create();
            m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            m_objectLayer->addChild(m_fields->draw, 1000);
        }

        m_fields->draw->clear();

        int lineThicknessSettings = Mod::get()->getSettingValue<int>("line-thickness");
        const float lineThicknessRegulator = 0.2f;

        // log::info("num of links: {}", links.size());

        for (auto const& link : links) {
            if (!link.source || !link.dest) continue;

            CCPoint toPos = (isObjectTrigger(link.dest)) 
                ? link.dest->getPosition() + LEFT_CIRCLE_POS 
                : link.dest->getPosition();

            CCPoint fromPos = link.source->getPosition();

            if (isObjectTrigger(link.source)){

                if (link.sourceLocation == top){
                    fromPos += RIGHT_UP_CIRCLE_POS;
                }
                else if (link.sourceLocation == middle){
                    fromPos += RIGHT_CIRCLE_POS;
                }
                else if (link.sourceLocation == bottom){
                    fromPos += RIGHT_DOWN_CIRCLE_POS;
                }
            }

            cocos2d::ccColor4F linkColor = WHITE;
            std::string triggerName = getObjectNameIfTrigger(link.source);

            if (TRIGGER_COLORS.contains(triggerName)) 
                linkColor = TRIGGER_COLORS.at(triggerName);

            if (isOnOffTrigger(link.source)){
                linkColor = getOnOffStateOfTrigger(link.source) ? GREEN : RED;
            }
            if (isCollectible(link.source) && getCollectiblePickupItemID(link.source) != 0 
                && isCounterItem(link.dest)){
                linkColor = ORANGE;
            }
            
            m_fields->draw->drawSegment(
                fromPos,
                toPos,
                // lineThicknessSettings*(0.5f / pixelsPerUnit),
                lineThicknessSettings * lineThicknessRegulator,
                linkColor
            );
        }
    }

    array<vector<int>, 4> getIDsFromObject(GameObject* obj){
        
        array<vector<int>, 4> result;

        for (auto groupID : getGroupIDs(obj)){
            result[GROUP].push_back(groupID);
        }
        
        if (isObjectCollisionBlock(obj)){
            int blockID = static_cast<EffectGameObject*>(obj)->m_itemID;
            result[BLOCK].push_back(blockID);
        }

        if (isCounterTimer(obj)){
            int timerID = getItemID(obj);
            result[TIMER].push_back(timerID);
        }

        if (isCounterItem(obj)){
            int itemID = getItemID(obj);
            result[ITEM].push_back(itemID);
        }

        return result;
    }

    void reindexObject(GameObject* object) {

        // log::info("rein")

        handleObjectDeletion(object);
        handleObjectAddition(object);

        // log::info("dumpCollisionBlocks: {}", dumpCollisionBlocks());
        // log::info("dumpCounters: {}", dumpCounters());
    }

    vector<GameObject*> getObjectsWithID(int id, IDType idType){

       
        vector<GameObject*> result;
    
        if (idType == GROUP){
            result = getObjectsInGroup(id);
        }
        else if (idType == BLOCK){
            for (auto& obj : m_fields->blockIDToCollisionBlocks[id]){
                result.push_back(obj);
            }
        }
        else if (idType == ITEM){
            for (auto& obj : m_fields->itemIDToCounters[id]){
                result.push_back(obj);
            }
        }
        else if (idType == TIMER){
            for (auto& obj : m_fields->timerIDToCounters[id]){
                result.push_back(obj);
            }
        }
        
        return result;
    }

    bool isObjectTrigger(GameObject* obj){

        auto& sets = parseTriggerIDJSON();
        auto& triggers = sets.triggers;

        return triggers.contains(obj->m_objectID) || isCollectible(obj);

    }

    bool isCounterTimer(GameObject* obj){
        
        if (!obj || obj->m_objectID != COUNTER_OID) return false;
        auto counter = static_cast<LabelGameObject*>(obj);

        bool timeCounter = counter->m_isTimeCounter;  
        int special = counter->m_shownSpecial;   

        bool mainTime = special == -1;
        bool points   = special == -2;
        bool attempts = special == -3;

        if (mainTime  || points || attempts) return false;

        return timeCounter;
    }

    bool isCounterItem(GameObject* obj){

        if (!obj || obj->m_objectID != COUNTER_OID) return false;
        auto counter = static_cast<LabelGameObject*>(obj);

        bool timeCounter = counter->m_isTimeCounter;  
        int special = counter->m_shownSpecial;   

        bool mainTime = special == -1;
        bool points   = special == -2;
        bool attempts = special == -3;

        if (mainTime || points || attempts) return false;

        return (!timeCounter);
    }

    /** returns the item ID if the given object is a counter or timer , or -1 otherwise*/
    int getItemID(GameObject* obj){
        if (!obj || obj->m_objectID != COUNTER_OID) return -1;
        auto counter = static_cast<LabelGameObject*>(obj);

        return counter->m_itemID;
    }

    int getBlockID(GameObject* obj){

        if (!isObjectCollisionBlock(obj)) return -1;
        auto collisionBlock = static_cast<EffectGameObject*>(obj);

        return collisionBlock->m_itemID;
    }

    void syncCircles() {
        int count = m_objects->count();
        if (count == m_fields->lastCount) return;
        m_fields->lastCount = count;

        m_fields->triggers.clear();
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (isObjectTrigger(obj)) m_fields->triggers.push_back(obj);
        }
    }

    void updateCircles(float) {
        syncCircles();

        auto fields = m_fields.self();
        if (!fields->circleDraw) {
            fields->circleDraw = CCDrawNode::create();
            m_objectLayer->addChild(fields->circleDraw, 1000);
        }
        auto draw = fields->circleDraw.data();
        draw->clear();

        float radius = Mod::get()->getSettingValue<float>("interface-circle-radius");
        if (radius <= 0 || m_playbackMode != PlaybackMode::Not) return;

        auto const& sets = parseTriggerIDJSON();
        auto winSize = CCDirector::get()->getWinSize();
        CCRect screen(-50, -50, winSize.width + 100, winSize.height + 100);

        auto circle = [&](CCPoint pos) {
            draw->drawCircle(pos, radius, WHITE, 0.5f, BLACK, 10);
        };

        for (auto const& obj : fields->triggers) {
            auto pos = obj->getPosition();
            if (!screen.containsPoint(m_objectLayer->convertToWorldSpace(pos))) continue;

            int id = obj->m_objectID;
            if (sets.one_output_triggers.contains(id)) {
                circle(pos + LEFT_CIRCLE_POS);
                circle(pos + RIGHT_CIRCLE_POS);
            }
            else if (sets.two_output_triggers.contains(id)) {
                circle(pos + LEFT_CIRCLE_POS);
                circle(pos + RIGHT_UP_CIRCLE_POS);
                circle(pos + RIGHT_DOWN_CIRCLE_POS);
            }
        }
    }

    /** given a vector of game objects, returns a vector pretty printing
    each object */
    vector<std::string> gameObjectVectorToString(vector<GameObject*> vec){
        std::vector<std::string> info(vec.size());
        std::transform(
            vec.begin(), vec.end(),
            info.begin(),
            [](GameObject* obj) { return getObjectInfo(obj);  }
        );

        return info;
    }

    vector<int> getGroupIDs(GameObject* obj){

        vector<int> groups;

        if (!obj->m_groups) {
            return groups;
        }

        for (int i = 0; i < obj->m_groupCount; i++) {
            int group = obj->m_groups->at(i);
            groups.push_back(group);
        }
        return groups;
    }

    vector<GameObject*> getObjectsOfObjectID(int OID){

        vector<GameObject*> result;

        auto editor = LevelEditorLayer::get();
        if (!editor) return result;

        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (obj->m_objectID == OID) {
                result.push_back(obj);
            }
        }

        return result;

    }

    /** returns a vector containing all objects in the editor */
    vector<GameObject*> getAllObjects(){

        vector<GameObject*> result;

        auto editor = LevelEditorLayer::get();
        if (!editor) return result;

        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            
            result.push_back(obj);
        }

        return result;
    }

    /** returns a vector of objects belonging to the given groupID */
    vector<GameObject*> getObjectsInGroup(int GID) {

        vector<GameObject*> result;

        auto editor = LevelEditorLayer::get();
        if (!editor || GID <= 0) return result;

        auto group = editor->getGroup(GID);
        if (!group) return result;

        result.reserve(group->count());

        for (auto obj : CCArrayExt<GameObject*>(group)) {
            result.push_back(obj);
        }

        return result;
    }

};


class $modify(MyEditorUI, EditorUI) {

    struct Fields {
        bool touching = false;
        bool dragging = false;

        vector<Ref<GameObject>> lastSelected;
    };

   
    CCSprite* spriteFromObjectString(std::string str, bool a, bool b, int c, CCArray* d, CCArray* e, GameObject* f) {
        bool previous = s_buildingPreview;
        s_buildingPreview = true;
        auto sprite = EditorUI::spriteFromObjectString(str, a, b, c, d, e, f);
        s_buildingPreview = previous;
        return sprite;
    }
    

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) {
        bool result = EditorUI::ccTouchBegan(touch, event);
        if (result) m_fields->touching = true;
        return result;
    }

    void ccTouchEnded(CCTouch* touch, CCEvent* event) {
        EditorUI::ccTouchEnded(touch, event);
        m_fields->touching = false;
        m_fields->dragging = false;
    }

    void ccTouchCancelled(CCTouch* touch, CCEvent* event) {
        EditorUI::ccTouchCancelled(touch, event);
        m_fields->touching = false;
        m_fields->dragging = false;
    }

    void moveObject(GameObject* obj, CCPoint offset) {
        EditorUI::moveObject(obj, offset);
        if (!m_fields->touching) return;

        m_fields->dragging = true;
        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);

        const int MAX_NUM_LINKS_THRESHOLD = 1000;
        log::info("num links: {}", editor->m_fields->links.size());

        if (editor->m_fields->links.size() <= MAX_NUM_LINKS_THRESHOLD){
            editor->drawLinks(editor->m_fields->links);
        }
        else{
            editor->m_fields->draw->clear();
        }
        
    }

    bool init(LevelEditorLayer* editorLayer) {

        if (!EditorUI::init(editorLayer))
            return false;


        return true;
    }

    vector<int> getTwoOutputIDs(GameObject* obj, MyLevelEditorLayer* editor) {
        auto props = editor->getTriggerPropertyMap(obj);
        return { props[ID1_PROPERTY], props[ID2_PROPERTY] };
    }

    void reindexSelection(CCArray* selected) {
        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);

        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            editor->reindexObject(obj);
        }
    }

    void updateButtons() {

        EditorUI::updateButtons();

        // log::info("update buttons");

        auto selected = this->getSelectedObjects();

        // log::info("selected: {}", selected);

        if (!selected) return;

        reindexSelection(selected);
        processSelectObjects(selected);
    }

    void processSelectObjects(CCArray* selected) {
        
        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);   
        editor->m_fields->links.clear(); 

        // loop over all selected objects
        for (auto obj : CCArrayExt<GameObject*>(selected)){

            // // skip over triggers whose secondary target is enabled
            // if (editor->hasSecondaryTarget(obj) && editor->isSecondaryTargetEnabled(obj)) continue;

            // process trigger to obj links
            if (editor->m_fields->triggerToIDMap.contains(obj)){

                for (int idType=0; idType<4; idType++){

                    const auto& idArray = editor->m_fields->triggerToIDMap[obj][static_cast<IDType>(idType)];

                    for (int location = 0; location < 3; location++){
                        const auto& affectedIDs = idArray[location];

                        for (auto affectedID : affectedIDs){

                        auto affectedObjects = editor->getObjectsWithID(
                                affectedID, static_cast<IDType>(idType));
                        
                            for (auto affectedObj : affectedObjects){

                                bool swap = !(idType == GROUP);
                                if (editor->getObjectNameIfTrigger(obj) == "PickupTrigger"){
                                    swap = false;
                                }
                                if (editor->isCollectible(obj) && editor->getCollectiblePickupItemID(obj) != 0){
                                    swap = false;
                                }

                                auto& source = swap ? affectedObj : obj;
                                auto& dest = swap ? obj : affectedObj;                 

                                Link link = {source, dest, static_cast<Location>(location)};
                                editor->m_fields->links.insert(link);
                            } 
                        }
                    }
                    
                }
            }
            // process obj to trigger links
            array<vector<int>, 4> objectIDs = editor->getIDsFromObject(obj);

            for (int idType=0; idType<4; idType++){
                
                const auto& IDs = objectIDs[static_cast<IDType>(idType)];
                for (auto id : IDs){

                    const auto& triggersAffectingThisID = editor->m_fields->IDsToTriggers[idType][id];

                    for (const auto& triggerLocationPair : triggersAffectingThisID){

                        auto location = triggerLocationPair.location;
                        auto trigger = triggerLocationPair.obj;

                        bool swap = !(idType == GROUP);
                        if (editor->getObjectNameIfTrigger(trigger) == "PickupTrigger"){
                            swap = false;
                        }
                        if (editor->isCollectible(trigger) && editor->getCollectiblePickupItemID(trigger) != 0){
                            swap = false;
                        }

                        auto& source = swap ? obj : trigger;
                        auto& dest = swap ? trigger : obj;

                        Link link = {source, dest, location};
                        editor->m_fields->links.insert(link);
                    }
                }
            }
        }

        auto& links = editor->m_fields->links;
        std::unordered_set<Link, LinkHash> seen;

        std::erase_if(links, [&seen](Link const& link) {
            return !seen.insert(link).second; // true if already seen
        });

        editor->drawLinks(editor->m_fields->links);
    }
};

class $modify(MySetupTriggerPopup, SetupTriggerPopup) {

    void onClose(cocos2d::CCObject* sender) {
        SetupTriggerPopup::onClose(sender);

        geode::Loader::get()->queueInMainThread([] {
            if (auto editor = LevelEditorLayer::get()) {
                // static_cast<MyLevelEditorLayer*>(editor)->m_fields->outputCache.clear();
                editor->m_editorUI->updateButtons();
            }
        });
    }
};