#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include "Brain.hpp"

using namespace geode::prelude;

namespace {
    Brain brain;
    CCLabelBMFont* label = nullptr;
    bool active = false, holding = false, aiClick = false;
    int ticks = 0;

    void updateLabel() {
        if (!label) return;
        label->setString(fmt::format("Essai {}  Record {:.1f}s{}",
            brain.essais + 1, brain.record / 120.f, brain.fini ? "  FINI" : "").c_str());
    }
}

class $modify(AIPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        active = false;
        label = nullptr;
        holding = false;
        ticks = 0;
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        if (!Mod::get()->getSettingValue<bool>("enabled")) return true;

        auto key = std::hash<std::string>{}(std::string(level->m_levelName));
        brain = Brain();
        brain.init(fmt::format("memoire_{}_{}", level->m_levelID.value(), key));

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
        if (active) {
            if (ticks > 0) brain.finir(false);
            brain.nouvelEssai();
            updateLabel();
        }
        if (active && holding) {
            aiClick = true;
            this->handleButton(false, 1, true);
            aiClick = false;
        }
        holding = false;
        ticks = 0;
        PlayLayer::resetLevel();
    }

    void levelComplete() {
        if (active) {
            m_isTestMode = true;
            if (ticks > 0) brain.finir(true);
            ticks = 0;
            updateLabel();
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        active = false;
        label = nullptr;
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
            // une decision toutes les 2 etapes physiques (120 par seconde)
            if (ticks % 2 == 0) {
                bool want = brain.decide(ticks / 2);
                if (want != holding) {
                    holding = want;
                    aiClick = true;
                    this->handleButton(want, 1, true);
                    aiClick = false;
                }
            }
            ticks++;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};
