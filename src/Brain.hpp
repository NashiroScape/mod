#pragma once
#include <Geode/loader/Mod.hpp>
#include <algorithm>
#include <random>
#include <sstream>
#include <string>

// Memoire d'entrees : '1' = bouton maintenu, '0' = relache (une case par pas)
struct Brain {
    std::string best, run, cle;
    int record = 0, essais = 0, echecs = 0;
    int coupe = 0;
    float proba = .08f;
    bool fini = false, held = false;
    std::mt19937 rng{std::random_device{}()};

    int hasard(int a, int b) {
        return std::uniform_int_distribution<int>(a, b)(rng);
    }

    void init(std::string nom) {
        cle = std::move(nom);
        std::istringstream f(geode::Mod::get()->getSavedValue<std::string>(cle, ""));
        if (!(f >> record >> essais >> fini >> best)) {
            record = essais = 0;
            fini = false;
            best.clear();
        }
        nouvelEssai();
    }

    void nouvelEssai() {
        run.clear();
        held = false;
        if (fini) {
            coupe = static_cast<int>(best.size());
            return;
        }
        // revient un peu avant la mort ; de plus en plus loin si elle bloque
        int recul = hasard(4, 40 + std::min(echecs / 2, 400));
        if (echecs > 100 && hasard(0, 19) == 0) recul = hasard(1, record + 1);
        coupe = std::max(0, static_cast<int>(best.size()) - recul);
        constexpr float choix[] = {.02f, .05f, .12f, .25f};
        proba = choix[hasard(0, 3)];
    }

    bool decide(int pas) {
        if (pas < coupe) held = best[pas] == '1';
        else if (std::uniform_real_distribution<float>(0.f, 1.f)(rng) < proba) held = !held;
        run.push_back(held ? '1' : '0');
        return held;
    }

    void sauver() {
        std::ostringstream f;
        f << record << ' ' << essais << ' ' << fini << ' ' << (best.empty() ? "0" : best);
        geode::Mod::get()->setSavedValue<std::string>(cle, f.str());
    }

    void finir(bool gagne) {
        essais++;
        int score = static_cast<int>(run.size());
        if (gagne) {
            fini = true;
            record = score;
            best = run;
        } else if (!fini && score >= record) {
            if (score > record + 1) echecs = 0;
            else echecs++;
            record = score;
            best = run;
        } else {
            echecs++;
        }
        sauver();
    }
};
