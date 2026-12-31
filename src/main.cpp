#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <string>
#include <cctype>
#include <algorithm>
#include <unordered_map>
#include "constants.hpp"
#include <utility>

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

enum Location{
    top,
    middle,
    bottom
};

struct Link{
    Ref<GameObject> source;
    Ref<GameObject> dest;
    std::string triggerName;
    bool destIsTrigger = false;
    Location sourceLocation = middle;
    int id = 0;

    std::string toString() const {
        return fmt::format("{} -> {} (type {})",
            getObjectInfo(source), getObjectInfo(dest),
            triggerName);
    }

    friend std::string format_as(Link const& link) {
        return link.toString();
    }
};

class $modify(MyLevelEditorLayer, LevelEditorLayer) {

    struct Fields {
        vector<Link> links; 
        Ref<CCDrawNode> draw;
        unordered_map<GameObject*, Ref<CCNode>> circles;
        int lastCount = -1;
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        auto allObj = getAllObjects();

        for (auto obj : allObj){
            addCircle(obj, 1);

            // log::info("is {} a trigger: {}", obj, isObjectTrigger(obj));

            // auto& sets = parseTriggerIDJSON();
            // auto& triggers = sets.triggers;
            // auto& one_output_triggers = sets.one_output_triggers;
            // auto& two_output_triggers = sets.two_output_triggers;

            // log::info("num triggers: {}", triggers.size());
            // log::info("num one_output_triggers: {}", one_output_triggers.size());
            // log::info("num two_output_triggers: {}", two_output_triggers.size());

        }

        this->schedule(schedule_selector(MyLevelEditorLayer::updateCircles));
        return true;
    }

    unordered_map<int, int> getTriggerPropertyMap(GameObject* obj) {
        
        unordered_map<int, int> propertyMap;

        if (!obj) return propertyMap;

        std::string data = obj->getSaveString(this);
        auto parts = geode::utils::string::split(data, ",");

        // log::info("--- object {} ---", obj->m_objectID);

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

        if (!m_fields->draw) {
            m_fields->draw = CCDrawNode::create();
            m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            m_objectLayer->addChild(m_fields->draw, 1000);
        }

        m_fields->draw->clear();

        float pixelsPerUnit = CCEGLView::get()->getScaleY() * m_objectLayer->getScale();
        int lineThicknessSettings = Mod::get()->getSettingValue<int>("line-thickness");
        const float lineThicknessRegulator = 0.2f;

        for (auto const& link : links) {
            if (!link.source || !link.dest) continue;

            CCPoint toPos = link.destIsTrigger \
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

            m_fields->draw->drawSegment(
                fromPos,
                toPos,
                // lineThicknessSettings*(0.5f / pixelsPerUnit),
                lineThicknessSettings * lineThicknessRegulator,
                TRIGGER_COLORS.at(link.triggerName)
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



        // // output circle(s)
        // if (numOutputs == 1){
            
        // }
        // else if (numOutputs == 2){
        //     circle->drawCircle(RIGHT_UP_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
        //     circle->drawCircle(RIGHT_DOWN_CIRCLE_POS, CIRCLE_RADIUS, WHITE, 0.5f, BLACK, 10);
        // }
        // else if (numOutputs > 3 || numOutputs < 0){
        //     log::error("Error, invalid number of outputs");
        // }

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

    bool isObjectTrigger(GameObject* obj){

        auto& sets = parseTriggerIDJSON();
        auto& triggers = sets.triggers;

        return triggers.contains(obj->m_objectID);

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


    bool init(LevelEditorLayer* editorLayer) {

        if (!EditorUI::init(editorLayer))
            return false;


        return true;
    }

    void updateButtons() {

        EditorUI::updateButtons();

        auto selected = this->getSelectedObjects();
        if (!selected) return;


        processSelectedObjects(selected);
        
    }

    /** returns a vector of group IDs affected by this object if it is a trigger */
    vector<int> getAffectedIDs(GameObject* obj, MyLevelEditorLayer* editor){

        vector<int> affectedProperties;
        vector<int> affectedIDs;

        int OID = obj->m_objectID;
        auto OID_key = to_string(OID);

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        if (!ID_TO_TRIGGER_NAME_DICT.contains(OID_key)) {
            return affectedIDs;
        }

        auto triggerNameResult = ID_TO_TRIGGER_NAME_DICT[OID_key].asString();

        if (!triggerNameResult.ok()) return affectedIDs;

        std::string triggerName = triggerNameResult.unwrap();
        auto const& fields = TRIGGER_INFO_DICT[triggerName];

        // process the special Advanced Random trigger
        if (triggerName == "AdvancedRandomTrigger"){
            auto advRandomTrigger = typeinfo_cast<ChanceTriggerGameObject*>(obj);
            for (auto const& entry : advRandomTrigger->m_chanceObjects) {
                affectedIDs.push_back(entry.m_groupID);
            }
            return affectedIDs;
        }

        for (auto& field : fields["fields"]) {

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

        auto propertyMap = editor->getTriggerPropertyMap(obj);

        for (auto property : affectedProperties){
            affectedIDs.push_back(propertyMap[property]);
        }

        return affectedIDs;
    }


    /** adds a link from a given trigger to all objects it affects */
    void processOneOutputTrigger(GameObject* obj, MyLevelEditorLayer* editor,
    matjson::Value const& ID_TO_TRIGGER_NAME_DICT, bool useRelevant=false, unordered_set<int> relevantIDs={},
    unordered_set<GameObject*> relevantObjects={}){

        auto OID = obj->m_objectID;
        auto OID_key = to_string(OID);

        auto affectedIDs = getAffectedIDs(obj, editor);

        for (auto ID : affectedIDs){

            auto affectedObjs = editor->getObjectsInGroup(ID);
            std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrapOr("unknown");

            if (triggerName == "unknown") continue;

            for (auto affectedObj : affectedObjs)
            {
                if (useRelevant && 
                    (!relevantIDs.contains(ID) || !relevantObjects.contains(affectedObj))) continue;

                Link link = {obj, affectedObj, triggerName, 
                    editor->isObjectTrigger(affectedObj), middle, ID};
                editor->m_fields->links.push_back(link);
            }   
    
        } 
    }

    /** adds a link from a given trigger to all objects it affects for two-output triggers*/
    void processTwoOutputTrigger(GameObject* obj, MyLevelEditorLayer* editor,
    matjson::Value const& ID_TO_TRIGGER_NAME_DICT, bool useRelevant=false, unordered_set<int> relevantIDs={},
    unordered_set<GameObject*> relevantObjects={}){
    
        if (!obj) return;

        auto OID = obj->m_objectID;
        auto OID_key = to_string(OID);

        // auto affectedIDs = getAffectedIDs(obj, editor);
        std::string save = obj->getSaveString(m_editorLayer);
        auto parts = geode::utils::string::split(save, ",");
        
        const int topPropertyID = 51;
        const int bottomPropertyID = 71;

        array<int, 2> propertyIDs = {topPropertyID, bottomPropertyID};
        array<int, 2> affectedGroupIDs = {0, 0};

        // grab the group IDs corresponding to top and bottom respectively
        for (int propertyIDIndex = 0; propertyIDIndex < propertyIDs.size(); propertyIDIndex++){

            for (size_t i = 0; i + 1 < parts.size(); i += 2) {
                if (parts[i] == std::to_string(propertyIDs[propertyIDIndex])){
                    std::string val = parts[i + 1];
                    auto groupIDResult = geode::utils::numFromString<int>(val);

                    if (groupIDResult.ok()){
                        affectedGroupIDs[propertyIDIndex] = groupIDResult.unwrap();
                    }
                }
            }
        }

        for (int affectedGroupIDIndex = 0; affectedGroupIDIndex < affectedGroupIDs.size(); affectedGroupIDIndex++){

            int groupID = affectedGroupIDs[affectedGroupIDIndex];

            auto affectedObjs = editor->getObjectsInGroup(groupID);
            std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrapOr("unknown");

            if (triggerName == "unknown") continue;

            for (auto affectedObj : affectedObjs)
            {
                Location location = affectedGroupIDIndex==0 ? top : bottom;

                if (useRelevant && 
                    (!relevantIDs.contains(groupID) || !relevantObjects.contains(affectedObj))) continue;
     
                Link link = {obj, affectedObj, triggerName, 
                editor->isObjectTrigger(affectedObj), location,
                groupID};
                editor->m_fields->links.push_back(link);
            }   
        }
        
    }

    void processSelectedObjects(CCArray* selected){

        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);   
        editor->m_fields->links.clear(); 

        auto& dictionaries = parseFlatSchemaJSON();
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        auto& sets = parseTriggerIDJSON();
        auto& triggers = sets.triggers;
        auto& one_output_triggers = sets.one_output_triggers;
        auto& two_output_triggers = sets.two_output_triggers;

        unordered_set<int> affectedGIDs;
        unordered_set<GameObject*> selectedSet;

        // process selected objects
        for (auto obj : CCArrayExt<GameObject*>(selected)) {

            selectedSet.insert(obj);

            auto OID = obj->m_objectID;

            // process triggers
            if (triggers.contains(OID)){
                
                if (!two_output_triggers.contains(OID)){
                    processOneOutputTrigger(obj, editor, ID_TO_TRIGGER_NAME_DICT);
                }
                else{
                    processTwoOutputTrigger(obj, editor, ID_TO_TRIGGER_NAME_DICT);
                }   
            }
            
            if (obj->m_groups){
                for (int i=0; i<obj->m_groupCount; i++){
                    affectedGIDs.insert(obj->m_groups->at(i));   
                }
            }
        }
        
        // scan every object and if the object is a trigger, link all objects affected by it
        for (auto obj : editor->getAllObjects()){
            if (editor->isObjectTrigger(obj)){

                if (!two_output_triggers.contains(obj->m_objectID)){
                    processOneOutputTrigger(obj, editor, ID_TO_TRIGGER_NAME_DICT, 
                        true, affectedGIDs, selectedSet);
                }
                else{
                    processTwoOutputTrigger(obj, editor, 
                        ID_TO_TRIGGER_NAME_DICT, true, affectedGIDs, 
                        selectedSet);
                } 

                // auto OID = obj->m_objectID;
                // auto OID_key = to_string(OID);

                // std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key]
                // .asString().unwrapOr("unknown");
                // if (triggerName == "unknown") continue;
                
                // auto GIDAffectedByTrigger = getAffectedIDs(obj, editor);

                // for (auto GID : GIDAffectedByTrigger){
                //     if (affectedGIDs.contains(GID)){

                //         auto allObjectsOfGID = editor->getObjectsInGroup(GID);

                //         for (auto affectedObj : allObjectsOfGID){

                //             if (!selectedSet.contains(affectedObj)) continue;

                //             Link link = {obj, affectedObj, triggerName,
                //             editor->isObjectTrigger(affectedObj), middle, GID};
                //             editor->m_fields->links.push_back(link);
                //         }
                //     }
                // }

            }
        }

        editor->drawLinks(editor->m_fields->links);
    }
};