#pragma once

#include "pe/components/MoveComponents.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace pe {

struct BaseStats {
    int hp = 0, atk = 0, def = 0, spAtk = 0, spDef = 0, speed = 0;
};

struct SpeciesData {
    int id = 0;
    std::string name;
    PokemonTypes types;             // 1 ou 2
    BaseStats base;
    int movePoints = 0;
    std::vector<std::string> moves; // 1 a 4 IDs d'attaque
};

struct MoveData {
    std::string id;
    std::string name;
    PokemonType type = PokemonType::Normal;
    MoveCategory category = MoveCategory::Physical;
    int power = 0;
    int accuracy = 100;
    int pp = 0;
    int rangeMin = 1;
    int rangeMax = 1;
};

// Donnees statiques du jeu (res/data), stockees dans registry.ctx().
struct GameDatabase {
    std::unordered_map<int, SpeciesData> species;
    std::unordered_map<std::string, MoveData> moves;
};

// Lance std::runtime_error avec un message clair si les donnees sont invalides.
GameDatabase loadDatabase(const std::filesystem::path& pokemonJson, const std::filesystem::path& movesJson);

} // namespace pe
