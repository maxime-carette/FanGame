#pragma once

#include <array>
#include <cstddef>
#include <string>

namespace sf { class Texture; }

namespace pe {

// Les 18 types, dans l'ordre de res/data/types.json (noms : TypeHelper.cpp).
enum class PokemonType {
    Normal, Fighting, Flying, Poison, Ground, Rock, Bug, Ghost, Steel,
    Fire, Water, Grass, Electric, Psychic, Ice, Dragon, Dark, Fairy
};
inline constexpr std::size_t kTypeCount = 18;

// Le ou les types d'un pokemon (1 ou 2).
struct PokemonTypes {
    std::array<PokemonType, 2> types{};
    int count = 0;
};

// --- Etat global, dans registry.ctx() ---

// Le tableau a double entree, lu une fois au lancement (res/data/types.json).
struct TypeChart {
    // multiplier[type de l'attaque][type du defenseur] : 0, 0.5, 1 ou 2
    std::array<std::array<float, kTypeCount>, kTypeCount> multiplier{};
    std::array<std::string, kTypeCount> names; // "Feu", "Eau"...
};

// Icones de l'interface (res/ui/types et res/ui/categories). nullptr si l'image manque.
struct TypeIcons {
    std::array<const sf::Texture*, kTypeCount> types{};
    const sf::Texture* physical = nullptr;
    const sf::Texture* special = nullptr;
};

} // namespace pe
