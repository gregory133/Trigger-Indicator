#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <string>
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



struct Link{
    Ref<GameObject> source;
    Ref<GameObject> dest;
    LinkType linkType;

    std::string toString() const {
        return fmt::format("{} -> {} (type {})",
            getObjectInfo(source), getObjectInfo(dest),
            static_cast<int>(linkType));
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
            int property =  stoi(parts[i]);
            int value = stoi(parts[i+1]);

            propertyMap[property] = value;

            // log::info("property {} = {}", parts[i], parts[i + 1]);
        }

        return propertyMap;
    }


    

    void drawLinks(std::vector<Link> const& links) {

        if (!m_fields->draw) {
            m_fields->draw = CCDrawNode::create();
            m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            m_objectLayer->addChild(m_fields->draw, 1000);
        }

        m_fields->draw->clear();

        float pixelsPerUnit = CCEGLView::get()->getScaleY() * m_objectLayer->getScale();

        for (auto const& link : links) {
            if (!link.source || !link.dest) continue;

            m_fields->draw->drawSegment(
                link.source->getPosition(),
                link.dest->getPosition(),
                0.5f / pixelsPerUnit,
                LINKTYPE_TO_COLOR_DICT.at(link.linkType)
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

        std::string triggerName = ID_TO_TRIGGER_NAME_DICT[OID_key].asString().unwrap();
        auto fields = TRIGGER_INFO_DICT[triggerName];

        for (auto& field : fields["fields"]) {

            auto type = field["type"].asString();

            if (type && (type.unwrap() == "GroupOrControlID" ||
                        type.unwrap() == "GroupID")) {

                auto id = field["id"].asInt();

                if (id) {
                    affectedProperties.push_back(id.unwrap());
                }
            }
        }

        auto propertyMap = editor->getTriggerPropertyMap(obj);

        for (auto property : affectedProperties){
            affectedIDs.push_back(propertyMap[property]);
        }

        log::info("affected IDs: {}", affectedIDs);
        return affectedIDs;
    }

    void processSelectedObjects(CCArray* selected){

        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);   
        editor->m_fields->links.clear(); 

        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            // log::info("{}", getObjectInfo(obj));

            auto affectedIDs = getAffectedIDs(obj, editor);

            log::info("affected ids: {}", affectedIDs);

            for (auto ID : affectedIDs){

                auto affectedObjs = editor->getObjectsInGroup(ID);

                for (auto affectedObj : affectedObjs)
                {
                    Link link = {obj, affectedObj, LinkType::move};
                    editor->m_fields->links.push_back(link);
                }   
        
            } 
        }
        
        editor->drawLinks(editor->m_fields->links);
        // log::info("{}", editor->m_fields->links);
    }
};