#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <vector>
#include <string>
#include <algorithm>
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

        // auto moveTriggers = getObjectsOfObjectID(OBJ_IDS_DICT.at("move"));
        
        // for (auto obj : moveTriggers){
        //     log::info("{}", getObjectInfo(obj));
        // }


        // for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
        //     auto pos = obj->getPosition();
        //     // log::info("ID {} ({},{})", obj->m_objectID, pos.x, pos.y);
        //     log::info("Object {} : {}", getObjectInfo(obj), getGroupIDs(obj));
        // }

        // for (int gid=1; gid<10; gid++)
        // {
        //     log::info("objects in group id {}: {}", gid, 
        //         gameObjectVectorToString(getObjectsInGroup(gid)));
        // }
        

        // log::info("move trigger id: {}", OBJ_IDS_DICT.at("move"));
        
        // m_fields->draw = CCDrawNode::create();
        // m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        // m_objectLayer->addChild(m_fields->draw, 1000);

        // // connect the first two objects
        // if (m_objects->count() >= 2) {
        //     m_fields->a = static_cast<GameObject*>(m_objects->objectAtIndex(0));
        //     m_fields->b = static_cast<GameObject*>(m_objects->objectAtIndex(1));
        // }

        // this->schedule(schedule_selector(MyLevelEditorLayer::updateLine));

        return true;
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

            // if (!m_objects->containsObject(link.source) ||
            //     !m_objects->containsObject(link.dest)) continue;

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

    void updateButtons() {

        EditorUI::updateButtons();

        auto selected = this->getSelectedObjects();
        if (!selected) return;

        log::info("{} objects selected", selected->count());

        processSelectedObjects(selected);
        
    }

    void processSelectedObjects(CCArray* selected){

        auto editor = static_cast<MyLevelEditorLayer*>(m_editorLayer);   
        editor->m_fields->links.clear(); 

        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            log::info("{}", getObjectInfo(obj));
            int OID = obj->m_objectID;

            if (OID == OBJ_IDS_DICT.at("move"))
            {
                int targetGID = editor->inspectMoveTrigger(obj);
                auto affectedObjs = editor->getObjectsInGroup(targetGID);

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