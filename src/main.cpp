#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <array>
#include <string>
#include <cctype>
#include <algorithm>
#include <unordered_map>
#include "constants.hpp"
#include <Geode/modify/SetupTriggerPopup.hpp>

using namespace geode::prelude;
using namespace std;
using namespace constants;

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
        unordered_map<GameObject*, Ref<CCNode>> circles;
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
            addCircle(obj, 1);

        }

        this->schedule(schedule_selector(MyLevelEditorLayer::updateCircles));
        return true;
    }

    array<vector<ObjIDLoc>, 4> getObjectsAffectedByTrigger(GameObject* trigger){

        array<vector<ObjIDLoc>, 4> result;

        //TODO: implement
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
                    auto obj = trio.obj;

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

            cocos2d::ccColor4F linkColor = WHITE;
            std::string triggerName = ID_TO_TRIGGER_NAME_DICT[link.source->m_objectID].asString().unwrapOr("unknown");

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


    void removeDeadCircles() {
        int count = m_objects->count();
        if (count == m_fields->lastCount) return;  // nothing added or removed
        m_fields->lastCount = count;

        std::unordered_set<GameObject*> present;
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            present.insert(obj);
        }

        std::erase_if(m_fields->circles, [&](auto& pair) {
            if (present.contains(pair.first)) return false;
            pair.second->removeFromParent();
            return true;
        });
    }

    /** adds a circle next to the given gameObject */
    void addCircle(GameObject* obj, int numOutputs=1) {

        if (!obj || m_fields->circles.contains(obj)) return;

        auto holder = CCNode::create();
        auto circle = CCDrawNode::create();

        float CIRCLE_RADIUS = Mod::get()->getSettingValue<float>("interface-circle-radius");

        if (CIRCLE_RADIUS == 0) return;

        auto& sets = parseTriggerIDJSON();
        auto& triggers = sets.triggers;
        auto& one_output_triggers = sets.one_output_triggers;
        auto& two_output_triggers = sets.two_output_triggers;

        int OID = obj->m_objectID;

        if (!triggers.contains(OID)) return;

        if (one_output_triggers.contains(OID)){
            circle->drawCircle(LEFT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
            circle->drawCircle(RIGHT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
        }
        else if (two_output_triggers.contains(OID)){
            circle->drawCircle(LEFT_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
            circle->drawCircle(RIGHT_UP_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
            circle->drawCircle(RIGHT_DOWN_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
        }


        holder->addChild(circle);

        m_objectLayer->addChild(holder, 1000);
        m_fields->circles[obj] = holder;
    }

    bool needsCircle(GameObject* obj) {
        for (auto const& [name, id] : OBJ_IDS_DICT) {
            if (obj->m_objectID == id) return true;
        }
        return false;
    }

    array<vector<int>, 4> getIDsFromObject(GameObject* obj){
        
        array<vector<int>, 4> result;
        //TODO: implement
        return result;
    }

    vector<GameObject*> getObjectsWithID(int id, IDType idType){

        vector<GameObject*> result;
        //TODO: implement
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

        if (mainTime  || points || attempts) return false;

        return (!timeCounter);
    }

    /** returns the item ID if the given object is a counter or timer , or -1 otherwise*/
    int getItemID(GameObject* obj){
        if (!obj || obj->m_objectID != COUNTER_OID) return -1;
        auto counter = static_cast<LabelGameObject*>(obj);

        return counter->m_itemID;
    }

    void syncCircles() {
        int count = m_objects->count();
        if (count == m_fields->lastCount) return;
        m_fields->lastCount = count;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        std::unordered_set<GameObject*> found;
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!this->isObjectTrigger(obj)) continue;

            found.insert(obj);
            this->addCircle(obj);  // does nothing if it already has one
        }

        std::erase_if(m_fields->circles, [&](auto& pair) {
            if (found.contains(pair.first)) return false;
            pair.second->removeFromParent();
            return true;
        });
    }

    void updateCircles(float) {

        // this->removeDeadCircles();
        this->syncCircles();

        for (auto& [obj, node] : m_fields->circles) {
            node->setPosition(obj->getPosition());
            // node->setRotationX(obj->getRotationX());
            // node->setRotationY(obj->getRotationY());
            // node->setScaleX(obj->getScaleX());
            // node->setScaleY(obj->getScaleY());
            // node->setSkewX(obj->getSkewX());
            // node->setSkewY(obj->getSkewY());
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
    };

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

    void updateButtons() {

        EditorUI::updateButtons();

        auto selected = this->getSelectedObjects();
        if (!selected) return;

        processSelectObjects(selected);
        
    }

    /** returns a vector of group IDs affected by this object if it is a trigger */
    // vector<int> getAffectedIDs(GameObject* obj, MyLevelEditorLayer* editor){

    //     vector<int> affectedProperties;
    //     vector<int> affectedIDs;

    //     int OID = obj->m_objectID;
    //     auto OID_key = to_string(OID);

    //     auto& dictionaries = parseFlatSchemaJSON();
    //     auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
    //     auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

    //     if (!ID_TO_TRIGGER_NAME_DICT.contains(OID_key)) {
    //         return affectedIDs;
    //     }

    //     auto triggerNameResult = ID_TO_TRIGGER_NAME_DICT[OID_key].asString();

    //     if (!triggerNameResult.ok()) return affectedIDs;

    //     std::string triggerName = triggerNameResult.unwrap();
    //     auto const& fields = TRIGGER_INFO_DICT[triggerName];

    //     // process the special Advanced Random trigger
    //     if (triggerName == "AdvancedRandomTrigger"){
    //         auto advRandomTrigger = typeinfo_cast<ChanceTriggerGameObject*>(obj);
    //         for (auto const& entry : advRandomTrigger->m_chanceObjects) {
    //             affectedIDs.push_back(entry.m_groupID);
    //         }
    //         return affectedIDs;
    //     }

    //     for (auto& field : fields["fields"]) {

    //         auto type = field["type"].asString();

    //         if (type.ok() && 
    //             (type.unwrap() == "GroupOrControlID" || type.unwrap() == "ColorOrGroupID" ||
    //                 type.unwrap() == "GroupID")) {

    //             auto id = field["id"].asInt();

    //             if (id.ok()) {
    //                 affectedProperties.push_back(id.unwrap());
    //             }
    //         }
    //     }

    //     auto propertyMap = editor->getTriggerPropertyMap(obj);

    //     for (auto property : affectedProperties){
    //         affectedIDs.push_back(propertyMap[property]);
    //     }

    //     return affectedIDs;
    // }

    bool isObjectCollisionBlock(GameObject* obj){
        
        if (!obj) return false;
        
        return (obj->m_objectID == COLLISION_BLOCK_OID);
    }

    /** adds a link from a given trigger to all objects it affects */
    // void processOneOutputTrigger(GameObject* obj, MyLevelEditorLayer* editor,
    // matjson::Value const& ID_TO_TRIGGER_NAME_DICT, bool useRelevant=false, const unordered_set<int>& relevantIDs={},
    // const unordered_set<GameObject*>& relevantObjects={}){

    //     auto OID = obj->m_objectID;
    //     auto OID_key = to_string(OID);

    //     // auto affectedIDs = getAffectedIDs(obj, editor);
    //     const auto& affectedIDs = cachedIDs(obj, editor);

    //     for (auto ID : affectedIDs){

    //         auto affectedObjs = editor->getObjectsInGroup(ID);
    //         std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrapOr("unknown");

    //         if (triggerName == "unknown") continue;

    //         for (auto affectedObj : affectedObjs)
    //         {
    //             if (useRelevant && 
    //                 (!relevantIDs.contains(ID) || !relevantObjects.contains(affectedObj))) continue;

    //             Link link = {obj, affectedObj, triggerName, middle};
    //             editor->m_fields->links.push_back(link);
    //         }   
    
    //     } 
    // }

    // /** adds a link from a given trigger to all objects it affects for two-output triggers*/
    // void processTwoOutputTrigger(GameObject* obj, MyLevelEditorLayer* editor,
    // matjson::Value const& ID_TO_TRIGGER_NAME_DICT, bool useRelevant=false, 
    // const unordered_set<int>& relevantIDs={},
    // const unordered_set<GameObject*>& relevantObjects={}){
    
    //     if (!obj) return;

    //     auto OID = obj->m_objectID;
    //     auto OID_key = to_string(OID);

    //     auto const& affectedGroupIDs = cachedIDs(obj, editor);

    //     for (int affectedGroupIDIndex = 0; affectedGroupIDIndex < affectedGroupIDs.size(); affectedGroupIDIndex++){

    //         int groupID = affectedGroupIDs[affectedGroupIDIndex];

    //         auto affectedObjs = editor->getObjectsInGroup(groupID);
    //         std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrapOr("unknown");

    //         if (triggerName == "unknown") continue;

    //         for (auto affectedObj : affectedObjs)
    //         {
    //             Location location = affectedGroupIDIndex==0 ? top : bottom;

    //             if (useRelevant && 
    //                 (!relevantIDs.contains(groupID) || !relevantObjects.contains(affectedObj))) continue;
     
    //             Link link = {obj, affectedObj, triggerName, location};
    //             editor->m_fields->links.push_back(link);
    //         }   
    //     }
        
    // }

   

    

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
            else{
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