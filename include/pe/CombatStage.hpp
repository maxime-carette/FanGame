#pragma once

#include "pe/InputEvent.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>
#include <nlohmann/json.hpp>

#include <vector>

// Ce qui est propre a un stage de combat. La partie commune (carte, camera, marche, animations,
// fondu, boucle) est dans Game.cpp, qui appelle ces fonctions quand StageState::type == Combat.
namespace pe::CombatStage {

// Bonus, nos pokemon sur les spawns, ennemis, conditions de fin, phase joueur tour 1, ouverture (camera).
void load(entt::registry& registry, const std::vector<entt::entity>& roster, const nlohmann::json& json);

// Accept (panneau ou carte, la ou est le curseur ; passe l'ouverture), Cancel, Zoom, Pan. Le reste est commun.
void handleEvent(entt::registry& registry, sf::Vector2u windowSize, const InputEvent& event);

// Defilement par les bords (fenetre active seulement), arrivees de marche, phases, camera, survol, fleche, fin.
void update(entt::registry& registry, sf::Vector2u windowSize, bool windowActive, float dt);

void renderUnderPokemons(entt::registry& registry, sf::RenderTarget& target); // bonus, portees, fleche, curseur
void renderOverPokemons(entt::registry& registry, sf::RenderTarget& target);  // panneaux d'interface

// Retire tout ce qui est propre au combat (tags de tour, portees), PV des KO restaures.
void unload(entt::registry& registry);

// Une marche vient de finir (WalkFinished) : passage a Moved pour les pokemon qui ont une machine a etats.
void consumeArrivals(entt::registry& registry);

// Verifie les conditions de victoire / defaite du stage (quand rien ne bloque).
// Condition atteinte : StageState::outcome est pose et la boucle du stage s'arrete.
void checkConditions(entt::registry& registry);

} // namespace pe::CombatStage
