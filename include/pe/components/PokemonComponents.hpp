#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <entt/entity/entity.hpp>

#include <array>
#include <string>

namespace sf { class Texture; }

namespace pe {

struct PokemonInfo {
    int id = 0;                       // numero de Pokedex (= dossier res/pokemon/XXXX)
    std::string name;
    int level = 1;
    int experience = 0;
    int movePoints = 0;
    entt::entity tile = entt::null;   // tuile occupee, entt::null hors stage
};

struct PokemonStats {
    int hp = 0;
    int maxHp = 0;
    int attack = 0;
    int spAttack = 0;
    int defense = 0;
    int spDefense = 0;
    int speed = 0;
};

// Pour l'instant : 1re frame de l'animation Idle, face bas.
// texture == nullptr -> dessine comme un carre colore.
// Image sur la carte : composant Animator (AnimationComponents.hpp).
// Portrait d'interface / dialogue : composant PokemonPortrait (PortraitComponents.hpp).

struct PokemonMovePool {
    std::array<entt::entity, 4> moves{entt::null, entt::null, entt::null, entt::null};
    int count = 0;
    int equipped = 0; // attaque equipee (index dans moves) : utilisee en riposte, choisie par defaut
};

// Tag : pokemon controle par le joueur (selectionnable).
struct Playable {};

} // namespace pe
