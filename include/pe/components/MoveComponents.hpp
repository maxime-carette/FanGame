#pragma once

#include "pe/components/TypeComponents.hpp"

#include <string>

namespace pe {

enum class MoveCategory { Physical, Special };

// Une entite par attaque equipee par pokemon (les PP sont propres a chacun).
struct MoveInfo {
    std::string name;
    int pp = 0;
    int maxPp = 0;
    int power = 0;
    MoveCategory category = MoveCategory::Physical;
    int accuracy = 100;   // chance de s'executer, 0-100
    int rangeMin = 1;     // distance Manhattan
    int rangeMax = 1;
    PokemonType type = PokemonType::Normal;
};

} // namespace pe
