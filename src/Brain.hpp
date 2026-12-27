#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <Geode/loader/Mod.hpp>
#include <sstream>
#include <string>
#include <random>
#include <vector>

constexpr int NB_ENTREES = 24, NB_CACHES = 10;
constexpr int GENES = NB_ENTREES * NB_CACHES + NB_CACHES + 1;
using Inputs = std::array<float, NB_ENTREES>;

struct Genome {
    std::vector<float> w = std::vector<float>(GENES, 0.f);
    float fit = 0.f;

    bool decide(Inputs const& in) const {
        float out = w[GENES - 1];
        for (int h = 0; h < NB_CACHES; h++) {
            float s = 0.f;
            for (int i = 0; i < NB_ENTREES; i++) s += in[i] * w[h * NB_ENTREES + i];
            out += std::tanh(s) * w[NB_ENTREES * NB_CACHES + h];
        }
        return out > 0.f;
    }
};

struct Evolution {
    std::vector<Genome> pop;
    Genome best;
    int current = 0, generation = 1;
    std::mt19937 rng{std::random_device{}()};
    std::string cle;

    float gauss(float s) { return std::normal_distribution<float>(0.f, s)(rng); }

    void mutate(Genome& g, float rate, float strength) {
        std::uniform_real_distribution<float> u(0.f, 1.f);
        for (auto& v : g.w)
            if (u(rng) < rate) v += gauss(strength);
    }

    void init(int size, std::string nom) {
        cle = std::move(nom);
        pop.assign(size, {});
        for (auto& g : pop) {
            for (auto& v : g.w) v = gauss(1.f);
            g.w[GENES - 1] = -1.f;
        }
        best = pop[0];
        best.fit = 0.f;
        std::istringstream f(geode::Mod::get()->getSavedValue<std::string>(cle, ""));
        Genome saved;
        if (f >> saved.fit) {
            for (auto& v : saved.w) f >> v;
            if (f) {
                best = saved;
                pop[0] = saved;
                for (int i = 1; i < size / 2; i++) {
                    pop[i] = saved;
                    mutate(pop[i], .1f, .5f);
                }
            }
        }
    }

    void finish(float fit) {
        auto& g = pop[current];
        g.fit = fit;
        if (fit > best.fit) {
            best = g;
            std::ostringstream f;
            f << best.fit << '\n';
            for (auto v : best.w) f << v << ' ';
            geode::Mod::get()->setSavedValue<std::string>(cle, f.str());
        }
        if (++current >= static_cast<int>(pop.size())) breed();
    }

    void breed() {
        std::sort(pop.begin(), pop.end(),
            [](auto const& a, auto const& b) { return a.fit > b.fit; });
        std::uniform_int_distribution<size_t> pick(0, pop.size() - 1);
        auto parent = [&]() -> Genome const& {
            // index le plus petit = meilleur score
            return pop[std::min({pick(rng), pick(rng), pick(rng)})];
        };
        std::vector<Genome> next{best};
        for (int i = 0; i < 3; i++) next.push_back(pop[i]);
        while (next.size() < pop.size()) {
            Genome child = parent();
            Genome const& other = parent();
            for (int i = 0; i < GENES; i++)
                if (rng() & 1) child.w[i] = other.w[i];
            mutate(child, .08f, .6f);
            next.push_back(std::move(child));
        }
        pop = std::move(next);
        current = 0;
        generation++;
    }
};
