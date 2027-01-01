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


struct Link{
    Ref<GameObject> source;
    Ref<GameObject> dest;
    Location sourceLocation = middle;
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
        vector<Link> links; 
        Ref<CCDrawNode> draw;
        // unordered_map<GameObject*, Ref<CCNode>> circles;
        Ref<CCDrawNode> circleDraw;
        vector<Ref<GameObject>> triggers;
        int lastCount = -1;
        
        unordered_map<GameObject*, unordered_map<IDType, array<unordered_set<int>, 3>>> triggerToIDMap;
        array<unordered_map<int, unordered_set<ObjLocPair, ObjLocPairHash>>, 4> IDsToTriggers;

    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        auto allObj = getAllObjects();

        for (auto obj : allObj){
            // addCircle(obj, 1);

        }

        processEveryObject();

        this->schedule(schedule_selector(MyLevelEditorLayer::updateCircles));
        return true;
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
    }

    void handleObjectAddition(GameObject* object){

        auto affectedIDs = getIDsAffectedByTrigger(object);
        // auto affectedObjects = getObjectsAffectedByTrigger(object);

        for (int idType = 0; idType < 4; idType++){

            for (auto& IDLocPair : affectedIDs[idType]){
                m_fields->triggerToIDMap[object][static_cast<IDType>(idType)][IDLocPair.location].insert(IDLocPair.id);
                m_fields->IDsToTriggers[idType][IDLocPair.id].insert({object, IDLocPair.location});
            }
        }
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

    array<vector<ObjIDLoc>, 4> getObjectsAffectedByTrigger(GameObject* trigger){

        //TODO: ammend this method to add blockId, timerID and itemID

        // log::info("trigger oid: {}", trigger->m_objectID);

        array<vector<ObjIDLoc>, 4> result;

        if (!isObjectTrigger(trigger)) return result;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        const auto& triggerIDSets = parseTriggerIDJSON();
        const auto& triggers = triggerIDSets.triggers;
        const auto& one_output_triggers = triggerIDSets.one_output_triggers;
        const auto& two_output_triggers = triggerIDSets.two_output_triggers;
        const auto& affectable_by_blockid_triggers = triggerIDSets.affectable_by_blockid_triggers;

        // log::info("ID_TO_TRIGGER_NAME_DICT: {}", ID_TO_TRIGGER_NAME_DICT);

        std::string oid_key = to_string(trigger->m_objectID); 

        std::string triggerName = ID_TO_TRIGGER_NAME_DICT[oid_key].asString().unwrapOr("unknown");
        if (triggerName == "unknown"){
            log::error("error, trigger name is unknown");
        }

        auto const& fields = TRIGGER_INFO_DICT[triggerName];

        // handle special case: Advanced Random Trigger
        if (triggerName == "AdvancedRandomTrigger"){
            auto advRandomTrigger = typeinfo_cast<ChanceTriggerGameObject*>(trigger);

            for (auto const& entry : advRandomTrigger->m_chanceObjects) {

                int groupID = entry.m_groupID;
                auto objects = getObjectsWithID(groupID, GROUP);

                for (auto obj : objects){
                    result[0].push_back({obj, groupID, middle});
                }
            }
        }
        // Handle the rest of the triggers
        else{

            vector<int> affectedProperties;

            for (auto& field : fields["fields"]){
                auto type = field["type"].asString();

                if (type.ok() && 
                    (type.unwrap() == "GroupOrControlID" || type.unwrap() == "ColorOrGroupID" ||
                        type.unwrap() == "GroupID")) {

                    auto id = field["id"].asInt();

                    if (id.ok()) {
                        affectedProperties.push_back(id.unwrap());
                    }
                }
            }

            auto propertyMap = getTriggerPropertyMap(trigger);

            for (auto property : affectedProperties){
                int groupID = propertyMap[property];
                auto objects = getObjectsWithID(groupID, GROUP);

                for (auto obj : objects){
                    result[0].push_back({obj, groupID, middle});
                }
            }
        }

        return result;
    }

    array<vector<IDLocPair>, 4> getIDsAffectedByTrigger(GameObject* trigger){
     
        //TODO: ammend this method to add blockId, timerID and itemID
        //TODO: this method should probably make getObjectsAffectedByTrigger redundant

        array<vector<IDLocPair>, 4> result;

        if (!isObjectTrigger(trigger)) return result;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        const auto& triggerIDSets = parseTriggerIDJSON();
        // const auto& triggers = triggerIDSets.triggers;
        // const auto& one_output_triggers = triggerIDSets.one_output_triggers;
        // const auto& two_output_triggers = triggerIDSets.two_output_triggers;
        // const auto& affectable_by_blockid_triggers = triggerIDSets.affectable_by_blockid_triggers;

        std::string oid_key = to_string(trigger->m_objectID); 

        std::string triggerName = ID_TO_TRIGGER_NAME_DICT[oid_key].asString().unwrapOr("unknown");
        if (triggerName == "unknown"){
            log::error("error, trigger name is unknown");
        }

        auto const& fields = TRIGGER_INFO_DICT[triggerName];

        
        // handle special case: Advanced Random Trigger
        if (triggerName == "AdvancedRandomTrigger"){
            auto advRandomTrigger = typeinfo_cast<ChanceTriggerGameObject*>(trigger);

            for (auto const& entry : advRandomTrigger->m_chanceObjects) {

                int groupID = entry.m_groupID;
                // auto objects = getObjectsWithID(groupID, GROUP);

                result[0].push_back({groupID, middle});
            }
        }
        else{

            vector<int> affectedProperties;

            for (auto& field : fields["fields"]){
                auto type = field["type"].asString();

                if (type.ok() && 
                    (type.unwrap() == "GroupOrControlID" || type.unwrap() == "ColorOrGroupID" ||
                        type.unwrap() == "GroupID")) {

                    auto id = field["id"].asInt();

                    if (id.ok()) {
                        affectedProperties.push_back(id.unwrap());
                    }
                }
            }

            auto propertyMap = getTriggerPropertyMap(trigger);

            for (auto property : affectedProperties){
                int groupID = propertyMap[property];
                result[0].push_back({groupID, middle});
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

            auto IDsAffectedByTrigger = getObjectsAffectedByTrigger(obj);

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

    void drawLinks(std::vector<Link> const& links) {

        if (!Mod::get()->getSettingValue<bool>("enable")) return;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        if (!m_fields->draw) {
            m_fields->draw = CCDrawNode::create();
            m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            m_objectLayer->addChild(m_fields->draw, 1000);
        }

        m_fields->draw->clear();

        // float pixelsPerUnit = CCEGLView::get()->getScaleY() * m_objectLayer->getScale();
        int lineThicknessSettings = Mod::get()->getSettingValue<int>("line-thickness");
        const float lineThicknessRegulator = 0.2f;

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

            std::string oid_key = to_string(link.source->m_objectID);

            cocos2d::ccColor4F linkColor = WHITE;
            std::string triggerName = ID_TO_TRIGGER_NAME_DICT[oid_key].asString().unwrapOr("unknown");

            if (TRIGGER_COLORS.contains(triggerName)) 
                linkColor = TRIGGER_COLORS.at(triggerName);
            
            m_fields->draw->drawSegment(
                fromPos,
                toPos,
                // lineThicknessSettings*(0.5f / pixelsPerUnit),
                lineThicknessSettings * lineThicknessRegulator,
                linkColor
            );
        }
    }


    // void removeDeadCircles() {
    //     int count = m_objects->count();
    //     if (count == m_fields->lastCount) return;  // nothing added or removed
    //     m_fields->lastCount = count;

    //     std::unordered_set<GameObject*> present;
    //     for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
    //         present.insert(obj);
    //     }

    //     std::erase_if(m_fields->circles, [&](auto& pair) {
    //         if (present.contains(pair.first)) return false;
    //         pair.second->removeFromParent();
    //         return true;
    //     });
    // }

    /** adds a circle next to the given gameObject */
    // void addCircle(GameObject* obj, int numOutputs=1) {

    //     if (!obj || m_fields->circles.contains(obj)) return;

    //     auto holder = CCNode::create();
    //     auto circle = CCDrawNode::create();

    //     float CIRCLE_RADIUS = Mod::get()->getSettingValue<float>("interface-circle-radius");

    //     if (CIRCLE_RADIUS == 0) return;

    //     auto& sets = parseTriggerIDJSON();
    //     auto& triggers = sets.triggers;
    //     auto& one_output_triggers = sets.one_output_triggers;
    //     auto& two_output_triggers = sets.two_output_triggers;

    //     int OID = obj->m_objectID;

    //     if (!triggers.contains(OID)) return;

    //     if (one_output_triggers.contains(OID)){
    //         circle->drawCircle(LEFT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
    //         circle->drawCircle(RIGHT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
    //     }
    //     else if (two_output_triggers.contains(OID)){
    //         circle->drawCircle(LEFT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
    //         circle->drawCircle(RIGHT_UP_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
    //         circle->drawCircle(RIGHT_DOWN_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
    //     }


    //     holder->addChild(circle);

    //     m_objectLayer->addChild(holder, 1000);
    //     m_fields->circles[obj] = holder;
    // }

    bool needsCircle(GameObject* obj) {
        for (auto const& [name, id] : OBJ_IDS_DICT) {
            if (obj->m_objectID == id) return true;
        }
        return false;
    }

    array<vector<int>, 4> getIDsFromObject(GameObject* obj){
        
        array<vector<int>, 4> result;

        for (auto groupID : getGroupIDs(obj)){
            result[0].push_back(groupID);
        }
        
        if (isObjectCollisionBlock(obj)){
            int blockID = static_cast<EffectGameObject*>(obj)->m_itemID;
            result[1].push_back(blockID);
        }

        if (isObjectItem(obj)){
            int itemID = getItemID(obj);
            result[2].push_back(itemID);
        }

        if (isObjectTimer(obj)){
            int timerID = getItemID(obj);
            result[3].push_back(timerID);
        }

        return result;
    }

    void reindexObject(GameObject* object) {
        handleObjectDeletion(object);
        handleObjectAddition(object);

        // unordered_map<GameObject*, int> x;
        // log::info("triggerToIDMap: {}", m_fields->triggerToIDMap);
        // log::info("triggerToIDMap: {}", dumpTriggerMap());
    }

    

    vector<GameObject*> getObjectsWithID(int id, IDType idType){

        //TODO: implement this for itemID, timerID and blockID
        vector<GameObject*> result;
    
        if (idType == GROUP){
            result = getObjectsInGroup(id);
        }
       
        return result;
    }

    bool isObjectTrigger(GameObject* obj){

        auto& sets = parseTriggerIDJSON();
        auto& triggers = sets.triggers;

        return triggers.contains(obj->m_objectID);

    }

    bool isObjectTimer(GameObject* obj){
        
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

    bool isObjectItem(GameObject* obj){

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

    // void syncCircles() {
    //     int count = m_objects->count();
    //     if (count == m_fields->lastCount) return;
    //     m_fields->lastCount = count;

    //     auto& dictionaries = parseFlatSchemaJSON();
    //     auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
    //     auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

    //     std::unordered_set<GameObject*> found;
    //     for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
    //         if (!this->isObjectTrigger(obj)) continue;

    //         found.insert(obj);
    //         // this->addCircle(obj);  // does nothing if it already has one
    //     }

    //     std::erase_if(m_fields->circles, [&](auto& pair) {
    //         if (found.contains(pair.first)) return false;
    //         pair.second->removeFromParent();
    //         return true;
    //     });
    // }

    void syncCircles() {
        int count = m_objects->count();
        if (count == m_fields->lastCount) return;
        m_fields->lastCount = count;

        m_fields->triggers.clear();
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (isObjectTrigger(obj)) m_fields->triggers.push_back(obj);
        }
    }

    // void updateCircles(float) {

    //     // this->removeDeadCircles();
    //     this->syncCircles();

    //     for (auto& [obj, node] : m_fields->circles) {
    //         node->setPosition(obj->getPosition());
    //         // node->setRotationX(obj->getRotationX());
    //         // node->setRotationY(obj->getRotationY());
    //         // node->setScaleX(obj->getScaleX());
    //         // node->setScaleY(obj->getScaleY());
    //         // node->setSkewX(obj->getSkewX());
    //         // node->setSkewY(obj->getSkewY());
    //     }
    // }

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

    /** Returns the target group ID of the move trigger */
    int inspectMoveTrigger(GameObject* obj) {
        
        if (obj->m_objectID != OBJ_IDS_DICT.at("move")) return 0;

        auto trigger = typeinfo_cast<EffectGameObject*>(obj);
        if (!trigger) return 0;

        int targetGID = trigger->m_targetGroupID;
        return targetGID;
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
        editor->drawLinks(editor->m_fields->links);
    }

    bool init(LevelEditorLayer* editorLayer) {

        if (!EditorUI::init(editorLayer))
            return false;


        return true;
    }

    vector<int> getTwoOutputIDs(GameObject* obj, MyLevelEditorLayer* editor) {
        auto props = editor->getTriggerPropertyMap(obj);
        return { props[51], props[71] };
    }

    void reindexSelection(CCArray* selected) {
        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);

        // unordered_set<GameObject*> present;
        // for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        //     present.insert(obj);
        // }

        // unordered_set<GameObject*> toUpdate;
        // for (auto const& obj : m_fields->lastSelected) {
        //     toUpdate.insert(obj);
        // }

        // m_fields->lastSelected.clear();
        // for (auto obj : CCArrayExt<GameObject*>(selected)) {
        //     toUpdate.insert(obj);
        //     m_fields->lastSelected.push_back(obj);
        // }

        // for (auto obj : toUpdate) {
        //     if (present.contains(obj)){
        //         editor->reindexObject(obj);
        //         // log::info("reindexed {}", obj);
        //     } 
        //     else editor->handleObjectDeletion(obj); // deleted since last time
        // }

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
                                Link link = {obj, affectedObj, static_cast<Location>(location)};
                                editor->m_fields->links.push_back(link);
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

                        Link link = {trigger, obj, location};
                        editor->m_fields->links.push_back(link);
                    }
                }
            }
        }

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