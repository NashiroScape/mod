#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

constexpr int IN = 24, HID = 10;
constexpr int GENES = IN * HID + HID + 1;
using Inputs = std::array<float, IN>;

struct Genome {
    std::vector<float> w = std::vector<float>(GENES, 0.f);
    float fit = 0.f;

    bool decide(Inputs const& in) const {
        float out = w[GENES - 1];
        for (int h = 0; h < HID; h++) {
            float s = 0.f;
            for (int i = 0; i < IN; i++) s += in[i] * w[h * IN + i];
            out += std::tanh(s) * w[IN * HID + h];
        }
        return out > 0.f;
    }
};

struct Evolution {
    std::vector<Genome> pop;
    Genome best;
    int current = 0, generation = 1;
    std::mt19937 rng{std::random_device{}()};
    std::filesystem::path file;

    float gauss(float s) { return std::normal_distribution<float>(0.f, s)(rng); }

    void mutate(Genome& g, float rate, float strength) {
        std::uniform_real_distribution<float> u(0.f, 1.f);
        for (auto& v : g.w)
            if (u(rng) < rate) v += gauss(strength);
    }

    void init(int size, std::filesystem::path path) {
        file = std::move(path);
        pop.assign(size, {});
        for (auto& g : pop) {
            for (auto& v : g.w) v = gauss(1.f);
            g.w[GENES - 1] = -1.f;
        }
        best = pop[0];
        best.fit = 0.f;
        std::ifstream f(file);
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
            std::ofstream f(file);
            f << best.fit << '\n';
            for (auto v : best.w) f << v << ' ';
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
