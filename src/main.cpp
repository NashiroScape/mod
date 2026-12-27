#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include "Brain.hpp"

using namespace geode::prelude;

namespace {
    Evolution evo;
    std::vector<Ref<GameObject>> objects;
    CCLabelBMFont* label = nullptr;
    bool active = false, holding = false, aiClick = false;
    int ticks = 0;
    float maxX = 0.f;

    void updateLabel() {
        if (!label) return;
        label->setString(fmt::format("Gen {}  Essai {}/{}  Record {:.0f}",
            evo.generation, evo.current + 1, evo.pop.size(), evo.best.fit).c_str());
    }

    bool isHazard(GameObject* o) {
        return o->m_objectType == GameObjectType::Hazard
            || o->m_objectType == GameObjectType::AnimatedHazard;
    }

    Inputs observe(PlayerObject* p) {
        Inputs in{};
        float x = p->getPositionX(), y = p->getPositionY();
        auto it = std::lower_bound(objects.begin(), objects.end(), x - 15.f,
            [](auto const& o, float v) { return o->getPositionX() < v; });
        int n = 0;
        for (; it != objects.end() && n < 4; ++it) {
            GameObject* o = *it;
            float dx = o->getPositionX() - x, dy = o->getPositionY() - y;
            if (dx > 450.f) break;
            if (std::abs(dy) > 180.f) continue;
            in[n * 4] = 1.f - dx / 450.f;
            in[n * 4 + 1] = dy / 90.f;
            in[n * 4 + 2] = isHazard(o) ? 1.f : 0.f;
            in[n * 4 + 3] = isHazard(o) ? 0.f : 1.f;
            n++;
        }
        in[16] = static_cast<float>(p->m_yVelocity) / 15.f;
        in[17] = p->m_isOnGround ? 1.f : 0.f;
        in[18] = p->m_isUpsideDown ? -1.f : 1.f;
        in[19] = (p->m_isShip || p->m_isBird || p->m_isDart || p->m_isSwing) ? 1.f : 0.f;
        // reperes de position : aident a memoriser le niveau
        in[20] = std::sin(x / 50.f);
        in[21] = std::sin(x / 137.f);
        in[22] = std::sin(x / 350.f);
        in[23] = std::sin(x / 900.f);
        return in;
    }
}

class $modify(AIPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        active = false;
        label = nullptr;
        objects.clear();
        holding = false;
        ticks = 0;
        maxX = 0.f;
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        if (!Mod::get()->getSettingValue<bool>("enabled")) return true;

        auto key = std::hash<std::string>{}(std::string(level->m_levelName));
        evo = Evolution();
        evo.init(static_cast<int>(Mod::get()->getSettingValue<int64_t>("population")),
            Mod::get()->getSaveDir() /
                fmt::format("{}_{}.txt", level->m_levelID.value(), key));

        label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setScale(.35f);
        auto size = CCDirector::get()->getWinSize();
        label->setPosition({size.width / 2, size.height - 25.f});
        this->addChild(label, 1000);
        // mode test : aucune progression envoyee avec l'IA
        m_isTestMode = true;
        active = true;
        updateLabel();
        return true;
    }

    void resetLevel() {
        if (active && ticks > 0) {
            evo.finish(maxX);
            updateLabel();
        }
        if (active && holding) {
            aiClick = true;
            this->handleButton(false, 1, true);
            aiClick = false;
        }
        holding = false;
        ticks = 0;
        maxX = 0.f;
        PlayLayer::resetLevel();
    }

    void levelComplete() {
        if (active) {
            m_isTestMode = true;
            evo.finish(maxX + 100000.f);
            ticks = 0;
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        active = false;
        label = nullptr;
        objects.clear();
        PlayLayer::onQuit();
    }
};

class $modify(AIGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        // ignore les clics humains pendant que l'IA joue
        if (active && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this && !aiClick) return;
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto pl = PlayLayer::get();
        if (active && !isHalfTick && static_cast<GJBaseGameLayer*>(pl) == this && m_player1 && !m_player1->m_isDead) {
            if (objects.empty()) {
                for (auto o : CCArrayExt<GameObject*>(pl->m_objects)) {
                    if (isHazard(o) || o->m_objectType == GameObjectType::Solid
                        || o->m_objectType == GameObjectType::Slope)
                        objects.emplace_back(o);
                }
                std::sort(objects.begin(), objects.end(), [](auto const& a, auto const& b) {
                    return a->getPositionX() < b->getPositionX();
                });
            }
            maxX = std::max(maxX, m_player1->getPositionX());
            // une decision toutes les 4 etapes physiques (60 par seconde)
            if (ticks++ % 4 == 0) {
                bool want = evo.pop[evo.current].decide(observe(m_player1));
                if (want != holding) {
                    holding = want;
                    aiClick = true;
                    this->handleButton(want, 1, true);
                    aiClick = false;
                }
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};
