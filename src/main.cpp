#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    struct Fields {
        Ref<CCDrawNode> draw;
        Ref<GameObject> a;
        Ref<GameObject> b;
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        m_fields->draw = CCDrawNode::create();
        m_fields->draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        m_objectLayer->addChild(m_fields->draw, 1000);

        // connect the first two objects
        if (m_objects->count() >= 2) {
            m_fields->a = static_cast<GameObject*>(m_objects->objectAtIndex(0));
            m_fields->b = static_cast<GameObject*>(m_objects->objectAtIndex(1));
        }

        this->schedule(schedule_selector(MyLevelEditorLayer::updateLine));

        return true;
    }


    void updateLine(float dt) {
        auto draw = m_fields->draw;
        draw->clear();

        GameObject* a = m_fields->a;
        GameObject* b = m_fields->b;

        // don't draw if either is unset or deleted
        if (!a || !b) return;
        if (!m_objects->containsObject(a) || !m_objects->containsObject(b)) return;

        float pixelsPerUnit = CCEGLView::get()->getScaleY() * m_objectLayer->getScale();

        draw->drawSegment(
            a->getPosition(),
            b->getPosition(),
            0.5f / pixelsPerUnit,
            {1.f, 0.f, 0.f, 1.f}
        );
    }
};