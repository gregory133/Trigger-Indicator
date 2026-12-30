#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <string>
#include <cctype>
#include <algorithm>
#include <unordered_map>
#include "Constants.hpp"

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

struct Link{
    Ref<GameObject> source;
    Ref<GameObject> dest;
    std::string triggerName;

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
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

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

        for (auto const& link : links) {
            if (!link.source || !link.dest) continue;

            m_fields->draw->drawSegment(
                link.source->getPosition(),
                link.dest->getPosition(),
                lineThicknessSettings*(0.5f / pixelsPerUnit),
                TRIGGER_COLORS.at(link.triggerName)
            );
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

        log::info("{} objects selected", selected->count());

        processSelectedObjects(selected);
        
    }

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

        // log::info("trigger name: {}", triggerName);
        // log::info("fields name: {}", fields);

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

        // log::info("affected IDs: {}", affectedIDs);
        return affectedIDs;
    }
    
    bool isObjectTrigger(GameObject* obj, matjson::Value const& ID_TO_TRIGGER_NAME_DICT){

        auto OID = obj->m_objectID;
        auto OID_key = to_string(OID);

        return ID_TO_TRIGGER_NAME_DICT.contains(OID_key);
    }

    /** adds a link from a given trigger to all objects it affects */
    void processTrigger(GameObject* obj, MyLevelEditorLayer* editor,
    matjson::Value const& ID_TO_TRIGGER_NAME_DICT){

        auto OID = obj->m_objectID;
        auto OID_key = to_string(OID);

        auto affectedIDs = getAffectedIDs(obj, editor);

        // log::info("affected ids: {}", affectedIDs);

        for (auto ID : affectedIDs){

            auto affectedObjs = editor->getObjectsInGroup(ID);
            std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrapOr("unknown");

            if (triggerName == "unknown") continue;

            for (auto affectedObj : affectedObjs)
            {
                Link link = {obj, affectedObj, triggerName};
                editor->m_fields->links.push_back(link);
            }   
    
        } 
    }

    void processSelectedObjects(CCArray* selected){

        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);   
        editor->m_fields->links.clear(); 

        auto& dictionaries = parseFlatSchemaJSON();
        auto& TRIGGER_INFO_DICT = dictionaries.TRIGGER_INFO_DICT;
        auto& ID_TO_TRIGGER_NAME_DICT = dictionaries.ID_TO_TRIGGER_NAME_DICT;

        set<int> affectedGIDs;
        set<GameObject*> selectedSet;

        // process selected objects
        for (auto obj : CCArrayExt<GameObject*>(selected)) {

            selectedSet.insert(obj);

            if (isObjectTrigger(obj, ID_TO_TRIGGER_NAME_DICT)){
                processTrigger(obj, editor, ID_TO_TRIGGER_NAME_DICT);
            }
            
            if (obj->m_groups){
                for (int i=0; i<obj->m_groupCount; i++){
                    affectedGIDs.insert(obj->m_groups->at(i));   
                }
            }
        }
        
        // scan every object and if the object is a trigger, link all objects affected by it
        for (auto obj : editor->getAllObjects()){
            if (isObjectTrigger(obj, ID_TO_TRIGGER_NAME_DICT)){

                auto OID = obj->m_objectID;
                auto OID_key = to_string(OID);

                std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key]
                .asString().unwrapOr("unknown");
                if (triggerName == "unknown") continue;
                
                auto GIDAffectedByTrigger = getAffectedIDs(obj, editor);

                for (auto GID : GIDAffectedByTrigger){
                    if (affectedGIDs.contains(GID)){

                        auto allObjectsOfGID = editor->getObjectsInGroup(GID);

                        for (auto affectedObj : allObjectsOfGID){

                            if (!selectedSet.contains(affectedObj)) continue;

                            Link link = {obj, affectedObj, triggerName};
                            editor->m_fields->links.push_back(link);
                        }
                    }
                }

            }
        }


        editor->drawLinks(editor->m_fields->links);
        // log::info("{}", editor->m_fields->links);
    }
};