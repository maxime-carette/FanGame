#pragma once

#include "pe/components/MovementComponents.hpp"

#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

#include <utility>
#include <vector>

// Deplacement visible : fleche de chemin et marche animee.
// La marche est une action qui dure plusieurs images (composant Walking) ;
// a l arrivee, finishWalk fait la fin commune et pose WalkFinished (le type de stage decide de la suite).
namespace pe::MovementHelper {

// Recalcule le PathPreview de l'allie selectionne selon la case survolee (vide hors case bleue).
void updatePreview(entt::registry& registry);

// Morceau de fleche a dessiner sur chaque case du chemin (calcul pur).
std::vector<std::pair<entt::entity, ArrowPiece>> arrowPieces(entt::registry& registry, entt::entity start,
                                                             const std::vector<entt::entity>& path);

// Commence la marche : pose Walking + BlocksInput, joue Walk. Ne change ni la case ni l'etat.
void startWalk(entt::registry& registry, entt::entity pokemon, std::vector<entt::entity> path);

// Fait avancer les marches ; a l arrivee, finishWalk.
void update(entt::registry& registry, float dt);

// Fin commune d une marche : case = arrivee, Idle, retire Walking et son verrou, pose WalkFinished.
void finishWalk(entt::registry& registry, entt::entity pokemon);

// Point au sol d'une case (centre horizontal, aux 2/3 de la hauteur), en pixels monde.
sf::Vector2f groundPoint(entt::registry& registry, entt::entity tile);

} // namespace pe::MovementHelper
