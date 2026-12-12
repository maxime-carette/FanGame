#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

#include <vector>

namespace pe {

// Tag : entite creee par le stage, detruite par unloadStage.
struct StageEntity {};

// Tag : tant qu'une entite le porte, le joueur ne peut pas interagir (voir InputLock).
struct BlocksInput {};

// --- Etat global, stocke dans registry.ctx() ---

// Uniquement le survol : la selection et la cible sont les tags Selected / Targeted.
struct MouseInfo {
    sf::Vector2i pixel;
    entt::entity hoveredTile = entt::null;
    entt::entity hoveredPokemon = entt::null;
};

enum class Phase { Player, Enemy };
enum class Outcome { None, Victory, Defeat };

struct StageState {
    bool running = false;
    bool debugOverlay = false;    // F1
    Phase phase = Phase::Player;
    int turn = 1;
    Outcome outcome = Outcome::None;
};

// Tag : ce pokemon a deja joue ce tour-ci.
struct HasActed {};

// Les pokemon du joueur : jamais detruits.
struct Roster {
    std::vector<entt::entity> members;
};

} // namespace pe
